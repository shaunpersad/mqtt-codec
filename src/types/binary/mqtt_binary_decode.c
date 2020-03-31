#include "mqtt_binary_decode.h"
#include "../int2/mqtt_int2_decode.h"

enum mqtt_result mqtt_binary_decode(mqtt_byte byte, mqtt_int2 *total_size, uint8_t *total_size_length, mqtt_int2 *length) {
  switch (*length) {
  case 0:
    *total_size = 0;
    if (mqtt_int2_decode(byte, total_size, total_size_length) != MQTT_RESULT_IGNORE) {
      return MQTT_RESULT_ERROR;
    }
    (*length)++;
    return MQTT_RESULT_IGNORE;
  case 1:
    if (mqtt_int2_decode(byte, total_size, total_size_length) != MQTT_RESULT_DONE) {
      return MQTT_RESULT_ERROR;
    }
    if (*total_size == 0) {
      *length = 0;
      return MQTT_RESULT_DONE;
    }
    (*length)++;
    return MQTT_RESULT_IGNORE;
  default:
    if (++(*length) == (*total_size + 2)) {
      *length = 0;
      return MQTT_RESULT_DONE;
    }
    return MQTT_RESULT_CONTINUE;
  }
}