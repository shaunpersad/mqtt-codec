#include "mqtt_int4_decode.h"

static const mqtt_byte shifts[4] = { 24u, 16u, 8u, 0 };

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