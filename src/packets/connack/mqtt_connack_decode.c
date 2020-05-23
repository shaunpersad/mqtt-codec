#include "mqtt_connack_decode.h"

#include "../../_shared/mqtt_callbacks.h"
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

mqtt_result mqtt_connack_decode_acknowledge_flags(mqtt_codec *codec, mqtt_byte byte) {
  if (byte != 0 && byte != 1) {
    codec->decoder.reason_code = MQTT_REASON_CODE_MALFORMED_PACKET;
    return MQTT_RESULT_ERROR;
  }
  codec->decoder.packet.body.connack.flags.session_present = byte;
  codec->decoder.state = mqtt_connack_decode_reason_code;
  return MQTT_RESULT_DONE;
}

mqtt_result mqtt_connack_decode_reason_code(mqtt_codec *codec, mqtt_byte byte) {
  codec->decoder.reason_code = byte;
  switch (codec->protocol_version) {
    case 5:
      if (byte >= 128) {
        return MQTT_RESULT_ERROR;
      }
      codec->decoder.state = mqtt_connack_decode_properties_length;
      break;
    case 4:
      if (byte != 0) {
        return MQTT_RESULT_ERROR;
      }
      codec->decoder.state = mqtt_header_decode_first_byte;
      break;
    default:
      return MQTT_RESULT_ERROR;
  }
  return mqtt_callback(codec->settings->on_connack_begin, codec);
}

mqtt_result mqtt_connack_decode_properties_length(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_intv_decode(byte, &codec->decoder.intv_value, &codec->decoder.intv_length);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.properties_length = codec->decoder.intv_value;
    if (codec->decoder.properties_length > 0) {
      result = mqtt_intv_callback(codec->settings->on_connack_properties_begin, codec, codec->decoder.intv_value);
      if (result == MQTT_RESULT_DONE) {
        codec->decoder.allowed_properties = connack_allowed_properties;
        codec->decoder.state = mqtt_connack_decode_properties;
      }
    } else {
      codec->decoder.state = mqtt_header_decode_first_byte;
    }
  }
  return result;
}

mqtt_result mqtt_connack_decode_properties(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_properties_emit(codec, byte);
  if (result == MQTT_RESULT_DONE) {
    result = mqtt_callback(codec->settings->on_connack_end, codec);
    if (result == MQTT_RESULT_DONE) {
      codec->decoder.state = mqtt_header_decode_first_byte;
    }
  }
  return result;
}