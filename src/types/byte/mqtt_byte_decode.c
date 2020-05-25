#include "mqtt_byte_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_decode_error.h"

mqtt_result mqtt_byte_decode(mqtt_byte byte, mqtt_byte_type type) {
  switch (type) {
    case MQTT_BYTE_TYPE_BOOLEAN:
    case MQTT_BYTE_TYPE_PAYLOAD_FORMAT:
      if (byte != 0 && byte != 1) {
        return MQTT_RESULT_ERROR;
      }
      break;
    default:
      break;
  }
  return MQTT_RESULT_DONE;
}

mqtt_result mqtt_byte_emit(mqtt_codec *codec, mqtt_byte byte, mqtt_byte_cb cb, mqtt_byte_type type) {
  if (mqtt_byte_decode(byte, type) != MQTT_RESULT_DONE) {
    return mqtt_decode_error(codec, "Incorrect byte value.", MQTT_REASON_CODE_PROTOCOL_ERROR);
  }
  return mqtt_byte_callback(cb, codec, byte);
}