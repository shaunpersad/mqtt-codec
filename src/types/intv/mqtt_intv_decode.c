#include "mqtt_intv_decode.h"

static const uint32_t multipliers[4] = { 1, 128, 16384, 2097152 };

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