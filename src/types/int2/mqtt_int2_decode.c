#include "mqtt_int2_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_decode_error.h"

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

mqtt_result mqtt_int2_emit(mqtt_codec *codec, const mqtt_byte byte, const mqtt_int2_cb cb, mqtt_int2_type type) {
  mqtt_result result = mqtt_int2_decode(byte, &codec->decoder.int2_value, &codec->decoder.int2_length);
  switch (result) {
    case MQTT_RESULT_DONE:
      if (type == MQTT_INT2_TYPE_NON_ZERO && codec->decoder.int2_value == 0) {
        return mqtt_decode_error(codec, "Two-byte integer value cannot be 0.", MQTT_REASON_CODE_PROTOCOL_ERROR);
      }
      return mqtt_int2_callback(cb, codec, codec->decoder.int2_value);
    case MQTT_RESULT_ERROR:
      return mqtt_decode_error(codec, "Could not decode two-byte integer value.", MQTT_REASON_CODE_MALFORMED_PACKET);
    default:
      break;
  }
  return result;
}