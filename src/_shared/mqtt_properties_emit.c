#include "mqtt_properties_emit.h"

#include "../types/binary/mqtt_binary_decode.h"
#include "../types/int2/mqtt_int2_decode.h"
#include "../types/int4/mqtt_int4_decode.h"
#include "../types/intv/mqtt_intv_decode.h"
#include "../types/utf8_string/mqtt_utf8_string_decode.h"
#include "../types/utf8_string_pair/mqtt_utf8_string_pair_decode.h"
#include "mqtt_callbacks.h"

static const uint64_t FLAG = 1u;

static inline mqtt_result mqtt_byte_emit(mqtt_codec *codec, const mqtt_byte byte, const mqtt_byte_cb cb) {
  return mqtt_byte_callback(cb, codec, byte);
}
static inline mqtt_result mqtt_byte_boolean_emit(mqtt_codec *codec, const mqtt_byte byte, const mqtt_byte_cb cb) {
  if (byte != 0 && byte != 1) {
    codec->decoder.reason_code = MQTT_REASON_CODE_PROTOCOL_ERROR;
    return MQTT_RESULT_ERROR;
  }
  return mqtt_byte_callback(cb, codec, byte);
}

static inline int packet_is(mqtt_codec *codec, mqtt_packet_type packet) {
  return codec->decoder.packet.header.type == packet;
}

static inline int seen_property(mqtt_codec *codec, mqtt_property_identifier property) {
  return ((codec->decoder.seen_properties >> (uint64_t)property) & FLAG) == 1;
}

static inline int allowed_property(mqtt_codec *codec, mqtt_property_identifier property) {
  return ((codec->decoder.allowed_properties >> (uint64_t)property) & FLAG) == 1;
}

static inline int repeatable_property(mqtt_codec *codec, mqtt_property_identifier property) {
  return property == MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY ||
         (packet_is(codec, MQTT_PACKET_TYPE_PUBLISH) && property == MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER);
}

mqtt_result int2_non_zero(mqtt_codec *codec, mqtt_int2 value) {
  if (value == 0) {
    codec->decoder.reason_code = MQTT_REASON_CODE_PROTOCOL_ERROR;
    return MQTT_RESULT_ERROR;
  }
  return MQTT_RESULT_DONE;
}

mqtt_result int4_non_zero(mqtt_codec *codec, mqtt_int4 value) {
  if (value == 0) {
    codec->decoder.reason_code = MQTT_REASON_CODE_PROTOCOL_ERROR;
    return MQTT_RESULT_ERROR;
  }
  return MQTT_RESULT_DONE;
}

mqtt_result intv_non_zero(mqtt_codec *codec, mqtt_intv value) {
  if (value == 0) {
    codec->decoder.reason_code = MQTT_REASON_CODE_PROTOCOL_ERROR;
    return MQTT_RESULT_ERROR;
  }
  return MQTT_RESULT_DONE;
}

mqtt_result mqtt_properties_emit(mqtt_codec *codec, mqtt_byte byte) {
  if (codec->decoder.properties_length == 0) {
    codec->decoder.reason_code = MQTT_REASON_CODE_UNSPECIFIED_ERROR;
    return MQTT_RESULT_ERROR;
  }
  mqtt_result result = MQTT_RESULT_IGNORE;
  size_t parsed = 0;
  size_t starting_index = codec->decoder.data_parsed;
  switch (codec->decoder.current_property) {
    case 0:
      if (mqtt_intv_decode(byte, &codec->decoder.intv_value, &codec->decoder.intv_length) == MQTT_RESULT_DONE) {
        codec->decoder.current_property = codec->decoder.intv_value;
        if (!allowed_property(codec, codec->decoder.current_property)) {
          codec->decoder.reason_code = MQTT_REASON_CODE_MALFORMED_PACKET;
          return MQTT_RESULT_ERROR;
        }
        if (seen_property(codec, codec->decoder.current_property) &&
            !repeatable_property(codec, codec->decoder.current_property)) {
          codec->decoder.reason_code = MQTT_REASON_CODE_PROTOCOL_ERROR;
          return MQTT_RESULT_ERROR;
        }
        codec->decoder.seen_properties |= (FLAG << (uint64_t)codec->decoder.current_property);
      }
      parsed = (codec->decoder.data_parsed - starting_index) + 1;
      if (parsed > codec->decoder.properties_length) {
        codec->decoder.reason_code = MQTT_REASON_CODE_MALFORMED_PACKET;
        return MQTT_RESULT_ERROR;
      }
      codec->decoder.properties_length -= parsed;
      if (!codec->decoder.properties_length) {
        codec->decoder.reason_code = MQTT_REASON_CODE_MALFORMED_PACKET;
        return MQTT_RESULT_ERROR;
      }
      return MQTT_RESULT_CONTINUE;
    case MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR:
      result = mqtt_byte_emit(codec, byte, codec->settings->on_property_payload_format_indicator);
      if (result == MQTT_RESULT_DONE && byte != 0 && byte != 1) {
        codec->decoder.reason_code = MQTT_REASON_CODE_PROTOCOL_ERROR;
        return MQTT_RESULT_ERROR;
      }
      break;
    case MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL:
      result = mqtt_int4_emit(codec, byte, codec->settings->on_property_message_expiry_interval);
      break;
    case MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE:
      result =
          mqtt_utf8_string_emit(codec, byte, codec->settings->on_property_content_type, MQTT_UTF8_STRING_TYPE_NONE);
      break;
    case MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC:
      result = mqtt_utf8_string_emit(
          codec, byte, codec->settings->on_property_response_topic, MQTT_UTF8_STRING_TYPE_TOPIC_NAME);
      break;
    case MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA:
      result = mqtt_binary_emit(codec, byte, codec->settings->on_property_correlation_data);
      break;
    case MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER:
      result = mqtt_intv_emit_valid(codec, byte, codec->settings->on_property_subscription_identifier, intv_non_zero);
      break;
    case MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL:
      result = mqtt_int4_emit(codec, byte, codec->settings->on_property_session_expiry_interval);
      break;
    case MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER:
      result = mqtt_utf8_string_emit(
          codec, byte, codec->settings->on_property_assigned_client_identifier, MQTT_UTF8_STRING_TYPE_NONE);
      break;
    case MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE:
      result = mqtt_int2_emit(codec, byte, codec->settings->on_property_server_keep_alive);
      break;
    case MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD:
      result = mqtt_utf8_string_emit(
          codec, byte, codec->settings->on_property_authentication_method, MQTT_UTF8_STRING_TYPE_NONE);
      break;
    case MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA:
      result = mqtt_binary_emit(codec, byte, codec->settings->on_property_authentication_data);
      break;
    case MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION:
      result = mqtt_byte_boolean_emit(codec, byte, codec->settings->on_property_request_problem_information);
      break;
    case MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL:
      result = mqtt_int4_emit(codec, byte, codec->settings->on_property_will_delay_interval);
      break;
    case MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION:
      result = mqtt_byte_boolean_emit(codec, byte, codec->settings->on_property_request_response_information);
      break;
    case MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION:
      result = mqtt_utf8_string_emit(
          codec, byte, codec->settings->on_property_response_information, MQTT_UTF8_STRING_TYPE_NONE);
      break;
    case MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE:
      result =
          mqtt_utf8_string_emit(codec, byte, codec->settings->on_property_server_reference, MQTT_UTF8_STRING_TYPE_NONE);
      break;
    case MQTT_PROPERTY_IDENTIFIER_REASON_STRING:
      result =
          mqtt_utf8_string_emit(codec, byte, codec->settings->on_property_reason_string, MQTT_UTF8_STRING_TYPE_NONE);
      break;
    case MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM:
      result = mqtt_int2_emit_valid(codec, byte, codec->settings->on_property_receive_maximum, int2_non_zero);
      if (result == MQTT_RESULT_DONE) {
        codec->encoder.send_quota = codec->decoder.int2_value;
        codec->encoder.receive_maximum = codec->decoder.int2_value;
      }
      break;
    case MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM:
      result = mqtt_int2_emit(codec, byte, codec->settings->on_property_topic_alias_maximum);
      if (result == MQTT_RESULT_DONE) {
        codec->encoder.topic_alias_maximum = codec->decoder.int2_value;
      }
      break;
    case MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS:
      result = mqtt_int2_emit_valid(codec, byte, codec->settings->on_property_topic_alias, int2_non_zero);
      break;
    case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS:
      result = mqtt_byte_boolean_emit(codec, byte, codec->settings->on_property_maximum_qos);
      if (result == MQTT_RESULT_DONE) {
        codec->encoder.maximum_qos = byte;
      }
      break;
    case MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE:
      result = mqtt_byte_boolean_emit(codec, byte, codec->settings->on_property_retain_available);
      if (result == MQTT_RESULT_DONE) {
        codec->encoder.retain_available = byte;
      }
      break;
    case MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY:
      result = mqtt_utf8_string_pair_emit(codec,
          byte,
          codec->settings->on_property_user_property_name,
          codec->settings->on_property_user_property_value);
      break;
    case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE:
      result = mqtt_int4_emit_valid(codec, byte, codec->settings->on_property_maximum_packet_size, int4_non_zero);
      if (result == MQTT_RESULT_DONE) {
        codec->encoder.maximum_packet_size = codec->decoder.int4_value;
      }
      break;
    case MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE:
      result = mqtt_byte_boolean_emit(codec, byte, codec->settings->on_property_wildcard_subscription_available);
      if (result == MQTT_RESULT_DONE) {
        codec->encoder.wildcard_subscription_available = byte;
      }
      break;
    case MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE:
      result = mqtt_byte_boolean_emit(codec, byte, codec->settings->on_property_subscription_identifier_available);
      if (result == MQTT_RESULT_DONE) {
        codec->encoder.subscription_identifiers_available = byte;
      }
      break;
    case MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE:
      result = mqtt_byte_boolean_emit(codec, byte, codec->settings->on_property_shared_subscription_available);
      if (result == MQTT_RESULT_DONE) {
        codec->encoder.shared_subscription_available = byte;
      }
      break;
    default:
      codec->decoder.reason_code = MQTT_REASON_CODE_MALFORMED_PACKET;
      result = MQTT_RESULT_ERROR;
      break;
  }
  switch (result) {
    case MQTT_RESULT_ERROR:
      return MQTT_RESULT_ERROR;
    case MQTT_RESULT_DONE:
      codec->decoder.current_property = 0;
      // intentional fallthrough
    default:
      parsed = (codec->decoder.data_parsed - starting_index) + 1;
      if (parsed > codec->decoder.properties_length) {
        codec->decoder.reason_code = MQTT_REASON_CODE_MALFORMED_PACKET;
        return MQTT_RESULT_ERROR;
      }
      codec->decoder.properties_length -= parsed;
      break;
  }
  if (!codec->decoder.properties_length) {
    if (result != MQTT_RESULT_DONE) {
      codec->decoder.reason_code = MQTT_REASON_CODE_MALFORMED_PACKET;
      return MQTT_RESULT_ERROR;
    }
    if (packet_is(codec, MQTT_PACKET_TYPE_AUTH) &&
        !seen_property(codec, MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD)) {
      codec->decoder.reason_code = MQTT_REASON_CODE_PROTOCOL_ERROR;
      return MQTT_RESULT_ERROR;
    }
    if (seen_property(codec, MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA) &&
        !seen_property(codec, MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD)) {
      codec->decoder.reason_code = MQTT_REASON_CODE_PROTOCOL_ERROR;
      return MQTT_RESULT_ERROR;
    }
    codec->decoder.seen_properties = 0;
    return MQTT_RESULT_DONE;
  }
  return MQTT_RESULT_IGNORE;
}