#include "mqtt_disconnect_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_decode_error.h"
#include "../../_shared/mqtt_header_decode.h"
#include "../../_shared/mqtt_properties_emit.h"
#include "../../types/intv/mqtt_intv_decode.h"

static const uint64_t FLAG = 1u;
static const uint64_t disconnect_allowed_properties =
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE);

static const char *reason_invalid_reason_code = "Invalid reason code found.";

mqtt_result mqtt_disconnect_decode_reason_code(mqtt_codec *codec, mqtt_byte byte) {
  switch (byte) {
    case MQTT_REASON_CODE_NORMAL_DISCONNECTION:
    case MQTT_REASON_CODE_DISCONNECT_WITH_WILL_MESSAGE:
    case MQTT_REASON_CODE_UNSPECIFIED_ERROR:
    case MQTT_REASON_CODE_MALFORMED_PACKET:
    case MQTT_REASON_CODE_PROTOCOL_ERROR:
    case MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR:
    case MQTT_REASON_CODE_NOT_AUTHORIZED:
    case MQTT_REASON_CODE_SERVER_BUSY:
    case MQTT_REASON_CODE_SERVER_SHUTTING_DOWN:
    case MQTT_REASON_CODE_KEEP_ALIVE_TIMEOUT:
    case MQTT_REASON_CODE_SESSION_TAKEN_OVER:
    case MQTT_REASON_CODE_TOPIC_FILTER_INVALID:
    case MQTT_REASON_CODE_TOPIC_NAME_INVALID:
    case MQTT_REASON_CODE_RECEIVE_MAXIMUM_EXCEEDED:
    case MQTT_REASON_CODE_TOPIC_ALIAS_INVALID:
    case MQTT_REASON_CODE_PACKET_TOO_LARGE:
    case MQTT_REASON_CODE_MESSAGE_RATE_TOO_HIGH:
    case MQTT_REASON_CODE_QUOTA_EXCEEDED:
    case MQTT_REASON_CODE_ADMINISTRATIVE_ACTION:
    case MQTT_REASON_CODE_PAYLOAD_FORMAT_INVALID:
    case MQTT_REASON_CODE_RETAIN_NOT_SUPPORTED:
    case MQTT_REASON_CODE_QOS_NOT_SUPPORTED:
    case MQTT_REASON_CODE_USE_ANOTHER_SERVER:
    case MQTT_REASON_CODE_SERVER_MOVED:
    case MQTT_REASON_CODE_SHARED_SUBSCRIPTIONS_NOT_SUPPORTED:
    case MQTT_REASON_CODE_CONNECTION_RATE_EXCEEDED:
    case MQTT_REASON_CODE_MAXIMUM_CONNECT_TIME:
    case MQTT_REASON_CODE_SUBSCRIPTION_IDENTIFIERS_NOT_SUPPORTED:
    case MQTT_REASON_CODE_WILDCARD_SUBSCRIPTIONS_NOT_SUPPORTED:
      codec->decoder.packet.body.disconnect.reason_code = byte;
      if (mqtt_callback(codec->settings->on_disconnect_begin, codec) == MQTT_RESULT_DONE) {
        if (codec->decoder.packet.declared_remaining_length < 2) {
          mqtt_callback(codec->settings->on_disconnect_end, codec);
          return MQTT_RESULT_CLOSE_CONNECTION;
        } else {
          codec->decoder.state = mqtt_disconnect_decode_properties_length;
          return MQTT_RESULT_DONE;
        }
      } else {
        return MQTT_RESULT_CLOSE_CONNECTION;
      }
    default:
      break;
  }
  return mqtt_decode_error(codec, reason_invalid_reason_code, MQTT_REASON_CODE_PROTOCOL_ERROR);
}

mqtt_result mqtt_disconnect_decode_properties_length(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result =
      mqtt_intv_emit(codec, byte, codec->settings->on_disconnect_properties_begin, MQTT_INTV_TYPE_PROPERTIES_LENGTH);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.properties_length = codec->decoder.intv_value;
    if (codec->decoder.properties_length > 0) {
      codec->decoder.allowed_properties = disconnect_allowed_properties;
      codec->decoder.state = mqtt_disconnect_decode_properties;
    } else {
      mqtt_callback(codec->settings->on_disconnect_end, codec);
      return MQTT_RESULT_CLOSE_CONNECTION;
    }
  } else if (result == MQTT_RESULT_ERROR) {
    return MQTT_RESULT_CLOSE_CONNECTION;
  }
  return result;
}

mqtt_result mqtt_disconnect_decode_properties(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_properties_emit(codec, byte);
  if (result == MQTT_RESULT_DONE) {
    mqtt_callback(codec->settings->on_disconnect_end, codec);
  } else if (result == MQTT_RESULT_ERROR) {
    return MQTT_RESULT_CLOSE_CONNECTION;
  }
  return result;
}