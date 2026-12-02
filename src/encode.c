#include "internal.h"

#include <string.h>

#define P(identifier) MQTT_PROPERTY(MQTT_PROPERTY_IDENTIFIER_##identifier)

#define TRY(expression)                                                                                                \
  do {                                                                                                                 \
    mqtt_result try_result = (expression);                                                                             \
    if (try_result != MQTT_RESULT_DONE) {                                                                              \
      return try_result;                                                                                               \
    }                                                                                                                  \
  } while (0)

static mqtt_result refuse(mqtt_codec *codec, mqtt_reason_code reason_code, const char *text) {
  codec->encoder.reason_code = reason_code;
  codec->encoder.reason_string = mqtt_codec__text(text);
  return MQTT_RESULT_ERROR;
}

static mqtt_sender self(const mqtt_codec *codec) {
  return codec->mode == MQTT_CODEC_MODE_CLIENT ? MQTT_SENDER_CLIENT : MQTT_SENDER_SERVER;
}

static int is_v5(const mqtt_codec *codec) {
  return codec->protocol_version == MQTT_PROTOCOL_VERSION_5;
}

static uint32_t vbi_size(size_t value) {
  return value < 128u ? 1u : value < 16384u ? 2u : value < 2097152u ? 3u : 4u;
}

/**
 * WRITER
 *
 * A writer with a NULL buffer only counts bytes. The encoder runs each packet through a counting writer first.
 */

typedef struct {
  mqtt_byte *out;
  size_t length;
} writer;

static void put_byte(writer *w, mqtt_byte byte) {
  if (w->out) {
    w->out[w->length] = byte;
  }
  w->length++;
}

static void put_bytes(writer *w, const mqtt_byte *data, size_t length) {
  if (w->out && length) {
    memcpy(w->out + w->length, data, length);
  }
  w->length += length;
}

static void put_int2(writer *w, uint32_t value) {
  put_byte(w, (mqtt_byte)(value >> 8u));
  put_byte(w, (mqtt_byte)value);
}

static void put_int4(writer *w, uint32_t value) {
  put_int2(w, value >> 16u);
  put_int2(w, value & 0xFFFFu);
}

static void put_vbi(writer *w, size_t value) {
  do {
    mqtt_byte byte = (mqtt_byte)(value & 0x7Fu);
    value >>= 7u;
    put_byte(w, value ? (mqtt_byte)(byte | 0x80u) : byte);
  } while (value);
}

static void put_string(writer *w, mqtt_int2 length, const mqtt_byte *data) {
  put_int2(w, length);
  put_bytes(w, data, length);
}

/**
 * PROPERTIES
 */

/* The properties present in the struct, with the arrays counted by their counts. */
static uint64_t present_properties(const mqtt_properties *p) {
  uint64_t present;
  if (!p) {
    return 0;
  }
  present = p->present & ~(P(SUBSCRIPTION_IDENTIFIER) | P(USER_PROPERTY));
  if (p->subscription_identifiers_count) {
    present |= P(SUBSCRIPTION_IDENTIFIER);
  }
  if (p->user_properties_count) {
    present |= P(USER_PROPERTY);
  }
  return present;
}

static uint32_t number_of(const mqtt_properties *p, mqtt_intv id) {
  switch (id) {
    case MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR:
      return p->payload_format_indicator;
    case MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL:
      return p->message_expiry_interval;
    case MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL:
      return p->session_expiry_interval;
    case MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE:
      return p->server_keep_alive;
    case MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION:
      return p->request_problem_information;
    case MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL:
      return p->will_delay_interval;
    case MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION:
      return p->request_response_information;
    case MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM:
      return p->receive_maximum;
    case MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM:
      return p->topic_alias_maximum;
    case MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS:
      return p->topic_alias;
    case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS:
      return p->maximum_qos;
    case MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE:
      return p->retain_available;
    case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE:
      return p->maximum_packet_size;
    case MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE:
      return p->wildcard_subscription_available;
    case MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE:
      return p->subscription_identifier_available;
    case MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE:
      return p->shared_subscription_available;
    default:
      return 0;
  }
}

/* A string or binary property. Both types have the same layout. */
static mqtt_utf8_string string_of(const mqtt_properties *p, mqtt_intv id) {
  mqtt_utf8_string none = { 0, NULL };
  switch (id) {
    case MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE:
      return p->content_type;
    case MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC:
      return p->response_topic;
    case MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA:
      none.length = p->correlation_data.length;
      none.data = p->correlation_data.data;
      return none;
    case MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER:
      return p->assigned_client_identifier;
    case MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD:
      return p->authentication_method;
    case MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA:
      none.length = p->authentication_data.length;
      none.data = p->authentication_data.data;
      return none;
    case MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION:
      return p->response_information;
    case MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE:
      return p->server_reference;
    case MQTT_PROPERTY_IDENTIFIER_REASON_STRING:
      return p->reason_string;
    default:
      return none;
  }
}

static unsigned int utf8_mode(const mqtt_codec *codec) {
  return MQTT_UTF8_STRING | (codec->settings->reject_utf8_control_characters ? MQTT_UTF8_CONTROLS : 0u);
}

static mqtt_result check_utf8(mqtt_codec *codec, mqtt_utf8_string string) {
  if (mqtt_codec__utf8_check(string.data, string.length, utf8_mode(codec))) {
    return refuse(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "a string is not valid UTF-8");
  }
  return MQTT_RESULT_DONE;
}

/* Checks a Topic Name or Topic Filter, and leaves the result of the check in `topic`. */
static mqtt_result check_topic(
    mqtt_codec *codec, mqtt_utf8_string string, uint8_t kind, mqtt_private_topic_state *topic) {
  mqtt_int2 i;
  TRY(check_utf8(codec, string));
  mqtt_codec__topic_init(topic, kind);
  for (i = 0; i < string.length; i++) {
    if (mqtt_codec__topic_step(topic, string.data[i])) {
      return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "a Topic Name or Topic Filter is not valid");
    }
  }
  if (mqtt_codec__topic_finish(topic)) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "a Topic Filter is not valid");
  }
  return MQTT_RESULT_DONE;
}

/* Checks a Topic Name that must not be empty. */
static mqtt_result check_topic_name(mqtt_codec *codec, mqtt_utf8_string string) {
  mqtt_private_topic_state topic;
  TRY(check_topic(codec, string, MQTT_TOPIC_NAME, &topic));
  if (string.length == 0) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "a Topic Name is empty");
  }
  return MQTT_RESULT_DONE;
}

static mqtt_result check_properties(mqtt_codec *codec, const mqtt_properties *p, mqtt_properties_context context) {
  uint64_t present = present_properties(p);
  mqtt_sender sender = self(codec);
  mqtt_intv id;
  size_t i;
  if (!p) {
    return MQTT_RESULT_DONE;
  }
  if (present & ~mqtt_codec__properties_allowed(context)) {
    return refuse(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "a property is not allowed in this packet");
  }
  if (p->subscription_identifiers_count > 1 && context != MQTT_PROPERTIES_PUBLISH) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "a property appears more than once");
  }
  for (id = 1; id <= MQTT_PROPERTY_IDENTIFIER_MAX; id++) {
    mqtt_property_type type = mqtt_codec__property_type_of(id);
    mqtt_reason_code reason_code;
    if (!(present & MQTT_PROPERTY(id))) {
      continue;
    }
    if (type == MQTT_PROPERTY_TYPE_BYTE || type == MQTT_PROPERTY_TYPE_INT2 || type == MQTT_PROPERTY_TYPE_INT4) {
      reason_code = mqtt_codec__check_number_property(id, number_of(p, id), codec->peer_limits.topic_alias_maximum);
      if (reason_code) {
        return refuse(codec, reason_code, "a property value is not valid");
      }
    } else if (type == MQTT_PROPERTY_TYPE_UTF8_STRING) {
      TRY(check_utf8(codec, string_of(p, id)));
    }
  }
  for (i = 0; i < p->subscription_identifiers_count; i++) {
    if (mqtt_codec__check_number_property(
            MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER, p->subscription_identifiers[i], 0)) {
      return refuse(codec,
          p->subscription_identifiers[i] > MQTT_MAX_INTV ? MQTT_REASON_CODE_MALFORMED_PACKET
                                                         : MQTT_REASON_CODE_PROTOCOL_ERROR,
          "a Subscription Identifier is not valid");
    }
  }
  for (i = 0; i < p->user_properties_count; i++) {
    TRY(check_utf8(codec, p->user_properties[i].name));
    TRY(check_utf8(codec, p->user_properties[i].value));
  }
  if (present & P(RESPONSE_TOPIC)) {
    TRY(check_topic_name(codec, p->response_topic));
  }
  if ((present & (P(REASON_STRING) | P(USER_PROPERTY))) &&
      mqtt_codec__problem_information_forbidden(codec, context, sender)) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "Request Problem Information 0 forbids this property");
  }
  if ((present & P(SUBSCRIPTION_IDENTIFIER)) && context == MQTT_PROPERTIES_PUBLISH && sender == MQTT_SENDER_CLIENT) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "a client PUBLISH has a Subscription Identifier");
  }
  if ((present & P(SUBSCRIPTION_IDENTIFIER)) && context == MQTT_PROPERTIES_SUBSCRIBE &&
      !codec->peer_limits.subscription_identifiers_available) {
    return refuse(
        codec, MQTT_REASON_CODE_SUBSCRIPTION_IDENTIFIERS_NOT_SUPPORTED, "Subscription Identifiers are not supported");
  }
  if ((present & P(RESPONSE_INFORMATION)) && !codec->session.request_response_information) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the CONNECT did not request Response Information");
  }
  if ((present & P(AUTHENTICATION_DATA)) && !(present & P(AUTHENTICATION_METHOD))) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "Authentication Data without an Authentication Method");
  }
  if ((present & P(AUTHENTICATION_METHOD)) && context != MQTT_PROPERTIES_CONNECT) {
    if (!codec->session.enhanced_authentication) {
      return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the CONNECT had no Authentication Method");
    }
    if (p->authentication_method.length != codec->session.authentication_method_length ||
        mqtt_codec__hash(p->authentication_method.data, p->authentication_method.length) !=
            codec->session.authentication_method_hash) {
      return refuse(codec, MQTT_REASON_CODE_BAD_AUTHENTICATION_METHOD, "the Authentication Method changed");
    }
  }
  if ((present & P(SESSION_EXPIRY_INTERVAL)) && context == MQTT_PROPERTIES_DISCONNECT &&
      (sender == MQTT_SENDER_SERVER ||
          (codec->session.connect_session_expiry_zero && p->session_expiry_interval != 0))) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the DISCONNECT cannot set a Session Expiry Interval");
  }
  return MQTT_RESULT_DONE;
}

static void put_property_list(writer *w, const mqtt_properties *p) {
  uint64_t present = present_properties(p);
  mqtt_intv id;
  size_t i;
  for (id = 1; id <= MQTT_PROPERTY_IDENTIFIER_MAX; id++) {
    if (!(present & MQTT_PROPERTY(id))) {
      continue;
    }
    if (id == MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER) {
      for (i = 0; i < p->subscription_identifiers_count; i++) {
        put_vbi(w, id);
        put_vbi(w, p->subscription_identifiers[i]);
      }
      continue;
    }
    if (id == MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY) {
      for (i = 0; i < p->user_properties_count; i++) {
        put_vbi(w, id);
        put_string(w, p->user_properties[i].name.length, p->user_properties[i].name.data);
        put_string(w, p->user_properties[i].value.length, p->user_properties[i].value.data);
      }
      continue;
    }
    put_vbi(w, id);
    switch (mqtt_codec__property_type_of(id)) {
      case MQTT_PROPERTY_TYPE_BYTE:
        put_byte(w, (mqtt_byte)number_of(p, id));
        break;
      case MQTT_PROPERTY_TYPE_INT2:
        put_int2(w, number_of(p, id));
        break;
      case MQTT_PROPERTY_TYPE_INT4:
        put_int4(w, number_of(p, id));
        break;
      default: {
        mqtt_utf8_string string = string_of(p, id);
        put_string(w, string.length, string.data);
        break;
      }
    }
  }
}

static void put_properties(writer *w, const mqtt_properties *p) {
  writer counter = { NULL, 0 };
  if (p) {
    put_property_list(&counter, p);
  }
  put_vbi(w, counter.length);
  if (p) {
    put_property_list(w, p);
  }
}

static int properties_empty(const mqtt_properties *p) {
  return present_properties(p) == 0;
}

/**
 * CHECKS
 */

static mqtt_result check_version_properties(mqtt_codec *codec, const mqtt_properties *p) {
  if (!is_v5(codec) && p) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "MQTT 3.1.1 packets have no properties");
  }
  return MQTT_RESULT_DONE;
}

static mqtt_result check_packet_identifier(mqtt_codec *codec, mqtt_int2 packet_identifier) {
  if (packet_identifier == 0) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the Packet Identifier is 0");
  }
  return MQTT_RESULT_DONE;
}

static mqtt_result check_reason_code(mqtt_codec *codec, mqtt_packet_type type, mqtt_byte reason_code) {
  if (!mqtt_codec__reason_code_valid(type, reason_code, codec->protocol_version, self(codec))) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the Reason Code is not valid for the packet");
  }
  return MQTT_RESULT_DONE;
}

static int payload_format_utf8(const mqtt_codec *codec, const mqtt_properties *p) {
  return codec->settings->validate_utf8_payloads && (present_properties(p) & P(PAYLOAD_FORMAT_INDICATOR)) &&
         p->payload_format_indicator == 1;
}

static mqtt_result check_connect(mqtt_codec *codec, const mqtt_connect_message *c) {
  int v5 = c->protocol_version == MQTT_PROTOCOL_VERSION_5;
  if (c->protocol_version != MQTT_PROTOCOL_VERSION_3_1_1 && !v5) {
    return refuse(codec, MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION, "the Protocol Version is not 4 or 5");
  }
  if (!v5 && (c->properties || c->will_properties)) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "MQTT 3.1.1 packets have no properties");
  }
  if (c->will_qos == 3 || (!c->will && (c->will_qos || c->will_retain))) {
    return refuse(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "the Will flags are not valid");
  }
  if (!v5 && c->password_present && !c->username_present) {
    return refuse(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "a Password needs a User Name in MQTT 3.1.1");
  }
  if (v5) {
    TRY(check_properties(codec, c->properties, MQTT_PROPERTIES_CONNECT));
  }
  TRY(check_utf8(codec, c->client_identifier));
  if (!v5 && c->client_identifier.length == 0 && !c->clean_start) {
    return refuse(
        codec, MQTT_REASON_CODE_CLIENT_IDENTIFIER_NOT_VALID, "an empty Client Identifier needs Clean Session 1");
  }
  if (c->will) {
    if (v5) {
      TRY(check_properties(codec, c->will_properties, MQTT_PROPERTIES_WILL));
    }
    TRY(check_topic_name(codec, c->will_topic));
    if (payload_format_utf8(codec, c->will_properties) &&
        mqtt_codec__utf8_check(c->will_payload.data, c->will_payload.length, 0)) {
      return refuse(codec, MQTT_REASON_CODE_PAYLOAD_FORMAT_INVALID, "the Will Payload is not valid UTF-8");
    }
  }
  if (c->username_present) {
    TRY(check_utf8(codec, c->username));
  }
  return MQTT_RESULT_DONE;
}

/**
 * A CONNACK that accepts the connection must fit the CONNECT. It assigns a Client Identifier for an empty one
 * [MQTT-3.2.2-16], and it supports the Will QoS and Will Retain [MQTT-3.2.2-12] [MQTT-3.2.2-13].
 */
static mqtt_result check_accepted_connect(mqtt_codec *codec, const mqtt_properties *p) {
  uint64_t present = present_properties(p);
  unsigned int maximum_qos = (present & P(MAXIMUM_QOS)) ? p->maximum_qos : 2u;
  unsigned int retain_available = (present & P(RETAIN_AVAILABLE)) ? p->retain_available : 1u;
  if (codec->session.empty_client_identifier && !(present & P(ASSIGNED_CLIENT_IDENTIFIER))) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the CONNACK needs an Assigned Client Identifier");
  }
  if (codec->session.will_qos > maximum_qos) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the Maximum QoS is below the Will QoS");
  }
  if (codec->session.will_retain && !retain_available) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "Retain is not available for the Will");
  }
  return MQTT_RESULT_DONE;
}

static mqtt_result check_connack(mqtt_codec *codec, const mqtt_connack_message *c) {
  TRY(check_version_properties(codec, c->properties));
  TRY(check_reason_code(codec, MQTT_PACKET_TYPE_CONNACK, c->reason_code));
  if (c->session_present && (c->reason_code != 0 || codec->session.clean_start)) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "Session Present must be 0");
  }
  if (is_v5(codec)) {
    TRY(check_properties(codec, c->properties, MQTT_PROPERTIES_CONNACK));
    if (c->reason_code == 0 && codec->session.enhanced_authentication &&
        !(present_properties(c->properties) & P(AUTHENTICATION_METHOD))) {
      return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the CONNACK needs the Authentication Method");
    }
    if (c->reason_code == 0) {
      TRY(check_accepted_connect(codec, c->properties));
    }
  }
  return MQTT_RESULT_DONE;
}

static mqtt_result check_publish(mqtt_codec *codec, const mqtt_publish_message *p) {
  mqtt_private_topic_state topic;
  if (p->qos == 3 || (p->dup && p->qos == 0)) {
    return refuse(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "the PUBLISH flags are not valid");
  }
  TRY(check_version_properties(codec, p->properties));
  TRY(check_topic(codec, p->topic_name, MQTT_TOPIC_NAME, &topic));
  if (p->topic_name.length == 0 && (!is_v5(codec) || !(present_properties(p->properties) & P(TOPIC_ALIAS)))) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the Topic Name is empty and there is no Topic Alias");
  }
  if (p->qos > 0) {
    TRY(check_packet_identifier(codec, p->packet_identifier));
  }
  if (is_v5(codec)) {
    TRY(check_properties(codec, p->properties, MQTT_PROPERTIES_PUBLISH));
  }
  if (p->qos > codec->peer_limits.maximum_qos) {
    return refuse(codec, MQTT_REASON_CODE_QOS_NOT_SUPPORTED, "the QoS is above the Maximum QoS");
  }
  if (p->retain && !codec->peer_limits.retain_available) {
    return refuse(codec, MQTT_REASON_CODE_RETAIN_NOT_SUPPORTED, "Retain is not available");
  }
  if (p->payload.data && payload_format_utf8(codec, p->properties) &&
      mqtt_codec__utf8_check(p->payload.data, p->payload.length, 0)) {
    return refuse(codec, MQTT_REASON_CODE_PAYLOAD_FORMAT_INVALID, "the payload is not valid UTF-8");
  }
  if (is_v5(codec) && p->qos > 0 && codec->send_quota == 0) {
    return refuse(codec, MQTT_REASON_CODE_RECEIVE_MAXIMUM_EXCEEDED, "the peer's Receive Maximum is reached");
  }
  return MQTT_RESULT_DONE;
}

static mqtt_result check_ack(mqtt_codec *codec, mqtt_packet_type type, const mqtt_ack_message *a) {
  TRY(check_packet_identifier(codec, a->packet_identifier));
  TRY(check_version_properties(codec, a->properties));
  TRY(check_reason_code(codec, type, a->reason_code));
  if (is_v5(codec)) {
    TRY(check_properties(codec, a->properties, MQTT_PROPERTIES_ACK));
  }
  return MQTT_RESULT_DONE;
}

static mqtt_result check_subscribe(mqtt_codec *codec, const mqtt_subscribe_message *s) {
  size_t i;
  TRY(check_packet_identifier(codec, s->packet_identifier));
  TRY(check_version_properties(codec, s->properties));
  if (is_v5(codec)) {
    TRY(check_properties(codec, s->properties, MQTT_PROPERTIES_SUBSCRIBE));
  }
  if (s->subscriptions_count == 0) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the SUBSCRIBE has no Topic Filters");
  }
  for (i = 0; i < s->subscriptions_count; i++) {
    const mqtt_subscription *subscription = &s->subscriptions[i];
    mqtt_subscription_options o = subscription->options;
    mqtt_private_topic_state topic;
    TRY(check_topic(
        codec, subscription->topic_filter, is_v5(codec) ? MQTT_TOPIC_FILTER_SHARED : MQTT_TOPIC_FILTER, &topic));
    if (topic.shared && !codec->peer_limits.shared_subscription_available) {
      return refuse(
          codec, MQTT_REASON_CODE_SHARED_SUBSCRIPTIONS_NOT_SUPPORTED, "Shared Subscriptions are not supported");
    }
    if (topic.wildcard && !codec->peer_limits.wildcard_subscription_available) {
      return refuse(
          codec, MQTT_REASON_CODE_WILDCARD_SUBSCRIPTIONS_NOT_SUPPORTED, "Wildcard Subscriptions are not supported");
    }
    if (is_v5(codec)) {
      if (o.qos == 3 || o.retain_handling == 3 || (o.no_local && topic.shared)) {
        return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "a Subscription Option is not valid");
      }
    } else if (o.qos == 3 || o.no_local || o.retain_as_published || o.retain_handling) {
      return refuse(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "the Requested QoS byte is not valid");
    }
  }
  return MQTT_RESULT_DONE;
}

static mqtt_result check_suback(mqtt_codec *codec, mqtt_packet_type type, const mqtt_suback_message *s) {
  size_t i;
  TRY(check_packet_identifier(codec, s->packet_identifier));
  TRY(check_version_properties(codec, s->properties));
  if (is_v5(codec)) {
    TRY(check_properties(
        codec, s->properties, type == MQTT_PACKET_TYPE_SUBACK ? MQTT_PROPERTIES_SUBACK : MQTT_PROPERTIES_UNSUBACK));
  }
  if (type == MQTT_PACKET_TYPE_UNSUBACK && !is_v5(codec)) {
    if (s->reason_codes_count) {
      return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "an MQTT 3.1.1 UNSUBACK has no Reason Codes");
    }
    return MQTT_RESULT_DONE;
  }
  if (s->reason_codes_count == 0) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the packet has no Reason Codes");
  }
  for (i = 0; i < s->reason_codes_count; i++) {
    TRY(check_reason_code(codec, type, s->reason_codes[i]));
  }
  return MQTT_RESULT_DONE;
}

static mqtt_result check_unsubscribe(mqtt_codec *codec, const mqtt_unsubscribe_message *u) {
  size_t i;
  TRY(check_packet_identifier(codec, u->packet_identifier));
  TRY(check_version_properties(codec, u->properties));
  if (is_v5(codec)) {
    TRY(check_properties(codec, u->properties, MQTT_PROPERTIES_UNSUBSCRIBE));
  }
  if (u->topic_filters_count == 0) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the UNSUBSCRIBE has no Topic Filters");
  }
  for (i = 0; i < u->topic_filters_count; i++) {
    mqtt_private_topic_state topic;
    TRY(check_topic(codec, u->topic_filters[i], is_v5(codec) ? MQTT_TOPIC_FILTER_SHARED : MQTT_TOPIC_FILTER, &topic));
  }
  return MQTT_RESULT_DONE;
}

static mqtt_result check_reason_message(mqtt_codec *codec, mqtt_packet_type type, const mqtt_reason_message *r) {
  TRY(check_version_properties(codec, r->properties));
  TRY(check_reason_code(codec, type, r->reason_code));
  if (type == MQTT_PACKET_TYPE_AUTH && !mqtt_codec__auth_reason_code_allowed(codec, r->reason_code, self(codec))) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the AUTH is out of turn, or has the wrong Reason Code");
  }
  if (is_v5(codec)) {
    TRY(check_properties(
        codec, r->properties, type == MQTT_PACKET_TYPE_AUTH ? MQTT_PROPERTIES_AUTH : MQTT_PROPERTIES_DISCONNECT));
  }
  if (type == MQTT_PACKET_TYPE_AUTH && !(present_properties(r->properties) & P(AUTHENTICATION_METHOD))) {
    return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the AUTH packet needs the Authentication Method");
  }
  return MQTT_RESULT_DONE;
}

/* Checks the one packet that can follow a decoder error: a CONNACK that refuses, or a DISCONNECT with an error. */
static mqtt_result check_error_reply(mqtt_codec *codec, const mqtt_message *m) {
  if (codec->session.error_reply == MQTT_ERROR_REPLY_CONNACK && m->type == MQTT_PACKET_TYPE_CONNACK &&
      m->body.connack.reason_code != 0) {
    return MQTT_RESULT_DONE;
  }
  if (codec->session.error_reply == MQTT_ERROR_REPLY_DISCONNECT && m->type == MQTT_PACKET_TYPE_DISCONNECT &&
      m->body.disconnect.reason_code >= 0x80u) {
    return MQTT_RESULT_DONE;
  }
  return refuse(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "after an error, only a packet that reports it can follow");
}

static mqtt_result check_message(mqtt_codec *codec, const mqtt_message *m) {
  mqtt_reason_code reason_code;
  if (m->type < MQTT_PACKET_TYPE_CONNECT || m->type > MQTT_PACKET_TYPE_AUTH) {
    return refuse(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "the packet type is not valid");
  }
  if (codec->connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED && codec->session.error_reply) {
    TRY(check_error_reply(codec, m));
    return m->type == MQTT_PACKET_TYPE_CONNACK ? check_connack(codec, &m->body.connack)
                                               : check_reason_message(codec, m->type, &m->body.disconnect);
  }
  reason_code = mqtt_codec__check_flow(codec, m->type, self(codec));
  if (reason_code) {
    return refuse(codec, reason_code, "the packet is not allowed in this direction or connection state");
  }
  switch (m->type) {
    case MQTT_PACKET_TYPE_CONNECT:
      return check_connect(codec, &m->body.connect);
    case MQTT_PACKET_TYPE_CONNACK:
      return check_connack(codec, &m->body.connack);
    case MQTT_PACKET_TYPE_PUBLISH:
      return check_publish(codec, &m->body.publish);
    case MQTT_PACKET_TYPE_PUBACK:
    case MQTT_PACKET_TYPE_PUBREC:
    case MQTT_PACKET_TYPE_PUBREL:
    case MQTT_PACKET_TYPE_PUBCOMP:
      return check_ack(codec, m->type, &m->body.puback);
    case MQTT_PACKET_TYPE_SUBSCRIBE:
      return check_subscribe(codec, &m->body.subscribe);
    case MQTT_PACKET_TYPE_SUBACK:
    case MQTT_PACKET_TYPE_UNSUBACK:
      return check_suback(codec, m->type, &m->body.suback);
    case MQTT_PACKET_TYPE_UNSUBSCRIBE:
      return check_unsubscribe(codec, &m->body.unsubscribe);
    case MQTT_PACKET_TYPE_DISCONNECT:
    case MQTT_PACKET_TYPE_AUTH:
      return check_reason_message(codec, m->type, &m->body.disconnect);
    case MQTT_PACKET_TYPE_PINGREQ:
    case MQTT_PACKET_TYPE_PINGRESP:
      return MQTT_RESULT_DONE;
  }
  return MQTT_RESULT_DONE;
}

/**
 * PACKET BODIES
 */

static void put_connect(writer *w, const mqtt_connect_message *c) {
  static const mqtt_byte name[] = { 0x00, 0x04, 'M', 'Q', 'T', 'T' };
  int v5 = c->protocol_version == MQTT_PROTOCOL_VERSION_5;
  put_bytes(w, name, sizeof(name));
  put_byte(w, c->protocol_version);
  put_byte(w,
      (mqtt_byte)((c->username_present << 7u) | (c->password_present << 6u) | (c->will_retain << 5u) |
                  (c->will_qos << 3u) | (c->will << 2u) | (c->clean_start << 1u)));
  put_int2(w, c->keep_alive);
  if (v5) {
    put_properties(w, c->properties);
  }
  put_string(w, c->client_identifier.length, c->client_identifier.data);
  if (c->will) {
    if (v5) {
      put_properties(w, c->will_properties);
    }
    put_string(w, c->will_topic.length, c->will_topic.data);
    put_string(w, c->will_payload.length, c->will_payload.data);
  }
  if (c->username_present) {
    put_string(w, c->username.length, c->username.data);
  }
  if (c->password_present) {
    put_string(w, c->password.length, c->password.data);
  }
}

/* The Reason Code and properties at the end of an acknowledgement, DISCONNECT, or AUTH, in the shortest form. */
static void put_reason_tail(writer *w, const mqtt_codec *codec, mqtt_byte reason_code, const mqtt_properties *p) {
  if (!is_v5(codec) || (reason_code == 0 && properties_empty(p))) {
    return;
  }
  put_byte(w, reason_code);
  if (!properties_empty(p)) {
    put_properties(w, p);
  }
}

static void put_body(writer *w, const mqtt_codec *codec, const mqtt_message *m) {
  size_t i;
  int v5 = is_v5(codec);
  switch (m->type) {
    case MQTT_PACKET_TYPE_CONNECT:
      put_connect(w, &m->body.connect);
      break;
    case MQTT_PACKET_TYPE_CONNACK:
      put_byte(w, m->body.connack.session_present);
      put_byte(w, m->body.connack.reason_code);
      if (v5) {
        put_properties(w, m->body.connack.properties);
      }
      break;
    case MQTT_PACKET_TYPE_PUBLISH: {
      const mqtt_publish_message *p = &m->body.publish;
      put_string(w, p->topic_name.length, p->topic_name.data);
      if (p->qos > 0) {
        put_int2(w, p->packet_identifier);
      }
      if (v5) {
        put_properties(w, p->properties);
      }
      if (p->payload.data) {
        put_bytes(w, p->payload.data, p->payload.length);
      }
      break;
    }
    case MQTT_PACKET_TYPE_PUBACK:
    case MQTT_PACKET_TYPE_PUBREC:
    case MQTT_PACKET_TYPE_PUBREL:
    case MQTT_PACKET_TYPE_PUBCOMP:
      put_int2(w, m->body.puback.packet_identifier);
      put_reason_tail(w, codec, m->body.puback.reason_code, m->body.puback.properties);
      break;
    case MQTT_PACKET_TYPE_SUBSCRIBE: {
      const mqtt_subscribe_message *s = &m->body.subscribe;
      put_int2(w, s->packet_identifier);
      if (v5) {
        put_properties(w, s->properties);
      }
      for (i = 0; i < s->subscriptions_count; i++) {
        mqtt_subscription_options o = s->subscriptions[i].options;
        put_string(w, s->subscriptions[i].topic_filter.length, s->subscriptions[i].topic_filter.data);
        put_byte(
            w, (mqtt_byte)(o.qos | (o.no_local << 2u) | (o.retain_as_published << 3u) | (o.retain_handling << 4u)));
      }
      break;
    }
    case MQTT_PACKET_TYPE_SUBACK:
    case MQTT_PACKET_TYPE_UNSUBACK:
      put_int2(w, m->body.suback.packet_identifier);
      if (v5) {
        put_properties(w, m->body.suback.properties);
      }
      put_bytes(w, m->body.suback.reason_codes, m->body.suback.reason_codes_count);
      break;
    case MQTT_PACKET_TYPE_UNSUBSCRIBE:
      put_int2(w, m->body.unsubscribe.packet_identifier);
      if (v5) {
        put_properties(w, m->body.unsubscribe.properties);
      }
      for (i = 0; i < m->body.unsubscribe.topic_filters_count; i++) {
        put_string(w, m->body.unsubscribe.topic_filters[i].length, m->body.unsubscribe.topic_filters[i].data);
      }
      break;
    case MQTT_PACKET_TYPE_DISCONNECT:
    case MQTT_PACKET_TYPE_AUTH:
      put_reason_tail(w, codec, m->body.disconnect.reason_code, m->body.disconnect.properties);
      break;
    case MQTT_PACKET_TYPE_PINGREQ:
    case MQTT_PACKET_TYPE_PINGRESP:
      break;
  }
}

static mqtt_byte first_byte(const mqtt_message *m) {
  mqtt_byte byte = (mqtt_byte)(m->type << 4u);
  if (m->type == MQTT_PACKET_TYPE_PUBLISH) {
    const mqtt_publish_message *p = &m->body.publish;
    byte = (mqtt_byte)(byte | (p->dup << 3u) | (p->qos << 1u) | p->retain);
  } else if (m->type == MQTT_PACKET_TYPE_PUBREL || m->type == MQTT_PACKET_TYPE_SUBSCRIBE ||
             m->type == MQTT_PACKET_TYPE_UNSUBSCRIBE) {
    byte |= 0x02u;
  }
  return byte;
}

/**
 * STATE
 */

static void after_connect(mqtt_codec *codec, const mqtt_connect_message *c) {
  const mqtt_properties *p = c->properties;
  uint64_t present = present_properties(p);
  codec->protocol_version = c->protocol_version;
  codec->connection_state = MQTT_CODEC_CONNECTION_STATE_CONNECTING;
  codec->session.clean_start = c->clean_start;
  codec->session.enhanced_authentication = (present & P(AUTHENTICATION_METHOD)) != 0;
  codec->session.authenticating = codec->session.enhanced_authentication;
  codec->session.client_auth_turn = 0;
  codec->session.empty_client_identifier = c->client_identifier.length == 0;
  codec->session.will_qos = c->will ? c->will_qos & 3u : 0u;
  codec->session.will_retain = c->will ? c->will_retain & 1u : 0u;
  codec->session.request_problem_information =
      (present & P(REQUEST_PROBLEM_INFORMATION)) ? p->request_problem_information & 1u : 1u;
  codec->session.request_response_information =
      (present & P(REQUEST_RESPONSE_INFORMATION)) ? p->request_response_information & 1u : 0u;
  codec->session.connect_session_expiry_zero =
      !(present & P(SESSION_EXPIRY_INTERVAL)) || p->session_expiry_interval == 0;
  if (present & P(AUTHENTICATION_METHOD)) {
    codec->session.authentication_method_length = p->authentication_method.length;
    codec->session.authentication_method_hash =
        mqtt_codec__hash(p->authentication_method.data, p->authentication_method.length);
  }
  if (present & P(RECEIVE_MAXIMUM)) {
    codec->local_limits.receive_maximum = p->receive_maximum;
  }
  if (present & P(MAXIMUM_PACKET_SIZE)) {
    codec->local_limits.maximum_packet_size = p->maximum_packet_size;
  }
  if (present & P(TOPIC_ALIAS_MAXIMUM)) {
    codec->local_limits.topic_alias_maximum = p->topic_alias_maximum;
  }
}

static void after_connack(mqtt_codec *codec, const mqtt_connack_message *c) {
  const mqtt_properties *p = c->properties;
  uint64_t present = present_properties(p);
  mqtt_codec_limits *limits = &codec->local_limits;
  codec->session.authenticating = 0;
  if (c->reason_code != 0) {
    codec->connection_state = MQTT_CODEC_CONNECTION_STATE_CLOSED;
    return;
  }
  codec->connection_state = MQTT_CODEC_CONNECTION_STATE_CONNECTED;
  if (present & P(RECEIVE_MAXIMUM)) {
    limits->receive_maximum = p->receive_maximum;
  }
  if (present & P(MAXIMUM_PACKET_SIZE)) {
    limits->maximum_packet_size = p->maximum_packet_size;
  }
  if (present & P(TOPIC_ALIAS_MAXIMUM)) {
    limits->topic_alias_maximum = p->topic_alias_maximum;
  }
  if (present & P(MAXIMUM_QOS)) {
    limits->maximum_qos = p->maximum_qos;
  }
  if (present & P(RETAIN_AVAILABLE)) {
    limits->retain_available = p->retain_available & 1u;
  }
  if (present & P(WILDCARD_SUBSCRIPTION_AVAILABLE)) {
    limits->wildcard_subscription_available = p->wildcard_subscription_available & 1u;
  }
  if (present & P(SUBSCRIPTION_IDENTIFIER_AVAILABLE)) {
    limits->subscription_identifiers_available = p->subscription_identifier_available & 1u;
  }
  if (present & P(SHARED_SUBSCRIPTION_AVAILABLE)) {
    limits->shared_subscription_available = p->shared_subscription_available & 1u;
  }
}

static void after_encode(mqtt_codec *codec, const mqtt_message *m) {
  codec->session.error_reply = MQTT_ERROR_REPLY_NONE;
  switch (m->type) {
    case MQTT_PACKET_TYPE_CONNECT:
      after_connect(codec, &m->body.connect);
      break;
    case MQTT_PACKET_TYPE_CONNACK:
      after_connack(codec, &m->body.connack);
      break;
    case MQTT_PACKET_TYPE_PUBLISH:
      if (is_v5(codec) && m->body.publish.qos > 0) {
        codec->encoder.quota_used++;
        mqtt_codec__update_send_quota(codec);
      }
      break;
    case MQTT_PACKET_TYPE_PUBACK:
    case MQTT_PACKET_TYPE_PUBREC:
    case MQTT_PACKET_TYPE_PUBCOMP:
      if (is_v5(codec) && codec->decoder.inbound_quota_used > 0 &&
          (m->type != MQTT_PACKET_TYPE_PUBREC || m->body.pubrec.reason_code >= 0x80u)) {
        codec->decoder.inbound_quota_used--;
      }
      break;
    case MQTT_PACKET_TYPE_DISCONNECT:
      codec->connection_state = MQTT_CODEC_CONNECTION_STATE_CLOSED;
      break;
    case MQTT_PACKET_TYPE_AUTH:
      mqtt_codec__after_auth(codec, m->body.auth.reason_code);
      break;
    default:
      break;
  }
}

mqtt_result mqtt_codec_encode(
    mqtt_codec *codec, const mqtt_message *message, mqtt_byte *out, size_t capacity, size_t *length) {
  writer counter = { NULL, 0 };
  writer w;
  size_t external = 0;
  size_t remaining;
  uint64_t total;
  *length = 0;
  TRY(check_message(codec, message));
  put_body(&counter, codec, message);
  if (message->type == MQTT_PACKET_TYPE_PUBLISH && !message->body.publish.payload.data) {
    external = message->body.publish.payload.length;
  }
  remaining = counter.length + external;
  if (remaining < counter.length || remaining > MQTT_MAX_INTV) {
    return refuse(codec, MQTT_REASON_CODE_PACKET_TOO_LARGE, "the packet is larger than MQTT allows");
  }
  total = 1u + vbi_size(remaining) + (uint64_t)remaining;
  if (total > codec->peer_limits.maximum_packet_size) {
    return refuse(codec, MQTT_REASON_CODE_PACKET_TOO_LARGE, "the packet is larger than the peer's Maximum Packet Size");
  }
  *length = (size_t)total - external;
  if (!out || capacity < *length) {
    return MQTT_RESULT_BUFFER_TOO_SMALL;
  }
  w.out = out;
  w.length = 0;
  put_byte(&w, first_byte(message));
  put_vbi(&w, remaining);
  put_body(&w, codec, message);
  after_encode(codec, message);
  return MQTT_RESULT_DONE;
}
