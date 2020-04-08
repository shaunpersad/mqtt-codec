#include "mqtt_int4_decode.h"
#include "../../_shared/mqtt_callbacks.h"

static const mqtt_byte shifts[4] = {24u, 16u, 8u, 0};

mqtt_result mqtt_int4_decode(mqtt_byte byte, mqtt_int4 *value, uint8_t *length) {
  if (*length == 0) {
    *value = 0;
  }
  *value |= (mqtt_int4)byte << shifts[(*length)++];
  if (*length == 4) {
    *length = 0;
    return MQTT_RESULT_DONE;
  }
  return MQTT_RESULT_IGNORE;
}

mqtt_result mqtt_int4_emit(mqtt_codec *codec, const mqtt_byte byte, const mqtt_int4_cb cb) {
  mqtt_result result =
      mqtt_int4_decode(byte, &codec->decoder.int4_value, &codec->decoder.int4_length);
  switch (result) {
    case MQTT_RESULT_DONE:
      return mqtt_int4_callback(cb, codec, codec->decoder.int4_value);
    case MQTT_RESULT_ERROR:
      codec->decoder.reason_code = MQTT_REASON_CODE_MALFORMED_PACKET;
      break;
    default:
      break;
  }
  return result;
}