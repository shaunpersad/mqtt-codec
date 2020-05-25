#ifndef MQTT_CODEC_MQTT_INTV_DECODE_H
#define MQTT_CODEC_MQTT_INTV_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../../mqtt.h"

typedef enum mqtt_intv_type {
  MQTT_INTV_TYPE_ANY,
  MQTT_INTV_TYPE_NON_ZERO,
  MQTT_INTV_TYPE_PROPERTIES_LENGTH
} mqtt_intv_type;

mqtt_result mqtt_intv_decode(mqtt_byte byte, mqtt_intv *value, uint8_t *length);
mqtt_result mqtt_intv_emit(mqtt_codec *codec, mqtt_byte byte, mqtt_intv_cb cb, mqtt_intv_type type);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_INTV_DECODE_H
