#include "mqtt_int2_decode.h"

#include "../../_shared/mqtt_callbacks.h"

static const mqtt_int2 shifts[2] = { 8u, 0 };
static const int returns[2] = { MQTT_RESULT_DONE, MQTT_RESULT_IGNORE };

static mqtt_result always_valid(mqtt_codec *codec, mqtt_int2 value) {
  return MQTT_RESULT_DONE;
}

mqtt_result mqtt_int2_decode(mqtt_byte byte, mqtt_int2 *value, uint8_t *length) {
  if (!(*length)) {
    *value = 0;
  }
  *value |= (mqtt_int2)byte << shifts[*length];
  *length = !(*length);
  return returns[*length];
}

mqtt_result mqtt_int2_emit_valid(
    mqtt_codec *codec, const mqtt_byte byte, const mqtt_int2_cb cb, const mqtt_int2_cb validator) {
  mqtt_result result = mqtt_int2_decode(byte, &codec->decoder.int2_value, &codec->decoder.int2_length);
  switch (result) {
    case MQTT_RESULT_DONE:
      result = validator(codec, codec->decoder.int2_value);
      if (result != MQTT_RESULT_DONE) {
        return result;
      }
      return mqtt_int2_callback(cb, codec, codec->decoder.int2_value);
    case MQTT_RESULT_ERROR:
      codec->decoder.reason_code = MQTT_REASON_CODE_MALFORMED_PACKET;
      break;
    default:
      break;
  }
  return result;
}

mqtt_result mqtt_int2_emit(mqtt_codec *codec, const mqtt_byte byte, const mqtt_int2_cb cb) {
  return mqtt_int2_emit_valid(codec, byte, cb, always_valid);
}