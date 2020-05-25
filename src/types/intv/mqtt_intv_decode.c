#include "mqtt_intv_decode.h"

#include "../../_shared/mqtt_callbacks.h"

static const uint32_t multipliers[4] = { 1, 128, 16384, 2097152 };

static mqtt_result always_valid(mqtt_codec *codec, mqtt_intv value) {
  return MQTT_RESULT_DONE;
}

mqtt_result mqtt_intv_decode(mqtt_byte byte, mqtt_intv *value, uint8_t *length) {
  if (!(*length)) {
    *value = 0;
  } else if (!byte) {
    return MQTT_RESULT_ERROR;
  }
  *value += (byte & 127u) * multipliers[(*length)++];
  if ((byte & 128u) == 0) {
    *length = 0;
    return MQTT_RESULT_DONE;
  }
  if (*length == 4) {
    return MQTT_RESULT_ERROR;
  }
  return MQTT_RESULT_IGNORE;
}

mqtt_result mqtt_intv_emit_valid(
    mqtt_codec *codec, mqtt_byte byte, const mqtt_intv_cb cb, const mqtt_intv_cb validator) {
  mqtt_result result = mqtt_intv_decode(byte, &codec->decoder.intv_value, &codec->decoder.intv_length);
  switch (result) {
    case MQTT_RESULT_DONE:
      result = validator(codec, codec->decoder.intv_value);
      if (result != MQTT_RESULT_DONE) {
        return result;
      }
      return mqtt_intv_callback(cb, codec, codec->decoder.intv_value);
    case MQTT_RESULT_ERROR:
      codec->decoder.reason_code = MQTT_REASON_CODE_MALFORMED_PACKET;
      break;
    default:
      break;
  }
  return result;
}

mqtt_result mqtt_intv_emit(mqtt_codec *codec, mqtt_byte byte, const mqtt_intv_cb cb, mqtt_intv_type type) {
  mqtt_result result = mqtt_intv_decode(byte, &codec->decoder.intv_value, &codec->decoder.intv_length);
  switch (result) {
    case MQTT_RESULT_DONE:
      if (type == MQTT_INTV_TYPE_NON_ZERO && codec->decoder.intv_value == 0) {
        codec->decoder.reason_code = MQTT_REASON_CODE_PROTOCOL_ERROR;
        return MQTT_RESULT_ERROR;
      }
      return mqtt_intv_callback(cb, codec, codec->decoder.intv_value);
    case MQTT_RESULT_ERROR:
      codec->decoder.reason_code = MQTT_REASON_CODE_MALFORMED_PACKET;
      break;
    default:
      break;
  }
  return result;
}