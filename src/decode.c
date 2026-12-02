#include "internal.h"

#include <string.h>

/**
 * The decoder is a set of resumable functions. Each one keeps its position in a step field, so it can return when
 * the input runs out and continue at the same place on the next call. AWAIT runs a read until it returns
 * MQTT_RESULT_DONE, and returns any other result to the caller. Each AWAIT must be on its own line, because the
 * line number is the step. An AWAIT must not sit inside a switch statement, and no local variable keeps its value
 * across one.
 */
#define BEGIN(step)                                                                                                    \
  switch (step) {                                                                                                      \
    case 0:
#define AWAIT(step, read)                                                                                              \
  do {                                                                                                                 \
    (step) = __LINE__;                                                                                                 \
    case __LINE__: {                                                                                                   \
      mqtt_result await_result = (read);                                                                               \
      if (await_result != MQTT_RESULT_DONE) {                                                                          \
        return await_result;                                                                                           \
      }                                                                                                                \
    }                                                                                                                  \
  } while (0)
#define END(step)                                                                                                      \
  }                                                                                                                    \
  (step) = 0

/* What read_field checks as it reads a field. */
#define FIELD_UTF8 1u         /* A UTF-8 Encoded String. */
#define FIELD_TOPIC 2u        /* A Topic Name or Topic Filter, with the kind in decoder.topic. */
#define FIELD_HASH 4u         /* Hash the bytes into decoder.hash. */
#define FIELD_PAYLOAD_UTF8 8u /* A payload with Payload Format Indicator 1. */

#define D (&codec->decoder)

/**
 * ERRORS
 */

static mqtt_result fail_at(mqtt_codec *codec, size_t offset, mqtt_reason_code reason_code, const char *text) {
  codec->decoder.reason_code = reason_code;
  codec->decoder.reason_string = mqtt_codec__text(text);
  codec->decoder.data_parsed = offset;
  return MQTT_RESULT_ERROR;
}

/* An error at the next byte, which the decoder has not read. */
static mqtt_result fail_here(mqtt_codec *codec, mqtt_reason_code reason_code, const char *text) {
  return fail_at(codec, codec->decoder.data_parsed, reason_code, text);
}

/* An error caused by the byte that the decoder read last. */
static mqtt_result fail_last(mqtt_codec *codec, mqtt_reason_code reason_code, const char *text) {
  size_t offset = codec->decoder.data_parsed;
  return fail_at(codec, offset ? offset - 1 : 0, reason_code, text);
}

static mqtt_result callback_result(mqtt_codec *codec, mqtt_result result) {
  int fail_called = codec->decoder.fail_called;
  codec->decoder.fail_called = 0;
  if (result == MQTT_RESULT_DONE) {
    /* The connection is closed when the callback encoded a DISCONNECT or a CONNACK that refuses. */
    return codec->connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED ? MQTT_RESULT_CLOSE_CONNECTION
                                                                         : MQTT_RESULT_DONE;
  }
  if (fail_called) {
    size_t offset = codec->decoder.data_parsed;
    codec->decoder.data_parsed = offset ? offset - 1 : 0;
    return MQTT_RESULT_ERROR;
  }
  return fail_last(codec, MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR, "a callback returned an error");
}

/* Runs an optional callback. CALL0 is for callbacks with no arguments. */
#define CALL0(cb) ((cb) ? callback_result(codec, (cb)(codec)) : MQTT_RESULT_DONE)
#define CALL(cb, ...) ((cb) ? callback_result(codec, (cb)(codec, __VA_ARGS__)) : MQTT_RESULT_DONE)
#define TRY(expression)                                                                                                \
  do {                                                                                                                 \
    mqtt_result try_result = (expression);                                                                             \
    if (try_result != MQTT_RESULT_DONE) {                                                                              \
      return try_result;                                                                                               \
    }                                                                                                                  \
  } while (0)

/**
 * FIELDS
 */

/* The bytes left in the innermost part that the decoder is reading: the property list or the packet. */
static mqtt_intv bytes_left(const mqtt_codec *codec) {
  return codec->decoder.in_properties ? codec->decoder.properties_remaining : codec->decoder.bytes_remaining;
}

static void consume(mqtt_codec *codec, size_t count) {
  D->data_parsed += count;
  D->bytes_remaining -= (mqtt_intv)count;
  if (D->in_properties) {
    D->properties_remaining -= (mqtt_intv)count;
  }
}

/* Checks that a byte is in the packet and in the input. */
static mqtt_result need_byte(mqtt_codec *codec) {
  if (bytes_left(codec) == 0) {
    return fail_last(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "a field runs past the end of the packet");
  }
  if (D->data_parsed == D->data_length) {
    return MQTT_RESULT_CONTINUE;
  }
  return MQTT_RESULT_DONE;
}

/* Reads a big-endian integer of 1, 2, or 4 bytes into decoder.number. */
static mqtt_result read_number(mqtt_codec *codec, uint8_t size) {
  while (D->number_bytes < size) {
    TRY(need_byte(codec));
    if (D->number_bytes == 0) {
      D->number = 0;
    }
    D->number = (D->number << 8u) | D->data[D->data_parsed];
    D->number_bytes++;
    consume(codec, 1);
  }
  D->number_bytes = 0;
  return MQTT_RESULT_DONE;
}

/**
 * The Protocol Version of the packet that the decoder reads, or 0 when the decoder does not know it yet. A server
 * learns it from the CONNECT, which the decoder reads before it sets codec.protocol_version.
 */
static mqtt_byte packet_version(const mqtt_codec *codec) {
  if (codec->protocol_version != 0) {
    return codec->protocol_version;
  }
  return D->packet.header.type == MQTT_PACKET_TYPE_CONNECT ? D->packet.body.connect.protocol_version : 0;
}

/* MQTT 5.0 needs each Variable Byte Integer in the fewest bytes [MQTT-1.5.5-1]. MQTT 3.1.1 has no such rule. */
static const char PADDED_VBI[] = "a Variable Byte Integer is longer than it needs";

/* Adds one byte of a Variable Byte Integer. Returns DONE at the last byte, CONTINUE before it, or ERROR. */
static mqtt_result vbi_byte(mqtt_codec *codec, mqtt_byte byte) {
  if (D->number_bytes == 0) {
    D->number = 0;
  }
  D->number |= (uint32_t)(byte & 0x7Fu) << (7u * D->number_bytes);
  D->number_bytes++;
  if (byte & 0x80u) {
    if (D->number_bytes == 4) {
      return fail_last(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "a Variable Byte Integer is longer than 4 bytes");
    }
    return MQTT_RESULT_CONTINUE;
  }
  if (D->number_bytes > 1 && byte == 0) {
    mqtt_byte version = packet_version(codec);
    if (version == MQTT_PROTOCOL_VERSION_5) {
      return fail_last(codec, MQTT_REASON_CODE_MALFORMED_PACKET, PADDED_VBI);
    }
    if (version == 0) {
      D->padded_length = 1;
    }
  }
  D->number_bytes = 0;
  return MQTT_RESULT_DONE;
}

/* Reads a Variable Byte Integer into decoder.number. */
static mqtt_result read_vbi(mqtt_codec *codec) {
  for (;;) {
    mqtt_result result;
    TRY(need_byte(codec));
    consume(codec, 1);
    result = vbi_byte(codec, D->data[D->data_parsed - 1]);
    if (result != MQTT_RESULT_CONTINUE) {
      return result;
    }
  }
}

static mqtt_result check_field_byte(mqtt_codec *codec, mqtt_byte byte) {
  unsigned int flags = D->field_flags;
  if (flags & (FIELD_UTF8 | FIELD_PAYLOAD_UTF8)) {
    unsigned int mode = 0;
    if (flags & FIELD_UTF8) {
      mode = MQTT_UTF8_STRING | (codec->settings->reject_utf8_control_characters ? MQTT_UTF8_CONTROLS : 0u);
    }
    if (mqtt_codec__utf8_step(&D->utf8_state, &D->utf8_code_point, byte, mode)) {
      return fail_here(codec,
          (flags & FIELD_UTF8) ? MQTT_REASON_CODE_MALFORMED_PACKET : MQTT_REASON_CODE_PAYLOAD_FORMAT_INVALID,
          "a field is not valid UTF-8");
    }
  }
  if (flags & FIELD_TOPIC) {
    mqtt_reason_code reason_code = mqtt_codec__topic_step(&D->topic, byte);
    if (reason_code) {
      return fail_here(codec, reason_code, "a Topic Name or Topic Filter is not valid");
    }
  }
  if (flags & FIELD_HASH) {
    D->hash = mqtt_codec__hash_step(D->hash, byte);
  }
  return MQTT_RESULT_DONE;
}

static mqtt_result check_field_end(mqtt_codec *codec) {
  unsigned int flags = D->field_flags;
  if ((flags & (FIELD_UTF8 | FIELD_PAYLOAD_UTF8)) && D->utf8_state != MQTT_UTF8_ACCEPT) {
    return fail_last(codec,
        (flags & FIELD_UTF8) ? MQTT_REASON_CODE_MALFORMED_PACKET : MQTT_REASON_CODE_PAYLOAD_FORMAT_INVALID,
        "a field ends inside a UTF-8 character");
  }
  if (flags & FIELD_TOPIC) {
    mqtt_reason_code reason_code = mqtt_codec__topic_finish(&D->topic);
    if (reason_code) {
      return fail_last(codec, reason_code, "a Topic Filter is not valid");
    }
  }
  return MQTT_RESULT_DONE;
}

/**
 * Reads a field with a 2-byte length. It sends each part of the field that ends at the end of the input to `cb`.
 * It keeps the last part for field_done, so the caller can check the whole field before the callback sees it.
 * For a topic, the caller sets decoder.topic.kind before the read.
 */
static mqtt_result read_field(mqtt_codec *codec, unsigned int flags, mqtt_binary_cb cb) {
  size_t start;
  size_t count = 0;
  if (!D->field_started) {
    TRY(read_number(codec, 2));
    D->field_started = 1;
    D->field_length = (mqtt_int2)D->number;
    D->field_read = 0;
    D->field_flags = flags;
    D->utf8_state = MQTT_UTF8_ACCEPT;
    D->utf8_code_point = 0;
    D->hash = MQTT_HASH_INIT;
    mqtt_codec__topic_init(&D->topic, D->topic.kind);
    if (D->field_length > bytes_left(codec)) {
      return fail_last(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "a field is longer than the rest of the packet");
    }
  }
  start = D->data_parsed;
  while (D->field_read < D->field_length && start + count < D->data_length) {
    D->data_parsed = start + count;
    TRY(check_field_byte(codec, D->data[start + count]));
    count++;
    D->field_read++;
  }
  D->data_parsed = start;
  consume(codec, count);
  D->chunk_start = start;
  if (D->field_read < D->field_length) {
    if (count > 0) {
      TRY(CALL(cb, D->data + start, (mqtt_int2)count, D->field_length));
    }
    return MQTT_RESULT_CONTINUE;
  }
  return check_field_end(codec);
}

/* Sends the last part of the field that read_field finished. */
static mqtt_result field_done(mqtt_codec *codec, mqtt_binary_cb cb) {
  D->field_started = 0;
  if (D->field_length == 0) {
    return CALL(cb, NULL, 0, 0);
  }
  return CALL(cb, D->data + D->chunk_start, (mqtt_int2)(D->data_parsed - D->chunk_start), D->field_length);
}

/* Reads the rest of the packet as a payload, and sends it to `cb` in parts. */
static mqtt_result read_payload(mqtt_codec *codec, unsigned int flags, mqtt_payload_cb cb) {
  size_t start = D->data_parsed;
  size_t count;
  size_t i;
  if (!D->payload_started) {
    D->payload_started = 1;
    D->payload_length = D->bytes_remaining;
    D->payload_read = 0;
    D->field_flags = flags;
    D->utf8_state = MQTT_UTF8_ACCEPT;
    D->utf8_code_point = 0;
    if (D->payload_length == 0) {
      D->payload_started = 0;
      return CALL(cb, NULL, 0, 0);
    }
  }
  count = D->data_length - start;
  if (count > D->payload_length - D->payload_read) {
    count = D->payload_length - D->payload_read;
  }
  if (flags) {
    for (i = 0; i < count; i++) {
      D->data_parsed = start + i;
      TRY(check_field_byte(codec, D->data[start + i]));
    }
    D->data_parsed = start;
  }
  consume(codec, count);
  D->payload_read += count;
  if (D->payload_read < D->payload_length) {
    if (count > 0) {
      TRY(CALL(cb, D->data + start, count, D->payload_length));
    }
    return MQTT_RESULT_CONTINUE;
  }
  TRY(check_field_end(codec));
  D->payload_started = 0;
  return CALL(cb, D->data + start, count, D->payload_length);
}

/**
 * PROPERTIES
 */

static mqtt_sender peer(const mqtt_codec *codec) {
  return codec->mode == MQTT_CODEC_MODE_SERVER ? MQTT_SENDER_CLIENT : MQTT_SENDER_SERVER;
}

static uint8_t number_size(mqtt_property_type type) {
  switch (type) {
    case MQTT_PROPERTY_TYPE_BYTE:
      return 1;
    case MQTT_PROPERTY_TYPE_INT2:
      return 2;
    default:
      return 4;
  }
}

static mqtt_binary_cb string_property_callback(const mqtt_codec_settings *s, mqtt_intv identifier) {
  switch (identifier) {
    case MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE:
      return s->on_property_content_type;
    case MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC:
      return s->on_property_response_topic;
    case MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA:
      return s->on_property_correlation_data;
    case MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER:
      return s->on_property_assigned_client_identifier;
    case MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD:
      return s->on_property_authentication_method;
    case MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA:
      return s->on_property_authentication_data;
    case MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION:
      return s->on_property_response_information;
    case MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE:
      return s->on_property_server_reference;
    case MQTT_PROPERTY_IDENTIFIER_REASON_STRING:
      return s->on_property_reason_string;
    default:
      return NULL;
  }
}

static unsigned int string_property_flags(mqtt_intv identifier) {
  switch (identifier) {
    case MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA:
    case MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA:
      return 0;
    case MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC:
      return FIELD_UTF8 | FIELD_TOPIC;
    case MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD:
      return FIELD_UTF8 | FIELD_HASH;
    default:
      return FIELD_UTF8;
  }
}

static mqtt_result number_property_callback(mqtt_codec *codec, mqtt_intv identifier, uint32_t value) {
  const mqtt_codec_settings *s = codec->settings;
  switch (identifier) {
    case MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR:
      return CALL(s->on_property_payload_format_indicator, (mqtt_byte)value);
    case MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL:
      return CALL(s->on_property_message_expiry_interval, value);
    case MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER:
      return CALL(s->on_property_subscription_identifier, value);
    case MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL:
      return CALL(s->on_property_session_expiry_interval, value);
    case MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE:
      return CALL(s->on_property_server_keep_alive, (mqtt_int2)value);
    case MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION:
      return CALL(s->on_property_request_problem_information, (mqtt_byte)value);
    case MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL:
      return CALL(s->on_property_will_delay_interval, value);
    case MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION:
      return CALL(s->on_property_request_response_information, (mqtt_byte)value);
    case MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM:
      return CALL(s->on_property_receive_maximum, (mqtt_int2)value);
    case MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM:
      return CALL(s->on_property_topic_alias_maximum, (mqtt_int2)value);
    case MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS:
      return CALL(s->on_property_topic_alias, (mqtt_int2)value);
    case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS:
      return CALL(s->on_property_maximum_qos, (mqtt_byte)value);
    case MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE:
      return CALL(s->on_property_retain_available, (mqtt_byte)value);
    case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE:
      return CALL(s->on_property_maximum_packet_size, value);
    case MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE:
      return CALL(s->on_property_wildcard_subscription_available, (mqtt_byte)value);
    case MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE:
      return CALL(s->on_property_subscription_identifier_available, (mqtt_byte)value);
    case MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE:
      return CALL(s->on_property_shared_subscription_available, (mqtt_byte)value);
    default:
      return MQTT_RESULT_DONE;
  }
}

/* Checks a property identifier against the context, before the decoder reads the value. */
static mqtt_result start_property(mqtt_codec *codec, mqtt_properties_context context) {
  mqtt_intv identifier = D->number;
  uint64_t bit;
  D->current_property = identifier;
  if (mqtt_codec__property_type_of(identifier) == MQTT_PROPERTY_TYPE_UNKNOWN ||
      !(mqtt_codec__properties_allowed(context) & MQTT_PROPERTY(identifier))) {
    return fail_last(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "a property is not allowed in this packet");
  }
  bit = MQTT_PROPERTY(identifier);
  if ((D->seen_properties & bit) && !mqtt_codec__property_repeatable(identifier, context)) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "a property appears more than once");
  }
  D->seen_properties |= bit;
  if ((identifier == MQTT_PROPERTY_IDENTIFIER_REASON_STRING || identifier == MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY) &&
      mqtt_codec__problem_information_forbidden(codec, context, peer(codec))) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "Request Problem Information 0 forbids this property");
  }
  if (identifier == MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER && context == MQTT_PROPERTIES_PUBLISH &&
      peer(codec) == MQTT_SENDER_CLIENT) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "a client PUBLISH has a Subscription Identifier");
  }
  if (identifier == MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION && !codec->session.request_response_information) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the CONNECT did not request Response Information");
  }
  if (identifier == MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD) {
    D->saw_authentication_method = 1;
    if (context != MQTT_PROPERTIES_CONNECT && !codec->session.enhanced_authentication) {
      return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the CONNECT had no Authentication Method");
    }
  }
  if (identifier == MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA) {
    D->saw_authentication_data = 1;
    if (context != MQTT_PROPERTIES_CONNECT && !codec->session.enhanced_authentication) {
      return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the CONNECT had no Authentication Method");
    }
  }
  return MQTT_RESULT_DONE;
}

/* Records what a numeric property announces. */
static void apply_number_property(mqtt_codec *codec, mqtt_properties_context context, mqtt_intv id, uint32_t v) {
  mqtt_codec_limits *peer_limits = &codec->peer_limits;
  if (context == MQTT_PROPERTIES_CONNECT || context == MQTT_PROPERTIES_CONNACK) {
    switch (id) {
      case MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM:
        peer_limits->receive_maximum = (mqtt_int2)v;
        break;
      case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE:
        peer_limits->maximum_packet_size = v;
        break;
      case MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM:
        peer_limits->topic_alias_maximum = (mqtt_int2)v;
        break;
      case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS:
        peer_limits->maximum_qos = (mqtt_byte)v;
        break;
      case MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE:
        peer_limits->retain_available = v & 1u;
        break;
      case MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE:
        peer_limits->wildcard_subscription_available = v & 1u;
        break;
      case MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE:
        peer_limits->subscription_identifiers_available = v & 1u;
        break;
      case MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE:
        peer_limits->shared_subscription_available = v & 1u;
        break;
      case MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL:
        if (context == MQTT_PROPERTIES_CONNECT) {
          codec->session.connect_session_expiry_zero = v == 0;
        }
        break;
      case MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION:
        codec->session.request_problem_information = v & 1u;
        break;
      case MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION:
        codec->session.request_response_information = v & 1u;
        break;
      default:
        break;
    }
  }
  if (id == MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR) {
    D->payload_format_indicator = (mqtt_byte)v;
  }
  if (id == MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS) {
    D->saw_topic_alias = 1;
  }
}

static mqtt_result number_property(mqtt_codec *codec, mqtt_properties_context context) {
  mqtt_intv id = D->current_property;
  uint32_t value = D->number;
  mqtt_reason_code reason_code = mqtt_codec__check_number_property(id, value, codec->local_limits.topic_alias_maximum);
  if (reason_code) {
    return fail_last(codec, reason_code, "a property value is not valid");
  }
  if (id == MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER && context == MQTT_PROPERTIES_SUBSCRIBE &&
      !codec->local_limits.subscription_identifiers_available) {
    return fail_last(
        codec, MQTT_REASON_CODE_SUBSCRIPTION_IDENTIFIERS_NOT_SUPPORTED, "Subscription Identifiers are not supported");
  }
  if (id == MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL && context == MQTT_PROPERTIES_DISCONNECT &&
      (peer(codec) == MQTT_SENDER_SERVER || (codec->session.connect_session_expiry_zero && value != 0))) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the DISCONNECT cannot set a Session Expiry Interval");
  }
  apply_number_property(codec, context, id, value);
  return number_property_callback(codec, id, value);
}

static mqtt_result string_property(mqtt_codec *codec, mqtt_properties_context context) {
  mqtt_intv id = D->current_property;
  if (id == MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD) {
    if (context == MQTT_PROPERTIES_CONNECT) {
      codec->session.enhanced_authentication = 1;
      codec->session.authenticating = 1;
      codec->session.authentication_method_length = D->field_length;
      codec->session.authentication_method_hash = D->hash;
    } else if (D->field_length != codec->session.authentication_method_length ||
               D->hash != codec->session.authentication_method_hash) {
      return fail_last(codec, MQTT_REASON_CODE_BAD_AUTHENTICATION_METHOD, "the Authentication Method changed");
    }
  }
  if (id == MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC && D->field_length == 0) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the Response Topic is empty");
  }
  return field_done(codec, string_property_callback(codec->settings, id));
}

/* Reads a Property Length and the properties after it. */
static mqtt_result read_properties(mqtt_codec *codec, mqtt_properties_context context, mqtt_intv_cb begin) {
  const mqtt_codec_settings *s = codec->settings;
  mqtt_property_type type;
  BEGIN(D->properties_step);
  AWAIT(D->properties_step, read_vbi(codec));
  if (D->number > D->bytes_remaining) {
    return fail_last(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "the Property Length is longer than the packet");
  }
  D->properties_remaining = D->number;
  D->seen_properties = 0;
  D->saw_authentication_method = 0;
  D->saw_authentication_data = 0;
  TRY(CALL(begin, D->properties_remaining));
  D->in_properties = 1;
  while (D->properties_remaining > 0) {
    AWAIT(D->properties_step, read_vbi(codec));
    TRY(start_property(codec, context));
    type = mqtt_codec__property_type_of(D->current_property);
    if (type == MQTT_PROPERTY_TYPE_INTV) {
      AWAIT(D->properties_step, read_vbi(codec));
      TRY(number_property(codec, context));
    } else if (type == MQTT_PROPERTY_TYPE_STRING_PAIR) {
      AWAIT(D->properties_step, read_field(codec, FIELD_UTF8, s->on_property_user_property_name));
      TRY(field_done(codec, s->on_property_user_property_name));
      AWAIT(D->properties_step, read_field(codec, FIELD_UTF8, s->on_property_user_property_value));
      TRY(field_done(codec, s->on_property_user_property_value));
    } else if (type == MQTT_PROPERTY_TYPE_UTF8_STRING || type == MQTT_PROPERTY_TYPE_BINARY) {
      D->topic.kind = MQTT_TOPIC_NAME;
      AWAIT(D->properties_step,
          read_field(
              codec, string_property_flags(D->current_property), string_property_callback(s, D->current_property)));
      TRY(string_property(codec, context));
    } else {
      AWAIT(D->properties_step, read_number(codec, number_size(mqtt_codec__property_type_of(D->current_property))));
      TRY(number_property(codec, context));
    }
  }
  D->in_properties = 0;
  END(D->properties_step);
  if (D->saw_authentication_data && !D->saw_authentication_method) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "Authentication Data without an Authentication Method");
  }
  return MQTT_RESULT_DONE;
}

/**
 * PACKETS
 */

static int is_v5(const mqtt_codec *codec) {
  return codec->protocol_version == MQTT_PROTOCOL_VERSION_5;
}

/* Checks that the packet has no bytes after its last field. */
static mqtt_result check_end(mqtt_codec *codec) {
  if (D->bytes_remaining > 0) {
    return fail_here(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "the packet is longer than its fields");
  }
  return MQTT_RESULT_DONE;
}

/**
 * Checks the end of a packet, then runs the end callback. A packet that changes the codec state makes the change
 * between these two steps, so that the end callback sees the new state and can encode a packet that depends on it.
 */
static mqtt_result finish(mqtt_codec *codec, mqtt_cb end) {
  TRY(check_end(codec));
  return CALL0(end);
}

static mqtt_result read_packet_identifier(mqtt_codec *codec) {
  TRY(read_number(codec, 2));
  if (D->number == 0) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the Packet Identifier is 0");
  }
  return MQTT_RESULT_DONE;
}

static const mqtt_byte PROTOCOL_NAME[] = { 0x00, 0x04, 'M', 'Q', 'T', 'T' };

static mqtt_result connect_flags(mqtt_codec *codec, mqtt_byte flags) {
  mqtt_connect_packet *connect = &D->packet.body.connect;
  unsigned int will = (flags >> 2u) & 1u;
  unsigned int will_qos = (flags >> 3u) & 3u;
  unsigned int will_retain = (flags >> 5u) & 1u;
  unsigned int password = (flags >> 6u) & 1u;
  unsigned int username = (flags >> 7u) & 1u;
  if (flags & 0x01u) {
    return fail_last(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "the reserved CONNECT flag is set");
  }
  if (will_qos == 3 || (!will && (will_qos || will_retain))) {
    return fail_last(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "the Will flags are not valid");
  }
  if (connect->protocol_version == MQTT_PROTOCOL_VERSION_3_1_1 && password && !username) {
    return fail_last(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "the Password Flag is set without the User Name Flag");
  }
  connect->flags.clean_start = (flags >> 1u) & 1u;
  /* The masks let gcc see that each value fits its bit-field. */
  connect->flags.will = will & 1u;
  connect->flags.will_qos = will_qos & 3u;
  connect->flags.will_retain = will_retain & 1u;
  connect->flags.password = password & 1u;
  connect->flags.username = username & 1u;
  return MQTT_RESULT_DONE;
}

static mqtt_result decode_connect(mqtt_codec *codec) {
  const mqtt_codec_settings *s = codec->settings;
  mqtt_connect_packet *connect = &D->packet.body.connect;
  BEGIN(D->step);
  codec->session.clean_start = 0;
  codec->session.enhanced_authentication = 0;
  codec->session.authenticating = 0;
  codec->session.client_auth_turn = 0;
  codec->session.request_problem_information = 1;
  codec->session.request_response_information = 0;
  codec->session.connect_session_expiry_zero = 1;
  codec->session.authentication_method_length = 0;
  codec->session.authentication_method_hash = 0;
  TRY(CALL0(s->on_connect_begin));
  for (D->items = 0; D->items < sizeof(PROTOCOL_NAME); D->items++) {
    AWAIT(D->step, read_number(codec, 1));
    if (D->number != PROTOCOL_NAME[D->items]) {
      return fail_last(codec, MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION, "the Protocol Name is not MQTT");
    }
  }
  AWAIT(D->step, read_number(codec, 1));
  if (D->number != MQTT_PROTOCOL_VERSION_3_1_1 && D->number != MQTT_PROTOCOL_VERSION_5) {
    return fail_last(codec, MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION, "the Protocol Version is not 4 or 5");
  }
  connect->protocol_version = (mqtt_byte)D->number;
  if (D->padded_length && connect->protocol_version == MQTT_PROTOCOL_VERSION_5) {
    return fail_last(codec, MQTT_REASON_CODE_MALFORMED_PACKET, PADDED_VBI);
  }
  AWAIT(D->step, read_number(codec, 1));
  TRY(connect_flags(codec, (mqtt_byte)D->number));
  AWAIT(D->step, read_number(codec, 2));
  connect->keep_alive = (mqtt_int2)D->number;
  if (connect->protocol_version == MQTT_PROTOCOL_VERSION_5) {
    AWAIT(D->step, read_properties(codec, MQTT_PROPERTIES_CONNECT, s->on_connect_properties_begin));
  }
  AWAIT(D->step, read_field(codec, FIELD_UTF8, s->on_connect_client_identifier));
  D->empty_client_identifier = D->field_length == 0;
  TRY(field_done(codec, s->on_connect_client_identifier));
  if (connect->flags.will) {
    if (connect->protocol_version == MQTT_PROTOCOL_VERSION_5) {
      AWAIT(D->step, read_properties(codec, MQTT_PROPERTIES_WILL, s->on_connect_will_properties_begin));
    }
    D->topic.kind = MQTT_TOPIC_NAME;
    AWAIT(D->step, read_field(codec, FIELD_UTF8 | FIELD_TOPIC, s->on_connect_will_topic));
    if (D->field_length == 0) {
      return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the Will Topic is empty");
    }
    TRY(field_done(codec, s->on_connect_will_topic));
    AWAIT(D->step,
        read_field(codec,
            s->validate_utf8_payloads && D->payload_format_indicator == 1 ? FIELD_PAYLOAD_UTF8 : 0u,
            s->on_connect_will_payload));
    TRY(field_done(codec, s->on_connect_will_payload));
  }
  if (connect->flags.username) {
    AWAIT(D->step, read_field(codec, FIELD_UTF8, s->on_connect_username));
    TRY(field_done(codec, s->on_connect_username));
  }
  if (connect->flags.password) {
    AWAIT(D->step, read_field(codec, 0, s->on_connect_password));
    TRY(field_done(codec, s->on_connect_password));
  }
  END(D->step);
  TRY(check_end(codec));
  /* This error gets a CONNACK, so it waits until the rest of the CONNECT is known to be valid [MQTT-3.1.4-1]. */
  if (connect->protocol_version == MQTT_PROTOCOL_VERSION_3_1_1 && D->empty_client_identifier &&
      !connect->flags.clean_start) {
    return fail_last(
        codec, MQTT_REASON_CODE_CLIENT_IDENTIFIER_NOT_VALID, "an empty Client Identifier needs Clean Session 1");
  }
  codec->protocol_version = connect->protocol_version;
  codec->session.clean_start = connect->flags.clean_start;
  codec->session.empty_client_identifier = D->empty_client_identifier;
  codec->session.will_qos = connect->flags.will_qos;
  codec->session.will_retain = connect->flags.will_retain;
  codec->connection_state = MQTT_CODEC_CONNECTION_STATE_CONNECTING;
  mqtt_codec__update_send_quota(codec);
  return CALL0(s->on_connect_end);
}

/**
 * A CONNACK that accepts the connection must fit the CONNECT. It assigns a Client Identifier for an empty one
 * [MQTT-3.2.2-16], and it supports the Will QoS and Will Retain [MQTT-3.2.2-12] [MQTT-3.2.2-13].
 */
static mqtt_result check_accepted_connect(mqtt_codec *codec) {
  if (codec->session.empty_client_identifier &&
      !(D->seen_properties & MQTT_PROPERTY(MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER))) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the CONNACK has no Assigned Client Identifier");
  }
  if (codec->session.will_qos > codec->peer_limits.maximum_qos) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the Maximum QoS is below the Will QoS");
  }
  if (codec->session.will_retain && !codec->peer_limits.retain_available) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "Retain is not available for the Will");
  }
  return MQTT_RESULT_DONE;
}

static mqtt_result decode_connack(mqtt_codec *codec) {
  const mqtt_codec_settings *s = codec->settings;
  mqtt_connack_packet *connack = &D->packet.body.connack;
  BEGIN(D->step);
  TRY(CALL0(s->on_connack_begin));
  AWAIT(D->step, read_number(codec, 1));
  if (D->number & 0xFEu) {
    return fail_last(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "a reserved Connect Acknowledge Flag is set");
  }
  connack->session_present = D->number & 1u;
  AWAIT(D->step, read_number(codec, 1));
  connack->reason_code = (mqtt_byte)D->number;
  if (!mqtt_codec__reason_code_valid(
          MQTT_PACKET_TYPE_CONNACK, connack->reason_code, codec->protocol_version, MQTT_SENDER_SERVER)) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the CONNACK Reason Code is not valid");
  }
  if (connack->session_present && (connack->reason_code != 0 || codec->session.clean_start)) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "Session Present is 1 when it must be 0");
  }
  if (is_v5(codec)) {
    AWAIT(D->step, read_properties(codec, MQTT_PROPERTIES_CONNACK, s->on_connack_properties_begin));
    if (connack->reason_code == 0 && codec->session.enhanced_authentication && !D->saw_authentication_method) {
      return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the CONNACK has no Authentication Method");
    }
    if (connack->reason_code == 0) {
      TRY(check_accepted_connect(codec));
    }
  }
  END(D->step);
  TRY(check_end(codec));
  codec->session.authenticating = 0;
  codec->connection_state =
      connack->reason_code ? MQTT_CODEC_CONNECTION_STATE_CLOSED : MQTT_CODEC_CONNECTION_STATE_CONNECTED;
  mqtt_codec__update_send_quota(codec);
  TRY(CALL0(s->on_connack_end));
  return connack->reason_code ? MQTT_RESULT_CLOSE_CONNECTION : MQTT_RESULT_DONE;
}

static mqtt_result decode_publish(mqtt_codec *codec) {
  const mqtt_codec_settings *s = codec->settings;
  mqtt_publish_packet *publish = &D->packet.body.publish;
  BEGIN(D->step);
  TRY(CALL0(s->on_publish_begin));
  D->topic.kind = MQTT_TOPIC_NAME;
  AWAIT(D->step, read_field(codec, FIELD_UTF8 | FIELD_TOPIC, s->on_publish_topic_name));
  D->topic_name_empty = D->field_length == 0;
  if (D->topic_name_empty && !is_v5(codec)) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the Topic Name is empty");
  }
  TRY(field_done(codec, s->on_publish_topic_name));
  if (publish->flags.qos > 0) {
    AWAIT(D->step, read_packet_identifier(codec));
    publish->packet_identifier = (mqtt_int2)D->number;
  }
  if (is_v5(codec)) {
    AWAIT(D->step, read_properties(codec, MQTT_PROPERTIES_PUBLISH, s->on_publish_properties_begin));
    if (D->topic_name_empty && !D->saw_topic_alias) {
      return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the Topic Name is empty and there is no Topic Alias");
    }
  }
  AWAIT(D->step,
      read_payload(codec,
          s->validate_utf8_payloads && D->payload_format_indicator == 1 ? FIELD_PAYLOAD_UTF8 : 0u,
          s->on_publish_payload));
  END(D->step);
  return finish(codec, s->on_publish_end);
}

static mqtt_cb ack_begin(const mqtt_codec_settings *s, mqtt_packet_type type) {
  return type == MQTT_PACKET_TYPE_PUBACK   ? s->on_puback_begin
         : type == MQTT_PACKET_TYPE_PUBREC ? s->on_pubrec_begin
         : type == MQTT_PACKET_TYPE_PUBREL ? s->on_pubrel_begin
                                           : s->on_pubcomp_begin;
}

static mqtt_intv_cb ack_properties_begin(const mqtt_codec_settings *s, mqtt_packet_type type) {
  return type == MQTT_PACKET_TYPE_PUBACK   ? s->on_puback_properties_begin
         : type == MQTT_PACKET_TYPE_PUBREC ? s->on_pubrec_properties_begin
         : type == MQTT_PACKET_TYPE_PUBREL ? s->on_pubrel_properties_begin
                                           : s->on_pubcomp_properties_begin;
}

static mqtt_cb ack_end(const mqtt_codec_settings *s, mqtt_packet_type type) {
  return type == MQTT_PACKET_TYPE_PUBACK   ? s->on_puback_end
         : type == MQTT_PACKET_TYPE_PUBREC ? s->on_pubrec_end
         : type == MQTT_PACKET_TYPE_PUBREL ? s->on_pubrel_end
                                           : s->on_pubcomp_end;
}

/* PUBACK, PUBREC, PUBREL, and PUBCOMP. */
static mqtt_result decode_ack(mqtt_codec *codec) {
  const mqtt_codec_settings *s = codec->settings;
  mqtt_packet_type type = D->packet.header.type;
  mqtt_ack_packet *ack = &D->packet.body.puback;
  BEGIN(D->step);
  TRY(CALL0(ack_begin(s, type)));
  AWAIT(D->step, read_packet_identifier(codec));
  ack->packet_identifier = (mqtt_int2)D->number;
  if (is_v5(codec) && D->bytes_remaining > 0) {
    AWAIT(D->step, read_number(codec, 1));
    ack->reason_code = (mqtt_byte)D->number;
    if (!mqtt_codec__reason_code_valid(type, ack->reason_code, codec->protocol_version, peer(codec))) {
      return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the Reason Code is not valid for the packet");
    }
    if (D->bytes_remaining > 0) {
      AWAIT(D->step, read_properties(codec, MQTT_PROPERTIES_ACK, ack_properties_begin(s, type)));
    }
  }
  END(D->step);
  TRY(check_end(codec));
  if (is_v5(codec) && codec->encoder.quota_used > 0 &&
      (type == MQTT_PACKET_TYPE_PUBACK || type == MQTT_PACKET_TYPE_PUBCOMP ||
          (type == MQTT_PACKET_TYPE_PUBREC && ack->reason_code >= 0x80u))) {
    codec->encoder.quota_used--;
    mqtt_codec__update_send_quota(codec);
  }
  return CALL0(ack_end(s, type));
}

static mqtt_result subscription_options(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_subscription_options options;
  options.qos = byte & 3u;
  options.no_local = (byte >> 2u) & 1u;
  options.retain_as_published = (byte >> 3u) & 1u;
  options.retain_handling = (byte >> 4u) & 3u;
  if (is_v5(codec)) {
    if (byte & 0xC0u) {
      return fail_last(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "a reserved Subscription Options bit is set");
    }
    if (options.qos == 3 || options.retain_handling == 3) {
      return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "a Subscription Option is not valid");
    }
    if (options.no_local && D->shared_subscription) {
      return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "a Shared Subscription has No Local set");
    }
  } else if ((byte & 0xFCu) || options.qos == 3) {
    return fail_last(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "the Requested QoS byte is not valid");
  }
  return CALL(codec->settings->on_subscribe_subscription_options, options);
}

static mqtt_result decode_subscribe(mqtt_codec *codec) {
  const mqtt_codec_settings *s = codec->settings;
  BEGIN(D->step);
  TRY(CALL0(s->on_subscribe_begin));
  AWAIT(D->step, read_packet_identifier(codec));
  D->packet.body.subscribe.packet_identifier = (mqtt_int2)D->number;
  if (is_v5(codec)) {
    AWAIT(D->step, read_properties(codec, MQTT_PROPERTIES_SUBSCRIBE, s->on_subscribe_properties_begin));
  }
  if (D->bytes_remaining == 0) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the SUBSCRIBE has no Topic Filters");
  }
  while (D->bytes_remaining > 0) {
    D->topic.kind = is_v5(codec) ? MQTT_TOPIC_FILTER_SHARED : MQTT_TOPIC_FILTER;
    AWAIT(D->step, read_field(codec, FIELD_UTF8 | FIELD_TOPIC, s->on_subscribe_topic_filter));
    if (D->topic.shared && !codec->local_limits.shared_subscription_available) {
      return fail_last(
          codec, MQTT_REASON_CODE_SHARED_SUBSCRIPTIONS_NOT_SUPPORTED, "Shared Subscriptions are not supported");
    }
    if (D->topic.wildcard && !codec->local_limits.wildcard_subscription_available) {
      return fail_last(
          codec, MQTT_REASON_CODE_WILDCARD_SUBSCRIPTIONS_NOT_SUPPORTED, "Wildcard Subscriptions are not supported");
    }
    D->shared_subscription = D->topic.shared;
    TRY(field_done(codec, s->on_subscribe_topic_filter));
    AWAIT(D->step, read_number(codec, 1));
    TRY(subscription_options(codec, (mqtt_byte)D->number));
  }
  END(D->step);
  return finish(codec, s->on_subscribe_end);
}

static mqtt_result decode_unsubscribe(mqtt_codec *codec) {
  const mqtt_codec_settings *s = codec->settings;
  BEGIN(D->step);
  TRY(CALL0(s->on_unsubscribe_begin));
  AWAIT(D->step, read_packet_identifier(codec));
  D->packet.body.unsubscribe.packet_identifier = (mqtt_int2)D->number;
  if (is_v5(codec)) {
    AWAIT(D->step, read_properties(codec, MQTT_PROPERTIES_UNSUBSCRIBE, s->on_unsubscribe_properties_begin));
  }
  if (D->bytes_remaining == 0) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the UNSUBSCRIBE has no Topic Filters");
  }
  while (D->bytes_remaining > 0) {
    D->topic.kind = is_v5(codec) ? MQTT_TOPIC_FILTER_SHARED : MQTT_TOPIC_FILTER;
    AWAIT(D->step, read_field(codec, FIELD_UTF8 | FIELD_TOPIC, s->on_unsubscribe_topic_filter));
    TRY(field_done(codec, s->on_unsubscribe_topic_filter));
  }
  END(D->step);
  return finish(codec, s->on_unsubscribe_end);
}

/* SUBACK and UNSUBACK. */
static mqtt_result decode_suback(mqtt_codec *codec) {
  const mqtt_codec_settings *s = codec->settings;
  mqtt_packet_type type = D->packet.header.type;
  int suback = type == MQTT_PACKET_TYPE_SUBACK;
  BEGIN(D->step);
  TRY(CALL0(suback ? s->on_suback_begin : s->on_unsuback_begin));
  AWAIT(D->step, read_packet_identifier(codec));
  D->packet.body.suback.packet_identifier = (mqtt_int2)D->number;
  if (is_v5(codec)) {
    AWAIT(D->step,
        read_properties(codec,
            suback ? MQTT_PROPERTIES_SUBACK : MQTT_PROPERTIES_UNSUBACK,
            suback ? s->on_suback_properties_begin : s->on_unsuback_properties_begin));
  }
  if (suback || is_v5(codec)) {
    if (D->bytes_remaining == 0) {
      return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the packet has no Reason Codes");
    }
    while (D->bytes_remaining > 0) {
      AWAIT(D->step, read_number(codec, 1));
      if (!mqtt_codec__reason_code_valid(type, (mqtt_byte)D->number, codec->protocol_version, MQTT_SENDER_SERVER)) {
        return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the Reason Code is not valid for the packet");
      }
      TRY(CALL(suback ? s->on_suback_reason_code : s->on_unsuback_reason_code, (mqtt_byte)D->number));
    }
  }
  END(D->step);
  return finish(codec, suback ? s->on_suback_end : s->on_unsuback_end);
}

/* DISCONNECT and AUTH. */
static mqtt_result decode_reason_packet(mqtt_codec *codec) {
  const mqtt_codec_settings *s = codec->settings;
  mqtt_packet_type type = D->packet.header.type;
  int auth = type == MQTT_PACKET_TYPE_AUTH;
  BEGIN(D->step);
  TRY(CALL0(auth ? s->on_auth_begin : s->on_disconnect_begin));
  if (is_v5(codec) && D->bytes_remaining > 0) {
    AWAIT(D->step, read_number(codec, 1));
    D->packet.body.disconnect.reason_code = (mqtt_byte)D->number;
    if (!mqtt_codec__reason_code_valid(type, (mqtt_byte)D->number, codec->protocol_version, peer(codec)) ||
        (auth && !mqtt_codec__auth_reason_code_allowed(codec, (mqtt_byte)D->number, peer(codec)))) {
      return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the Reason Code is not valid for the packet");
    }
    if (D->bytes_remaining > 0) {
      AWAIT(D->step,
          read_properties(codec,
              auth ? MQTT_PROPERTIES_AUTH : MQTT_PROPERTIES_DISCONNECT,
              auth ? s->on_auth_properties_begin : s->on_disconnect_properties_begin));
    }
  }
  if (auth && !D->saw_authentication_method) {
    return fail_last(codec, MQTT_REASON_CODE_PROTOCOL_ERROR, "the AUTH packet has no Authentication Method");
  }
  END(D->step);
  TRY(check_end(codec));
  if (auth) {
    mqtt_codec__after_auth(codec, D->packet.body.auth.reason_code);
  } else {
    codec->connection_state = MQTT_CODEC_CONNECTION_STATE_CLOSED;
  }
  TRY(CALL0(auth ? s->on_auth_end : s->on_disconnect_end));
  return auth ? MQTT_RESULT_DONE : MQTT_RESULT_CLOSE_CONNECTION;
}

static mqtt_result decode_body(mqtt_codec *codec) {
  switch (D->packet.header.type) {
    case MQTT_PACKET_TYPE_CONNECT:
      return decode_connect(codec);
    case MQTT_PACKET_TYPE_CONNACK:
      return decode_connack(codec);
    case MQTT_PACKET_TYPE_PUBLISH:
      return decode_publish(codec);
    case MQTT_PACKET_TYPE_PUBACK:
    case MQTT_PACKET_TYPE_PUBREC:
    case MQTT_PACKET_TYPE_PUBREL:
    case MQTT_PACKET_TYPE_PUBCOMP:
      return decode_ack(codec);
    case MQTT_PACKET_TYPE_SUBSCRIBE:
      return decode_subscribe(codec);
    case MQTT_PACKET_TYPE_UNSUBSCRIBE:
      return decode_unsubscribe(codec);
    case MQTT_PACKET_TYPE_SUBACK:
    case MQTT_PACKET_TYPE_UNSUBACK:
      return decode_suback(codec);
    case MQTT_PACKET_TYPE_PINGREQ:
      return finish(codec, codec->settings->on_pingreq);
    case MQTT_PACKET_TYPE_PINGRESP:
      return finish(codec, codec->settings->on_pingresp);
    case MQTT_PACKET_TYPE_DISCONNECT:
    case MQTT_PACKET_TYPE_AUTH:
      return decode_reason_packet(codec);
  }
  return fail_here(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "the packet type is reserved");
}

/**
 * FIXED HEADER
 */

static mqtt_result check_first_byte(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_packet_type type = (mqtt_packet_type)(byte >> 4u);
  mqtt_byte flags = byte & 0x0Fu;
  unsigned int qos = (flags >> 1u) & 3u;
  mqtt_reason_code reason_code;
  if (type == 0) {
    return fail_last(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "the packet type is reserved");
  }
  if (type == MQTT_PACKET_TYPE_PUBLISH) {
    if (qos == 3 || ((flags & 0x08u) && qos == 0)) {
      return fail_last(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "the PUBLISH flags are not valid");
    }
  } else if (flags != ((type == MQTT_PACKET_TYPE_PUBREL || type == MQTT_PACKET_TYPE_SUBSCRIBE ||
                           type == MQTT_PACKET_TYPE_UNSUBSCRIBE)
                              ? 0x02u
                              : 0x00u)) {
    return fail_last(codec, MQTT_REASON_CODE_MALFORMED_PACKET, "the fixed header flags are not valid");
  }
  reason_code = mqtt_codec__check_flow(codec, type, peer(codec));
  if (reason_code) {
    return fail_last(codec, reason_code, "the packet is not allowed in this direction or connection state");
  }
  if (type == MQTT_PACKET_TYPE_PUBLISH) {
    if (qos > codec->local_limits.maximum_qos) {
      return fail_last(codec, MQTT_REASON_CODE_QOS_NOT_SUPPORTED, "the QoS is above the Maximum QoS");
    }
    if ((flags & 0x01u) && !codec->local_limits.retain_available) {
      return fail_last(codec, MQTT_REASON_CODE_RETAIN_NOT_SUPPORTED, "Retain is not available");
    }
    if (qos > 0 && is_v5(codec)) {
      if (D->inbound_quota_used >= codec->local_limits.receive_maximum) {
        return fail_last(codec, MQTT_REASON_CODE_RECEIVE_MAXIMUM_EXCEEDED, "the Receive Maximum is exceeded");
      }
      D->inbound_quota_used++;
    }
  }
  memset(&D->packet, 0, sizeof(D->packet));
  D->packet.header.type = type;
  D->packet.header.flags = flags;
  if (type == MQTT_PACKET_TYPE_PUBLISH) {
    D->packet.body.publish.flags.dup = (flags >> 3u) & 1u;
    D->packet.body.publish.flags.qos = qos & 3u;
    D->packet.body.publish.flags.retain = flags & 1u;
  }
  return MQTT_RESULT_DONE;
}

static mqtt_result decode_header(mqtt_codec *codec) {
  mqtt_result result;
  unsigned int length_bytes = 0;
  uint64_t size;
  uint64_t limit;
  if (!D->header_started) {
    if (D->data_parsed == D->data_length) {
      return MQTT_RESULT_CONTINUE;
    }
    D->data_parsed++;
    TRY(check_first_byte(codec, D->data[D->data_parsed - 1]));
    D->header_started = 1;
    D->number_bytes = 0;
    D->padded_length = 0;
  }
  do {
    if (D->data_parsed == D->data_length) {
      return MQTT_RESULT_CONTINUE;
    }
    D->data_parsed++;
    length_bytes = D->number_bytes + 1u;
    result = vbi_byte(codec, D->data[D->data_parsed - 1]);
    if (result == MQTT_RESULT_ERROR) {
      return result;
    }
  } while (result == MQTT_RESULT_CONTINUE);
  D->header_started = 0;
  D->packet.remaining_length = D->number;
  /* An MQTT 3.1.1 Remaining Length can use more bytes than it needs, and the packet size counts them all. */
  size = 1u + length_bytes + (uint64_t)D->number;
  limit = codec->settings->maximum_packet_size ? codec->settings->maximum_packet_size : MQTT_MAX_PACKET_SIZE;
  if (limit > codec->local_limits.maximum_packet_size) {
    limit = codec->local_limits.maximum_packet_size;
  }
  if (size > limit) {
    return fail_last(codec, MQTT_REASON_CODE_PACKET_TOO_LARGE, "the packet is larger than the Maximum Packet Size");
  }
  D->bytes_remaining = D->number;
  D->in_body = 1;
  D->in_properties = 0;
  D->step = 0;
  D->properties_step = 0;
  D->field_started = 0;
  D->payload_started = 0;
  D->saw_authentication_method = 0;
  D->saw_authentication_data = 0;
  D->saw_topic_alias = 0;
  D->shared_subscription = 0;
  D->payload_format_indicator = 0;
  return MQTT_RESULT_DONE;
}

/**
 * MQTT 3.1.1 has a CONNACK return code for only some errors. For the others, the server closes the connection
 * without a CONNACK [MQTT-3.1.4-1] [MQTT-3.2.2-6].
 */
static int v311_connack_allowed(const mqtt_codec *codec) {
  return mqtt_codec__connect_return_code(D->reason_code) > 0;
}

/**
 * After an error, the side that found it can tell the peer why before it closes the connection. A server that has
 * not sent its CONNACK can send one that refuses the connection. Otherwise, on an MQTT 5.0 connection, either side
 * can send a DISCONNECT with a Reason Code of 0x80 or more. There is no reply when a callback already closed the
 * connection with a packet of its own.
 */
static void prepare_error_reply(mqtt_codec *codec) {
  mqtt_codec_connection_state state = codec->connection_state;
  if (state == MQTT_CODEC_CONNECTION_STATE_CLOSED) {
    return;
  }
  if (codec->mode == MQTT_CODEC_MODE_SERVER &&
      (state == MQTT_CODEC_CONNECTION_STATE_NEW || state == MQTT_CODEC_CONNECTION_STATE_CONNECTING)) {
    if (codec->protocol_version == 0) {
      mqtt_byte version =
          D->packet.header.type == MQTT_PACKET_TYPE_CONNECT ? D->packet.body.connect.protocol_version : 0;
      codec->protocol_version = version == MQTT_PROTOCOL_VERSION_5 ? version : MQTT_PROTOCOL_VERSION_3_1_1;
    }
    if (is_v5(codec) || v311_connack_allowed(codec)) {
      codec->session.error_reply = MQTT_ERROR_REPLY_CONNACK;
    }
  } else if (is_v5(codec) && state != MQTT_CODEC_CONNECTION_STATE_NEW) {
    codec->session.error_reply = MQTT_ERROR_REPLY_DISCONNECT;
  }
}

static mqtt_result decode_input(mqtt_codec *codec) {
  mqtt_result result;
  for (;;) {
    if (!D->in_body) {
      result = decode_header(codec);
      if (result == MQTT_RESULT_CONTINUE) {
        return MQTT_RESULT_DONE;
      }
      if (result != MQTT_RESULT_DONE) {
        break;
      }
    }
    result = decode_body(codec);
    if (result == MQTT_RESULT_CONTINUE) {
      return MQTT_RESULT_DONE;
    }
    D->in_body = 0;
    if (result != MQTT_RESULT_DONE) {
      break;
    }
  }
  if (result == MQTT_RESULT_ERROR) {
    prepare_error_reply(codec);
  }
  codec->connection_state = MQTT_CODEC_CONNECTION_STATE_CLOSED;
  D->stop_result = result;
  return result;
}

mqtt_result mqtt_codec_decode(mqtt_codec *codec, const mqtt_byte *data, size_t data_length) {
  mqtt_result result;
  D->data_parsed = 0;
  if (D->stop_result != MQTT_RESULT_DONE) {
    return D->stop_result;
  }
  if (codec->connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED) {
    D->stop_result = MQTT_RESULT_CLOSE_CONNECTION;
    return D->stop_result;
  }
  D->data = data;
  D->data_length = data ? data_length : 0;
  result = decode_input(codec);
  /* The caller can free the input after this call, so the codec keeps no pointer to it. */
  D->data = NULL;
  D->data_length = 0;
  return result;
}
