#include "mqtt_suback_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_decode_error.h"
#include "../../_shared/mqtt_header_decode.h"
#include "../../_shared/mqtt_properties_emit.h"
#include "../../types/int2/mqtt_int2_decode.h"
#include "../../types/intv/mqtt_intv_decode.h"

static const uint64_t FLAG = 1u;
static const uint64_t suback_allowed_properties = (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
                                                  (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);

static const char *reason_invalid_reason_code = "Invalid reason code found.";
static const char *reason_invalid_packet_identifier = "Could not decode packet identifier value.";

mqtt_result mqtt_suback_decode_packet_identifier(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_int2_decode(byte, &codec->decoder.int2_value, &codec->decoder.int2_length);
  switch (result) {
    case MQTT_RESULT_DONE:
      codec->decoder.packet.body.suback.packet_identifier = codec->decoder.int2_value;
      result = mqtt_callback(codec->settings->on_suback_begin, codec);
      if (result == MQTT_RESULT_DONE) {
        if (codec->protocol_version == 5) {
          codec->decoder.state = mqtt_suback_decode_properties_length;
        } else {
          codec->decoder.state = mqtt_suback_decode_reason_code;
        }
      }
      break;
    case MQTT_RESULT_ERROR:
      return mqtt_decode_error(codec, reason_invalid_packet_identifier, MQTT_REASON_CODE_MALFORMED_PACKET);
    default:
      break;
  }
  return result;
}

mqtt_result mqtt_suback_decode_properties_length(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result =
      mqtt_intv_emit(codec, byte, codec->settings->on_suback_properties_begin, MQTT_INTV_TYPE_PROPERTIES_LENGTH);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.properties_length = codec->decoder.intv_value;
    if (codec->decoder.properties_length > 0) {
      codec->decoder.allowed_properties = suback_allowed_properties;
      codec->decoder.state = mqtt_suback_decode_properties;
    } else {
      codec->decoder.state = mqtt_header_decode_first_byte;
      result = mqtt_callback(codec->settings->on_suback_end, codec);
    }
  }
  return result;
}

mqtt_result mqtt_suback_decode_properties(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_properties_emit(codec, byte);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.state = mqtt_suback_decode_reason_code;
  }
  return result;
}

mqtt_result mqtt_suback_decode_reason_code(mqtt_codec *codec, mqtt_byte byte) {
  if (codec->protocol_version == 5) {
    switch (byte) {
      case MQTT_REASON_CODE_GRANTED_QOS_0:
      case MQTT_REASON_CODE_GRANTED_QOS_1:
      case MQTT_REASON_CODE_GRANTED_QOS_2:
      case MQTT_REASON_CODE_UNSPECIFIED_ERROR:
      case MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR:
      case MQTT_REASON_CODE_NOT_AUTHORIZED:
      case MQTT_REASON_CODE_TOPIC_FILTER_INVALID:
      case MQTT_REASON_CODE_PACKET_IDENTIFIER_IN_USE:
      case MQTT_REASON_CODE_QUOTA_EXCEEDED:
      case MQTT_REASON_CODE_SHARED_SUBSCRIPTIONS_NOT_SUPPORTED:
      case MQTT_REASON_CODE_SUBSCRIPTION_IDENTIFIERS_NOT_SUPPORTED:
      case MQTT_REASON_CODE_WILDCARD_SUBSCRIPTIONS_NOT_SUPPORTED:
        break;
      default:
        return mqtt_decode_error(codec, reason_invalid_reason_code, MQTT_REASON_CODE_PROTOCOL_ERROR);
    }
  } else {
    switch (byte) {
      case MQTT_REASON_CODE_GRANTED_QOS_0:
      case MQTT_REASON_CODE_GRANTED_QOS_1:
      case MQTT_REASON_CODE_GRANTED_QOS_2:
      case MQTT_REASON_CODE_UNSPECIFIED_ERROR:
        break;
      default:
        return mqtt_decode_error(codec, reason_invalid_reason_code, MQTT_REASON_CODE_PROTOCOL_ERROR);
    }
  }
  mqtt_result result = mqtt_byte_callback(codec->settings->on_suback_reason_code, codec, byte);
  if (result == MQTT_RESULT_DONE && codec->decoder.packet.remaining_length == 1) {
    codec->decoder.state = mqtt_header_decode_first_byte;
    result = mqtt_callback(codec->settings->on_suback_end, codec);
  }
  return result;
}
