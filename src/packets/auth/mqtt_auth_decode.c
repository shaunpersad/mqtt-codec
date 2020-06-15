#include "mqtt_auth_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_decode_error.h"
#include "../../_shared/mqtt_header_decode.h"
#include "../../_shared/mqtt_properties_emit.h"
#include "../../types/intv/mqtt_intv_decode.h"

mqtt_result mqtt_auth_decode_reason_code(mqtt_codec *codec, mqtt_byte byte) {
  switch (byte) {
    case MQTT_REASON_CODE_SUCCESS:
    case MQTT_REASON_CODE_CONTINUE_AUTHENTICATION:
    case MQTT_REASON_CODE_REAUTHENTICATE:
      codec->decoder.packet.body.auth.reason_code = byte;
      codec->decoder.state = mqtt_auth_decode_properties_length;
      return mqtt_callback(codec->settings->on_auth_begin, codec);
    default:
      break;
  }
  return mqtt_decode_error(codec, MQTT_REASON_BAD_REASON_CODE, MQTT_REASON_CODE_PROTOCOL_ERROR);
}

mqtt_result mqtt_auth_decode_properties_length(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result =
      mqtt_intv_emit(codec, byte, codec->settings->on_auth_properties_begin, MQTT_INTV_TYPE_PROPERTIES_LENGTH);
  if (result == MQTT_RESULT_DONE) {
    if (codec->decoder.intv_value == 0) {
      return mqtt_decode_error(codec, MQTT_REASON_MISSING_PROPERTIES, MQTT_REASON_CODE_PROTOCOL_ERROR);
    }
    codec->decoder.properties_length = codec->decoder.intv_value;
    codec->decoder.allowed_properties = MQTT_AUTH_PROPERTIES;
    codec->decoder.state = mqtt_auth_decode_properties;
  }
  return result;
}

mqtt_result mqtt_auth_decode_properties(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_properties_emit(codec, byte);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.state = mqtt_header_decode_first_byte;
    result = mqtt_callback(codec->settings->on_auth_end, codec);
  }
  return result;
}