#include "mqtt_int2_decode.h"

static const mqtt_byte shifts[2] = { 8u, 0 };
static const int returns[2] = { MQTT_RESULT_DONE, MQTT_RESULT_IGNORE };

mqtt_result mqtt_int2_decode(mqtt_byte byte, mqtt_int2 *value, uint8_t *length) {
  if (!(*length)) {
    *value = 0;
  }
  *value |= (mqtt_int2)byte << shifts[*length];
  *length = !(*length);
  return returns[*length];
}