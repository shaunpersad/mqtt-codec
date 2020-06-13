#include "mqtt_connack_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_decode_error.h"
#include "../../_shared/mqtt_header_decode.h"
#include "../../_shared/mqtt_properties_emit.h"
#include "../../types/intv/mqtt_intv_decode.h"

static const uint64_t FLAG = 1u;
static const uint64_t connack_allowed_properties =
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA);

static const char *reason_invalid_acknowledge_flags = "Reserved flags found.";
static const char *reason_invalid_reason_code = "Invalid reason code found.";

mqtt_result mqtt_connack_decode_acknowledge_flags(mqtt_codec *codec, mqtt_byte byte) {
  if (byte != 0 && byte != 1) {
    return mqtt_decode_error(codec, reason_invalid_acknowledge_flags, MQTT_REASON_CODE_MALFORMED_PACKET);
  }
  codec->decoder.packet.body.connack.flags.session_present = byte;
  codec->decoder.state = mqtt_connack_decode_reason_code;
  return MQTT_RESULT_DONE;
}

mqtt_result mqtt_connack_decode_reason_code(mqtt_codec *codec, mqtt_byte byte) {
  codec->decoder.packet.body.connack.connect_reason_code = byte;
  if (codec->protocol_version == 5) {
    switch (byte) {
      case MQTT_REASON_CODE_SUCCESS:
      case MQTT_REASON_CODE_UNSPECIFIED_ERROR:
      case MQTT_REASON_CODE_MALFORMED_PACKET:
      case MQTT_REASON_CODE_PROTOCOL_ERROR:
      case MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR:
      case MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION:
      case MQTT_REASON_CODE_CLIENT_IDENTIFIER_NOT_VALID:
      case MQTT_REASON_CODE_BAD_USERNAME_OR_PASSWORD:
      case MQTT_REASON_CODE_NOT_AUTHORIZED:
      case MQTT_REASON_CODE_SERVER_UNAVAILABLE:
      case MQTT_REASON_CODE_SERVER_BUSY:
      case MQTT_REASON_CODE_BANNED:
      case MQTT_REASON_CODE_BAD_AUTHENTICATION_METHOD:
      case MQTT_REASON_CODE_TOPIC_NAME_INVALID:
      case MQTT_REASON_CODE_PACKET_TOO_LARGE:
      case MQTT_REASON_CODE_QUOTA_EXCEEDED:
      case MQTT_REASON_CODE_PAYLOAD_FORMAT_INVALID:
      case MQTT_REASON_CODE_RETAIN_NOT_SUPPORTED:
      case MQTT_REASON_CODE_QOS_NOT_SUPPORTED:
      case MQTT_REASON_CODE_USE_ANOTHER_SERVER:
      case MQTT_REASON_CODE_SERVER_MOVED:
      case MQTT_REASON_CODE_CONNECTION_RATE_EXCEEDED:
        codec->decoder.state = mqtt_connack_decode_properties_length;
        break;
      default:
        return mqtt_decode_error(codec, reason_invalid_reason_code, MQTT_REASON_CODE_PROTOCOL_ERROR);
    }
  } else {
    if (byte > 5) {
      return mqtt_decode_error(codec, reason_invalid_reason_code, MQTT_REASON_CODE_PROTOCOL_ERROR);
    }
    codec->decoder.state = mqtt_header_decode_first_byte;
  }
  return mqtt_callback(codec->settings->on_connack_begin, codec);
}

mqtt_result mqtt_connack_decode_properties_length(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result =
      mqtt_intv_emit(codec, byte, codec->settings->on_connack_properties_begin, MQTT_INTV_TYPE_PROPERTIES_LENGTH);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.properties_length = codec->decoder.intv_value;
    if (codec->decoder.properties_length > 0) {
      codec->decoder.allowed_properties = connack_allowed_properties;
      codec->decoder.state = mqtt_connack_decode_properties;
    } else {
      codec->decoder.state = mqtt_header_decode_first_byte;
    }
  }
  return result;
}

mqtt_result mqtt_connack_decode_properties(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_properties_emit(codec, byte);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.state = mqtt_header_decode_first_byte;
    result = mqtt_callback(codec->settings->on_connack_end, codec);
  }
  return result;
}