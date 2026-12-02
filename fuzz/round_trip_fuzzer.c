/**
 * Builds messages from arbitrary bytes, encodes each one on one side of a connection, and decodes it on the other.
 *
 * The first input byte picks the start. Bit 1 picks MQTT 5.0 instead of MQTT 3.1.1. Bit 0 starts from a connected
 * pair instead of a new pair. On MQTT 5.0, bit 2 instead starts from a CONNECT with the Authentication Method
 * "SCRAM", and no CONNACK yet. The rest is a list of messages. For each message that the encoder accepts, the
 * target aborts unless:
 * - The peer decodes the packet without an error, and consumes every byte.
 * - The peer closes the connection only after a DISCONNECT, or a CONNACK that refuses the connection.
 * - The peer reports the same values that the message holds. The target compares the two as a multiset, so the
 *   order of the values does not matter.
 * When the encoder refuses a message, nothing changes, and the target goes on to the next one.
 */

#include "fuzz_support.h"

#include <stdlib.h>
#include <string.h>

const char *const FUZZ_SEEDS[] = {
  /* Connected v5: PUBLISH QoS 1 from the client with properties, then the PUBACK from the server. */
  "03 00 03 01 00 07 01 00 01 02 01 03 01 01 00 00 01 02 03 00 01 84 01 00 00",
  /* Connected v5: SUBSCRIBE with a Shared Subscription, then the SUBACK. */
  "03 00 07 01 02 00 01 05 06 01 02 03 00 87 06 00 01 02 00 01 00",
  /* Connected v3.1.1: PUBLISH QoS 2, PUBREC, PUBREL, PUBCOMP, UNSUBSCRIBE, UNSUBACK, PINGREQ, PINGRESP. */
  "01 02 05 00 01 01 00 07 01 00 02 84 00 07 00 05 00 07 86 00 07 00 09 00 05 02 01 00 89 00 03 8b 0b 0c 8d",
  /* New v5 pair: CONNECT with a Will, CONNACK, then DISCONNECT. */
  "02 00 01 01 3c 01 01 05 02 01 00 05 01 01 01 01 02 03 03 01 02 01 01 01 81 00 00 00 0d 00 01 00",
  /* New v5 pair: CONNECT with an Authentication Method, AUTH from the server, then a refusing CONNACK. */
  "02 00 01 01 3c 01 03 0d 01 00 00 00 00 00 8e 18 01 0d 01 00 81 87 00",
  /* v5 pair during enhanced authentication: AUTH 0x18 from the server, AUTH 0x18 from the client, CONNACK. */
  "06 8f 00 06 01 01 01 0f 00 06 01 01 01 81 00 00 01 01 09 00",
  /* New v3.1.1 pair: CONNECT with User Name and Password, CONNACK. */
  "00 00 00 01 3c 00 01 00 00 01 01 01 01 02 81 00 00",
};
const size_t FUZZ_SEED_COUNT = sizeof(FUZZ_SEEDS) / sizeof(FUZZ_SEEDS[0]);

/**
 * READING THE INPUT
 */

typedef struct {
  const uint8_t *data;
  size_t size;
  size_t at;
} reader;

/* Returns the next input byte, or 0 after the end. */
static uint8_t take(reader *r) {
  return r->at < r->size ? r->data[r->at++] : 0;
}

static int more(const reader *r) {
  return r->at < r->size;
}

static mqtt_byte take_byte(reader *r) {
  static const mqtt_byte common[] = { 0, 1, 2, 3, 0x80, 0xff };
  uint8_t v = take(r);
  return v < 0xF0 ? common[v % sizeof(common)] : take(r);
}

static mqtt_int2 take_int2(reader *r) {
  static const mqtt_int2 common[] = { 0, 1, 2, 3, 10, 0xFFFF };
  uint8_t v = take(r);
  if (v < 0xF0) {
    return common[v % (sizeof(common) / sizeof(common[0]))];
  }
  return (mqtt_int2)((take(r) << 8u) | take(r));
}

static mqtt_int4 take_int4(reader *r) {
  static const mqtt_int4 common[] = { 0, 1, 10, 0x0FFFFFFFu, 0x10000000u, 0xFFFFFFFFu };
  uint8_t v = take(r);
  if (v < 0xF0) {
    return common[v % (sizeof(common) / sizeof(common[0]))];
  }
  return ((mqtt_int4)take(r) << 24u) | ((mqtt_int4)take(r) << 16u) | ((mqtt_int4)take(r) << 8u) | take(r);
}

static mqtt_byte take_reason_code(reader *r) {
  /* clang-format off */
  static const mqtt_byte common[] = { 0x00, 0x01, 0x02, 0x04, 0x10, 0x11, 0x18, 0x19, 0x80, 0x81, 0x82, 0x83, 0x87,
    0x8B, 0x8C, 0x8E, 0x8F, 0x90, 0x91, 0x92, 0x93, 0x94, 0x95, 0x97, 0x99, 0x9E, 0xA2 };
  /* clang-format on */
  uint8_t v = take(r);
  return v < 0xF0 ? common[v % sizeof(common)] : take(r);
}

/* Bytes that strings, topics, and payloads are made of. Some are not valid UTF-8, or not valid in a topic. */
static const struct {
  const char *bytes;
  size_t length;
} PIECES[] = {
  { "a", 1 },
  { "b", 1 },
  { "/", 1 },
  { "+", 1 },
  { "#", 1 },
  { "$share/", 7 },
  { "g/", 2 },
  { "\xc3\xa9", 2 },
  { "\xef\xbf\xbf", 3 },
  { "\xed\xa0\x80", 3 },
  { "\xff", 1 },
  { "\x01", 1 },
  { "\x00", 1 },
  { "SCRAM", 5 },
};

#define PIECE_COUNT (sizeof(PIECES) / sizeof(PIECES[0]))
#define ARENA_SIZE 65536u

/* Strings point into the arena, which resets for each input. */
static mqtt_byte arena[ARENA_SIZE];
static size_t arena_used;

static mqtt_utf8_string take_string(reader *r) {
  mqtt_utf8_string s;
  unsigned pieces = take(r) % 8u;
  s.data = arena + arena_used;
  s.length = 0;
  while (pieces--) {
    size_t i = take(r) % PIECE_COUNT;
    if (arena_used + PIECES[i].length > ARENA_SIZE) {
      break;
    }
    memcpy(arena + arena_used, PIECES[i].bytes, PIECES[i].length);
    arena_used += PIECES[i].length;
    s.length = (mqtt_int2)(s.length + PIECES[i].length);
  }
  return s;
}

static mqtt_binary take_binary(reader *r) {
  mqtt_utf8_string s = take_string(r);
  mqtt_binary b;
  b.data = s.data;
  b.length = s.length;
  return b;
}

/**
 * BUILDING MESSAGES
 */

#define MAX_ITEMS 4u

typedef struct {
  mqtt_properties properties;
  mqtt_intv subscription_identifiers[MAX_ITEMS];
  mqtt_user_property user_properties[MAX_ITEMS];
} property_storage;

typedef struct {
  mqtt_message message;
  property_storage properties;
  property_storage will_properties;
  mqtt_subscription subscriptions[MAX_ITEMS];
  mqtt_utf8_string topic_filters[MAX_ITEMS];
  mqtt_byte reason_codes[MAX_ITEMS];
} built_message;

/* clang-format off */
static const mqtt_byte PROPERTY_IDENTIFIERS[] = { 0x01, 0x02, 0x03, 0x08, 0x09, 0x0B, 0x11, 0x12, 0x13, 0x15, 0x16,
  0x17, 0x18, 0x19, 0x1A, 0x1C, 0x1F, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A };
/* clang-format on */

/* Adds a few random properties. Returns NULL for none, so that v3.1.1 messages have none. */
static const mqtt_properties *take_properties(reader *r, property_storage *storage, int v5) {
  mqtt_properties *p = &storage->properties;
  unsigned count;
  memset(storage, 0, sizeof(*storage));
  if (!v5 || !(take(r) & 1u)) {
    return NULL;
  }
  p->subscription_identifiers = storage->subscription_identifiers;
  p->user_properties = storage->user_properties;
  count = take(r) % 5u;
  while (count--) {
    mqtt_byte id = PROPERTY_IDENTIFIERS[take(r) % sizeof(PROPERTY_IDENTIFIERS)];
    if (id != 0x0B && id != 0x26) {
      p->present |= MQTT_PROPERTY(id);
    }
    switch (id) {
      case 0x01:
        p->payload_format_indicator = take_byte(r);
        break;
      case 0x02:
        p->message_expiry_interval = take_int4(r);
        break;
      case 0x03:
        p->content_type = take_string(r);
        break;
      case 0x08:
        p->response_topic = take_string(r);
        break;
      case 0x09:
        p->correlation_data = take_binary(r);
        break;
      case 0x0B:
        if (p->subscription_identifiers_count < MAX_ITEMS) {
          storage->subscription_identifiers[p->subscription_identifiers_count++] = take_int4(r);
        }
        break;
      case 0x11:
        p->session_expiry_interval = take_int4(r);
        break;
      case 0x12:
        p->assigned_client_identifier = take_string(r);
        break;
      case 0x13:
        p->server_keep_alive = take_int2(r);
        break;
      case 0x15:
        p->authentication_method = take_string(r);
        break;
      case 0x16:
        p->authentication_data = take_binary(r);
        break;
      case 0x17:
        p->request_problem_information = take_byte(r);
        break;
      case 0x18:
        p->will_delay_interval = take_int4(r);
        break;
      case 0x19:
        p->request_response_information = take_byte(r);
        break;
      case 0x1A:
        p->response_information = take_string(r);
        break;
      case 0x1C:
        p->server_reference = take_string(r);
        break;
      case 0x1F:
        p->reason_string = take_string(r);
        break;
      case 0x21:
        p->receive_maximum = take_int2(r);
        break;
      case 0x22:
        p->topic_alias_maximum = take_int2(r);
        break;
      case 0x23:
        p->topic_alias = take_int2(r);
        break;
      case 0x24:
        p->maximum_qos = take_byte(r);
        break;
      case 0x25:
        p->retain_available = take_byte(r);
        break;
      case 0x26:
        if (p->user_properties_count < MAX_ITEMS) {
          mqtt_user_property *u = &storage->user_properties[p->user_properties_count++];
          u->name = take_string(r);
          u->value = take_string(r);
        }
        break;
      case 0x27:
        p->maximum_packet_size = take_int4(r);
        break;
      case 0x28:
        p->wildcard_subscription_available = take_byte(r);
        break;
      case 0x29:
        p->subscription_identifier_available = take_byte(r);
        break;
      default:
        p->shared_subscription_available = take_byte(r);
        break;
    }
  }
  return p;
}

static void build(reader *r, mqtt_packet_type type, int v5, built_message *b) {
  mqtt_message *m = &b->message;
  unsigned i;
  memset(m, 0, sizeof(*m));
  m->type = type;
  switch (type) {
    case MQTT_PACKET_TYPE_CONNECT: {
      mqtt_connect_message *c = &m->body.connect;
      uint8_t flags = take(r);
      c->protocol_version = v5 ? MQTT_PROTOCOL_VERSION_5 : MQTT_PROTOCOL_VERSION_3_1_1;
      c->clean_start = flags & 1u;
      c->will = (flags >> 1u) & 1u;
      c->will_qos = (flags >> 2u) & 3u;
      c->will_retain = (flags >> 4u) & 1u;
      c->username_present = (flags >> 5u) & 1u;
      c->password_present = (flags >> 6u) & 1u;
      c->keep_alive = take_int2(r);
      c->properties = take_properties(r, &b->properties, v5);
      c->client_identifier = take_string(r);
      if (c->will) {
        c->will_properties = take_properties(r, &b->will_properties, v5);
        c->will_topic = take_string(r);
        c->will_payload = take_binary(r);
      }
      if (c->username_present) {
        c->username = take_string(r);
      }
      if (c->password_present) {
        c->password = take_binary(r);
      }
      break;
    }
    case MQTT_PACKET_TYPE_CONNACK:
      m->body.connack.session_present = take(r) & 1u;
      m->body.connack.reason_code = take_reason_code(r);
      m->body.connack.properties = take_properties(r, &b->properties, v5);
      break;
    case MQTT_PACKET_TYPE_PUBLISH: {
      mqtt_publish_message *p = &m->body.publish;
      uint8_t flags = take(r);
      mqtt_binary payload;
      p->dup = flags & 1u;
      p->qos = (flags >> 1u) & 3u;
      p->retain = (flags >> 3u) & 1u;
      p->topic_name = take_string(r);
      p->packet_identifier = take_int2(r);
      p->properties = take_properties(r, &b->properties, v5);
      payload = take_binary(r);
      p->payload.data = payload.data;
      p->payload.length = payload.length;
      break;
    }
    case MQTT_PACKET_TYPE_PUBACK:
    case MQTT_PACKET_TYPE_PUBREC:
    case MQTT_PACKET_TYPE_PUBREL:
    case MQTT_PACKET_TYPE_PUBCOMP:
      m->body.puback.packet_identifier = take_int2(r);
      m->body.puback.reason_code = take_reason_code(r);
      m->body.puback.properties = take_properties(r, &b->properties, v5);
      break;
    case MQTT_PACKET_TYPE_SUBSCRIBE: {
      mqtt_subscribe_message *s = &m->body.subscribe;
      s->packet_identifier = take_int2(r);
      s->properties = take_properties(r, &b->properties, v5);
      s->subscriptions = b->subscriptions;
      s->subscriptions_count = take(r) % (MAX_ITEMS + 1u);
      for (i = 0; i < s->subscriptions_count; i++) {
        uint8_t options = take(r);
        b->subscriptions[i].topic_filter = take_string(r);
        b->subscriptions[i].options.qos = options & 3u;
        b->subscriptions[i].options.no_local = (options >> 2u) & 1u;
        b->subscriptions[i].options.retain_as_published = (options >> 3u) & 1u;
        b->subscriptions[i].options.retain_handling = (options >> 4u) & 3u;
      }
      break;
    }
    case MQTT_PACKET_TYPE_SUBACK:
    case MQTT_PACKET_TYPE_UNSUBACK: {
      mqtt_suback_message *s = &m->body.suback;
      s->packet_identifier = take_int2(r);
      s->properties = take_properties(r, &b->properties, v5);
      s->reason_codes = b->reason_codes;
      s->reason_codes_count = take(r) % (MAX_ITEMS + 1u);
      for (i = 0; i < s->reason_codes_count; i++) {
        b->reason_codes[i] = take_reason_code(r);
      }
      break;
    }
    case MQTT_PACKET_TYPE_UNSUBSCRIBE: {
      mqtt_unsubscribe_message *u = &m->body.unsubscribe;
      u->packet_identifier = take_int2(r);
      u->properties = take_properties(r, &b->properties, v5);
      u->topic_filters = b->topic_filters;
      u->topic_filters_count = take(r) % (MAX_ITEMS + 1u);
      for (i = 0; i < u->topic_filters_count; i++) {
        b->topic_filters[i] = take_string(r);
      }
      break;
    }
    case MQTT_PACKET_TYPE_DISCONNECT:
      m->body.disconnect.reason_code = take_reason_code(r);
      m->body.disconnect.properties = take_properties(r, &b->properties, v5);
      break;
    case MQTT_PACKET_TYPE_AUTH: {
      /* AUTH must carry the Authentication Method of the CONNECT, so most get the one that the start uses. */
      static const mqtt_byte method[] = { 'S', 'C', 'R', 'A', 'M' };
      mqtt_properties *p = &b->properties.properties;
      m->body.auth.reason_code = take_reason_code(r);
      m->body.auth.properties = take_properties(r, &b->properties, v5);
      if (v5 && (take(r) & 3u) && !m->body.auth.properties) {
        memset(p, 0, sizeof(*p));
        m->body.auth.properties = p;
      }
      if (m->body.auth.properties && !(p->present & MQTT_PROPERTY(0x15))) {
        p->present |= MQTT_PROPERTY(0x15);
        p->authentication_method.data = method;
        p->authentication_method.length = sizeof(method);
      }
      break;
    }
    default:
      break;
  }
}

/**
 * THE MULTISET OF VALUES
 *
 * Each value goes in as a 64-bit hash of a tag and the value. The multiset is the sum of the hashes.
 */

enum {
  TAG_PROPERTY = 0, /* Plus the property identifier. */
  TAG_USER_PROPERTY_VALUE = 0x40,
  TAG_CLIENT_IDENTIFIER,
  TAG_WILL_TOPIC,
  TAG_WILL_PAYLOAD,
  TAG_USERNAME,
  TAG_PASSWORD,
  TAG_TOPIC_NAME,
  TAG_PAYLOAD,
  TAG_SUBSCRIBE_FILTER,
  TAG_SUBSCRIBE_OPTIONS,
  TAG_SUBACK_CODE,
  TAG_UNSUBSCRIBE_FILTER,
  TAG_UNSUBACK_CODE,
  TAG_BEGIN = 0x60, /* Plus the packet type. */
  TAG_END = 0x80    /* Plus the packet type. */
};

static uint64_t item(unsigned tag, uint64_t value) {
  uint64_t z = value + 0x9E3779B97F4A7C15u * (tag + 1u);
  z = (z ^ (z >> 30u)) * 0xBF58476D1CE4E5B9u;
  z = (z ^ (z >> 27u)) * 0x94D049BB133111EBu;
  return z ^ (z >> 31u);
}

static uint64_t bytes_hash(const mqtt_byte *data, size_t length) {
  uint64_t hash = 0xcbf29ce484222325u ^ length;
  size_t i;
  for (i = 0; i < length; i++) {
    hash = (hash ^ data[i]) * 0x100000001b3u;
  }
  return hash;
}

static uint64_t string_item(unsigned tag, mqtt_utf8_string s) {
  return item(tag, bytes_hash(s.data, s.length));
}

static uint64_t properties_items(const mqtt_properties *p) {
  uint64_t sum = 0;
  size_t i;
  if (!p) {
    return 0;
  }
#define HAS(id) (p->present & MQTT_PROPERTY(id))
  if (HAS(0x01))
    sum += item(0x01, p->payload_format_indicator);
  if (HAS(0x02))
    sum += item(0x02, p->message_expiry_interval);
  if (HAS(0x03))
    sum += string_item(0x03, p->content_type);
  if (HAS(0x08))
    sum += string_item(0x08, p->response_topic);
  if (HAS(0x09))
    sum += item(0x09, bytes_hash(p->correlation_data.data, p->correlation_data.length));
  for (i = 0; i < p->subscription_identifiers_count; i++)
    sum += item(0x0B, p->subscription_identifiers[i]);
  if (HAS(0x11))
    sum += item(0x11, p->session_expiry_interval);
  if (HAS(0x12))
    sum += string_item(0x12, p->assigned_client_identifier);
  if (HAS(0x13))
    sum += item(0x13, p->server_keep_alive);
  if (HAS(0x15))
    sum += string_item(0x15, p->authentication_method);
  if (HAS(0x16))
    sum += item(0x16, bytes_hash(p->authentication_data.data, p->authentication_data.length));
  if (HAS(0x17))
    sum += item(0x17, p->request_problem_information);
  if (HAS(0x18))
    sum += item(0x18, p->will_delay_interval);
  if (HAS(0x19))
    sum += item(0x19, p->request_response_information);
  if (HAS(0x1A))
    sum += string_item(0x1A, p->response_information);
  if (HAS(0x1C))
    sum += string_item(0x1C, p->server_reference);
  if (HAS(0x1F))
    sum += string_item(0x1F, p->reason_string);
  if (HAS(0x21))
    sum += item(0x21, p->receive_maximum);
  if (HAS(0x22))
    sum += item(0x22, p->topic_alias_maximum);
  if (HAS(0x23))
    sum += item(0x23, p->topic_alias);
  if (HAS(0x24))
    sum += item(0x24, p->maximum_qos);
  if (HAS(0x25))
    sum += item(0x25, p->retain_available);
  for (i = 0; i < p->user_properties_count; i++) {
    sum += string_item(0x26, p->user_properties[i].name);
    sum += string_item(TAG_USER_PROPERTY_VALUE, p->user_properties[i].value);
  }
  if (HAS(0x27))
    sum += item(0x27, p->maximum_packet_size);
  if (HAS(0x28))
    sum += item(0x28, p->wildcard_subscription_available);
  if (HAS(0x29))
    sum += item(0x29, p->subscription_identifier_available);
  if (HAS(0x2A))
    sum += item(0x2A, p->shared_subscription_available);
#undef HAS
  return sum;
}

static uint64_t options_value(mqtt_subscription_options o) {
  return o.qos | (o.no_local << 2u) | (o.retain_as_published << 3u) | (o.retain_handling << 4u);
}

/* The values that the peer must report for a message that the encoder accepted. */
static uint64_t expected_items(const mqtt_message *m, int v5) {
  uint64_t sum = item(TAG_BEGIN + m->type, 0);
  uint64_t end = 0;
  size_t i;
  switch (m->type) {
    case MQTT_PACKET_TYPE_CONNECT: {
      const mqtt_connect_message *c = &m->body.connect;
      sum += properties_items(c->properties);
      sum += string_item(TAG_CLIENT_IDENTIFIER, c->client_identifier);
      if (c->will) {
        sum += properties_items(c->will_properties);
        sum += string_item(TAG_WILL_TOPIC, c->will_topic);
        sum += item(TAG_WILL_PAYLOAD, bytes_hash(c->will_payload.data, c->will_payload.length));
      }
      if (c->username_present) {
        sum += string_item(TAG_USERNAME, c->username);
      }
      if (c->password_present) {
        sum += item(TAG_PASSWORD, bytes_hash(c->password.data, c->password.length));
      }
      end = c->protocol_version | (c->clean_start << 8u) | (c->will << 9u) | ((c->will ? c->will_qos : 0u) << 10u) |
            ((c->will ? c->will_retain : 0u) << 12u) | (c->username_present << 13u) | (c->password_present << 14u) |
            ((uint64_t)c->keep_alive << 16u);
      break;
    }
    case MQTT_PACKET_TYPE_CONNACK:
      sum += properties_items(m->body.connack.properties);
      end = m->body.connack.session_present | (m->body.connack.reason_code << 1u);
      break;
    case MQTT_PACKET_TYPE_PUBLISH: {
      const mqtt_publish_message *p = &m->body.publish;
      sum += string_item(TAG_TOPIC_NAME, p->topic_name);
      sum += properties_items(p->properties);
      sum += item(TAG_PAYLOAD, bytes_hash(p->payload.data, p->payload.length));
      end = p->dup | (p->qos << 1u) | (p->retain << 3u) | ((uint64_t)(p->qos ? p->packet_identifier : 0u) << 8u);
      break;
    }
    case MQTT_PACKET_TYPE_PUBACK:
    case MQTT_PACKET_TYPE_PUBREC:
    case MQTT_PACKET_TYPE_PUBREL:
    case MQTT_PACKET_TYPE_PUBCOMP:
      sum += properties_items(m->body.puback.properties);
      end = m->body.puback.packet_identifier | ((uint64_t)(v5 ? m->body.puback.reason_code : 0u) << 16u);
      break;
    case MQTT_PACKET_TYPE_SUBSCRIBE:
      sum += properties_items(m->body.subscribe.properties);
      for (i = 0; i < m->body.subscribe.subscriptions_count; i++) {
        sum += string_item(TAG_SUBSCRIBE_FILTER, m->body.subscribe.subscriptions[i].topic_filter);
        sum += item(TAG_SUBSCRIBE_OPTIONS, options_value(m->body.subscribe.subscriptions[i].options));
      }
      end = m->body.subscribe.packet_identifier;
      break;
    case MQTT_PACKET_TYPE_SUBACK:
    case MQTT_PACKET_TYPE_UNSUBACK: {
      unsigned tag = m->type == MQTT_PACKET_TYPE_SUBACK ? TAG_SUBACK_CODE : TAG_UNSUBACK_CODE;
      sum += properties_items(m->body.suback.properties);
      for (i = 0; i < m->body.suback.reason_codes_count; i++) {
        sum += item(tag, m->body.suback.reason_codes[i]);
      }
      end = m->body.suback.packet_identifier;
      break;
    }
    case MQTT_PACKET_TYPE_UNSUBSCRIBE:
      sum += properties_items(m->body.unsubscribe.properties);
      for (i = 0; i < m->body.unsubscribe.topic_filters_count; i++) {
        sum += string_item(TAG_UNSUBSCRIBE_FILTER, m->body.unsubscribe.topic_filters[i]);
      }
      end = m->body.unsubscribe.packet_identifier;
      break;
    case MQTT_PACKET_TYPE_DISCONNECT:
    case MQTT_PACKET_TYPE_AUTH:
      sum += properties_items(m->body.disconnect.properties);
      end = v5 ? m->body.disconnect.reason_code : 0u;
      break;
    default:
      break;
  }
  return sum + item(TAG_END + m->type, end);
}

/**
 * THE VALUES THAT THE DECODER REPORTS
 */

typedef struct {
  uint64_t sum;
  uint64_t field_hash;
  size_t field_total;
  size_t field_sum;
  int in_field;
} probe;

static probe *probe_of(mqtt_codec *codec) {
  return (probe *)codec->context;
}

static void add(mqtt_codec *codec, unsigned tag, uint64_t value) {
  probe_of(codec)->sum += item(tag, value);
}

/* Joins the chunks of a field, then adds the field when it is complete. */
static mqtt_result chunk(mqtt_codec *codec, unsigned tag, const mqtt_byte *at, size_t length, size_t total) {
  probe *p = probe_of(codec);
  size_t i;
  if (!p->in_field) {
    p->in_field = 1;
    p->field_total = total;
    p->field_sum = 0;
    p->field_hash = 0xcbf29ce484222325u ^ total;
  }
  FUZZ_CHECK(total == p->field_total);
  for (i = 0; i < length; i++) {
    p->field_hash = (p->field_hash ^ at[i]) * 0x100000001b3u;
  }
  p->field_sum += length;
  FUZZ_CHECK(p->field_sum <= total);
  if (p->field_sum == total) {
    p->in_field = 0;
    p->sum += item(tag, p->field_hash);
  }
  return MQTT_RESULT_DONE;
}

#define STRING_CB(name, tag)                                                                                           \
  static mqtt_result name(mqtt_codec *codec, const mqtt_byte *at, mqtt_int2 length, mqtt_int2 total) {                 \
    return chunk(codec, tag, at, length, total);                                                                       \
  }
#define NUMBER_CB(name, type, tag)                                                                                     \
  static mqtt_result name(mqtt_codec *codec, type value) {                                                             \
    add(codec, tag, value);                                                                                            \
    return MQTT_RESULT_DONE;                                                                                           \
  }

NUMBER_CB(on_payload_format_indicator, mqtt_byte, 0x01)
NUMBER_CB(on_message_expiry_interval, mqtt_int4, 0x02)
STRING_CB(on_content_type, 0x03)
STRING_CB(on_response_topic, 0x08)
STRING_CB(on_correlation_data, 0x09)
NUMBER_CB(on_subscription_identifier, mqtt_intv, 0x0B)
NUMBER_CB(on_session_expiry_interval, mqtt_int4, 0x11)
STRING_CB(on_assigned_client_identifier, 0x12)
NUMBER_CB(on_server_keep_alive, mqtt_int2, 0x13)
STRING_CB(on_authentication_method, 0x15)
STRING_CB(on_authentication_data, 0x16)
NUMBER_CB(on_request_problem_information, mqtt_byte, 0x17)
NUMBER_CB(on_will_delay_interval, mqtt_int4, 0x18)
NUMBER_CB(on_request_response_information, mqtt_byte, 0x19)
STRING_CB(on_response_information, 0x1A)
STRING_CB(on_server_reference, 0x1C)
STRING_CB(on_reason_string, 0x1F)
NUMBER_CB(on_receive_maximum, mqtt_int2, 0x21)
NUMBER_CB(on_topic_alias_maximum, mqtt_int2, 0x22)
NUMBER_CB(on_topic_alias, mqtt_int2, 0x23)
NUMBER_CB(on_maximum_qos, mqtt_byte, 0x24)
NUMBER_CB(on_retain_available, mqtt_byte, 0x25)
STRING_CB(on_user_property_name, 0x26)
STRING_CB(on_user_property_value, TAG_USER_PROPERTY_VALUE)
NUMBER_CB(on_maximum_packet_size, mqtt_int4, 0x27)
NUMBER_CB(on_wildcard_subscription_available, mqtt_byte, 0x28)
NUMBER_CB(on_subscription_identifier_available, mqtt_byte, 0x29)
NUMBER_CB(on_shared_subscription_available, mqtt_byte, 0x2A)
STRING_CB(on_client_identifier, TAG_CLIENT_IDENTIFIER)
STRING_CB(on_will_topic, TAG_WILL_TOPIC)
STRING_CB(on_will_payload, TAG_WILL_PAYLOAD)
STRING_CB(on_username, TAG_USERNAME)
STRING_CB(on_password, TAG_PASSWORD)
STRING_CB(on_topic_name, TAG_TOPIC_NAME)
STRING_CB(on_subscribe_filter, TAG_SUBSCRIBE_FILTER)
STRING_CB(on_unsubscribe_filter, TAG_UNSUBSCRIBE_FILTER)
NUMBER_CB(on_suback_code, mqtt_byte, TAG_SUBACK_CODE)
NUMBER_CB(on_unsuback_code, mqtt_byte, TAG_UNSUBACK_CODE)

static mqtt_result on_payload(mqtt_codec *codec, const mqtt_byte *at, size_t length, size_t total) {
  return chunk(codec, TAG_PAYLOAD, at, length, total);
}

static mqtt_result on_options(mqtt_codec *codec, mqtt_subscription_options options) {
  add(codec, TAG_SUBSCRIBE_OPTIONS, options_value(options));
  return MQTT_RESULT_DONE;
}

static mqtt_result on_begin(mqtt_codec *codec) {
  add(codec, TAG_BEGIN + codec->decoder.packet.header.type, 0);
  return MQTT_RESULT_DONE;
}

static mqtt_result on_end(mqtt_codec *codec) {
  const mqtt_packet *packet = &codec->decoder.packet;
  uint64_t end = 0;
  switch (packet->header.type) {
    case MQTT_PACKET_TYPE_CONNECT: {
      const mqtt_connect_packet *c = &packet->body.connect;
      end = c->protocol_version | (c->flags.clean_start << 8u) | (c->flags.will << 9u) | (c->flags.will_qos << 10u) |
            (c->flags.will_retain << 12u) | (c->flags.username << 13u) | (c->flags.password << 14u) |
            ((uint64_t)c->keep_alive << 16u);
      break;
    }
    case MQTT_PACKET_TYPE_CONNACK:
      end = packet->body.connack.session_present | (packet->body.connack.reason_code << 1u);
      break;
    case MQTT_PACKET_TYPE_PUBLISH: {
      const mqtt_publish_packet *p = &packet->body.publish;
      end = p->flags.dup | (p->flags.qos << 1u) | (p->flags.retain << 3u) | ((uint64_t)p->packet_identifier << 8u);
      break;
    }
    case MQTT_PACKET_TYPE_PUBACK:
    case MQTT_PACKET_TYPE_PUBREC:
    case MQTT_PACKET_TYPE_PUBREL:
    case MQTT_PACKET_TYPE_PUBCOMP:
      end = packet->body.puback.packet_identifier | ((uint64_t)packet->body.puback.reason_code << 16u);
      break;
    case MQTT_PACKET_TYPE_SUBSCRIBE:
    case MQTT_PACKET_TYPE_SUBACK:
    case MQTT_PACKET_TYPE_UNSUBSCRIBE:
    case MQTT_PACKET_TYPE_UNSUBACK:
      end = packet->body.subscribe.packet_identifier;
      break;
    case MQTT_PACKET_TYPE_DISCONNECT:
    case MQTT_PACKET_TYPE_AUTH:
      end = packet->body.disconnect.reason_code;
      break;
    default:
      break;
  }
  add(codec, TAG_END + packet->header.type, end);
  return MQTT_RESULT_DONE;
}

static void install(mqtt_codec_settings *s) {
  mqtt_codec_settings_init(s);
  s->on_property_payload_format_indicator = on_payload_format_indicator;
  s->on_property_message_expiry_interval = on_message_expiry_interval;
  s->on_property_content_type = on_content_type;
  s->on_property_response_topic = on_response_topic;
  s->on_property_correlation_data = on_correlation_data;
  s->on_property_subscription_identifier = on_subscription_identifier;
  s->on_property_session_expiry_interval = on_session_expiry_interval;
  s->on_property_assigned_client_identifier = on_assigned_client_identifier;
  s->on_property_server_keep_alive = on_server_keep_alive;
  s->on_property_authentication_method = on_authentication_method;
  s->on_property_authentication_data = on_authentication_data;
  s->on_property_request_problem_information = on_request_problem_information;
  s->on_property_will_delay_interval = on_will_delay_interval;
  s->on_property_request_response_information = on_request_response_information;
  s->on_property_response_information = on_response_information;
  s->on_property_server_reference = on_server_reference;
  s->on_property_reason_string = on_reason_string;
  s->on_property_receive_maximum = on_receive_maximum;
  s->on_property_topic_alias_maximum = on_topic_alias_maximum;
  s->on_property_topic_alias = on_topic_alias;
  s->on_property_maximum_qos = on_maximum_qos;
  s->on_property_retain_available = on_retain_available;
  s->on_property_user_property_name = on_user_property_name;
  s->on_property_user_property_value = on_user_property_value;
  s->on_property_maximum_packet_size = on_maximum_packet_size;
  s->on_property_wildcard_subscription_available = on_wildcard_subscription_available;
  s->on_property_subscription_identifier_available = on_subscription_identifier_available;
  s->on_property_shared_subscription_available = on_shared_subscription_available;
  s->on_connect_begin = on_begin;
  s->on_connect_client_identifier = on_client_identifier;
  s->on_connect_will_topic = on_will_topic;
  s->on_connect_will_payload = on_will_payload;
  s->on_connect_username = on_username;
  s->on_connect_password = on_password;
  s->on_connect_end = on_end;
  s->on_connack_begin = on_begin;
  s->on_connack_end = on_end;
  s->on_publish_begin = on_begin;
  s->on_publish_topic_name = on_topic_name;
  s->on_publish_payload = on_payload;
  s->on_publish_end = on_end;
  s->on_puback_begin = on_begin;
  s->on_puback_end = on_end;
  s->on_pubrec_begin = on_begin;
  s->on_pubrec_end = on_end;
  s->on_pubrel_begin = on_begin;
  s->on_pubrel_end = on_end;
  s->on_pubcomp_begin = on_begin;
  s->on_pubcomp_end = on_end;
  s->on_subscribe_begin = on_begin;
  s->on_subscribe_topic_filter = on_subscribe_filter;
  s->on_subscribe_subscription_options = on_options;
  s->on_subscribe_end = on_end;
  s->on_suback_begin = on_begin;
  s->on_suback_reason_code = on_suback_code;
  s->on_suback_end = on_end;
  s->on_unsubscribe_begin = on_begin;
  s->on_unsubscribe_topic_filter = on_unsubscribe_filter;
  s->on_unsubscribe_end = on_end;
  s->on_unsuback_begin = on_begin;
  s->on_unsuback_reason_code = on_unsuback_code;
  s->on_unsuback_end = on_end;
  s->on_pingreq = on_begin;
  s->on_pingresp = on_begin;
  s->on_disconnect_begin = on_begin;
  s->on_disconnect_end = on_end;
  s->on_auth_begin = on_begin;
  s->on_auth_end = on_end;
}

/**
 * THE CONNECTION
 */

typedef struct {
  mqtt_codec_settings settings;
  mqtt_codec codec;
  probe probe;
} endpoint;

static mqtt_byte wire[1u << 20u];

/* Counts of messages that the encoder accepted and refused, by packet type. Set FUZZ_STATS to print them. */
static unsigned long accepted[16];
static unsigned long refused[16];

static void print_stats(void) {
  int t;
  for (t = 1; t <= 15; t++) {
    fprintf(stderr, "type %2d: %8lu accepted %8lu refused\n", t, accepted[t], refused[t]);
  }
}

/* PINGREQ and PINGRESP have one callback, so the expected values have no end item. */
static uint64_t expected_for(const mqtt_message *m, int v5) {
  if (m->type == MQTT_PACKET_TYPE_PINGREQ || m->type == MQTT_PACKET_TYPE_PINGRESP) {
    return item(TAG_BEGIN + m->type, 0);
  }
  return expected_items(m, v5);
}

static int closes_connection(const mqtt_message *m) {
  return m->type == MQTT_PACKET_TYPE_DISCONNECT ||
         (m->type == MQTT_PACKET_TYPE_CONNACK && m->body.connack.reason_code != 0);
}

/*
 * Encodes the message on `from`, and decodes it on `to` in two calls split at `split`. Returns 0 when the
 * connection has closed.
 */
static int send_message(endpoint *from, endpoint *to, const mqtt_message *m, int v5, size_t split) {
  size_t length = 0;
  mqtt_result result = mqtt_codec_encode(&from->codec, m, wire, sizeof(wire), &length);
  mqtt_result decoded;
  size_t consumed;
  FUZZ_CHECK(result == MQTT_RESULT_DONE || result == MQTT_RESULT_ERROR);
  if (result == MQTT_RESULT_ERROR) {
    FUZZ_CHECK(length == 0);
    refused[m->type & 15u]++;
    return 1;
  }
  accepted[m->type & 15u]++;
  FUZZ_CHECK(length >= 2);
  to->probe.sum = 0;
  split = split % (length + 1u);
  decoded = mqtt_codec_decode(&to->codec, wire, split);
  consumed = to->codec.decoder.data_parsed;
  if (decoded == MQTT_RESULT_DONE) {
    decoded = mqtt_codec_decode(&to->codec, wire + split, length - split);
    consumed += to->codec.decoder.data_parsed;
  }
  if (decoded == MQTT_RESULT_ERROR) {
    fprintf(stderr,
        "type %d: the peer rejected what the encoder accepted: 0x%02x %.*s\n",
        (int)m->type,
        (unsigned)to->codec.decoder.reason_code,
        (int)to->codec.decoder.reason_string.length,
        (const char *)to->codec.decoder.reason_string.data);
  }
  FUZZ_CHECK(decoded == (closes_connection(m) ? MQTT_RESULT_CLOSE_CONNECTION : MQTT_RESULT_DONE));
  FUZZ_CHECK(consumed == length);
  FUZZ_CHECK(!to->probe.in_field);
  if (to->probe.sum != expected_for(m, v5)) {
    fprintf(stderr, "type %d: the peer reported different values\n", (int)m->type);
  }
  FUZZ_CHECK(to->probe.sum == expected_for(m, v5));
  return decoded == MQTT_RESULT_DONE;
}

static void open_endpoint(endpoint *e, mqtt_codec_mode mode) {
  memset(&e->probe, 0, sizeof(e->probe));
  install(&e->settings);
  mqtt_codec_init(&e->codec, mode, &e->settings, &e->probe);
}

/* Sends a v5 CONNECT with the Authentication Method "SCRAM". The server does not answer yet. */
static void start_authentication(endpoint *client, endpoint *server) {
  static const mqtt_byte client_identifier[] = { 'c' };
  static const mqtt_byte method[] = { 'S', 'C', 'R', 'A', 'M' };
  mqtt_properties properties;
  mqtt_message m;
  memset(&properties, 0, sizeof(properties));
  properties.present = MQTT_PROPERTY(0x15);
  properties.authentication_method.data = method;
  properties.authentication_method.length = sizeof(method);
  memset(&m, 0, sizeof(m));
  m.type = MQTT_PACKET_TYPE_CONNECT;
  m.body.connect.protocol_version = MQTT_PROTOCOL_VERSION_5;
  m.body.connect.clean_start = 1;
  m.body.connect.client_identifier.data = client_identifier;
  m.body.connect.client_identifier.length = 1;
  m.body.connect.properties = &properties;
  FUZZ_CHECK(send_message(client, server, &m, 1, 0) == 1);
}

/* Connects the pair with a fixed CONNECT and CONNACK. */
static void connect_pair(endpoint *client, endpoint *server, int v5) {
  static const mqtt_byte client_identifier[] = { 'c' };
  mqtt_properties client_limits;
  mqtt_properties server_limits;
  mqtt_message m;
  memset(&client_limits, 0, sizeof(client_limits));
  client_limits.present = MQTT_PROPERTY(0x21) | MQTT_PROPERTY(0x22);
  client_limits.receive_maximum = 3;
  client_limits.topic_alias_maximum = 4;
  server_limits = client_limits;
  memset(&m, 0, sizeof(m));
  m.type = MQTT_PACKET_TYPE_CONNECT;
  m.body.connect.protocol_version = v5 ? MQTT_PROTOCOL_VERSION_5 : MQTT_PROTOCOL_VERSION_3_1_1;
  m.body.connect.clean_start = 1;
  m.body.connect.client_identifier.data = client_identifier;
  m.body.connect.client_identifier.length = 1;
  m.body.connect.properties = v5 ? &client_limits : NULL;
  FUZZ_CHECK(send_message(client, server, &m, v5, 0) == 1);
  FUZZ_CHECK(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
  memset(&m, 0, sizeof(m));
  m.type = MQTT_PACKET_TYPE_CONNACK;
  m.body.connack.properties = v5 ? &server_limits : NULL;
  FUZZ_CHECK(send_message(server, client, &m, v5, 0) == 1);
  FUZZ_CHECK(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
  FUZZ_CHECK(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  static endpoint client;
  static endpoint server;
  static built_message message;
  reader r;
  uint8_t config;
  int v5;
  static int stats_registered;
  if (!stats_registered) {
    stats_registered = 1;
    if (getenv("FUZZ_STATS")) {
      atexit(print_stats);
    }
  }
  r.data = data;
  r.size = size;
  r.at = 0;
  arena_used = 0;
  config = take(&r);
  v5 = (config >> 1u) & 1u;
  open_endpoint(&client, MQTT_CODEC_MODE_CLIENT);
  open_endpoint(&server, MQTT_CODEC_MODE_SERVER);
  if (config & 1u) {
    connect_pair(&client, &server, v5);
  } else if (v5 && (config & 4u)) {
    start_authentication(&client, &server);
  }
  while (more(&r)) {
    uint8_t header = take(&r);
    int from_server = header >> 7u;
    mqtt_packet_type type = (mqtt_packet_type)(1u + (header & 0x0Fu) % 15u);
    size_t split = take(&r);
    build(&r, type, v5, &message);
    if (!send_message(from_server ? &server : &client, from_server ? &client : &server, &message.message, v5, split)) {
      break;
    }
  }
  return 0;
}
