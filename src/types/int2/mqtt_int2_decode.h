#ifndef MQTT_CODEC_MQTT_INT2_DECODE_H
#define MQTT_CODEC_MQTT_INT2_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../../mqtt_defs.h"

typedef enum mqtt_int2_type {
  MQTT_INT2_TYPE_ANY,
  MQTT_INT2_TYPE_NON_ZERO
} mqtt_int2_type;

mqtt_result mqtt_int2_decode(mqtt_byte byte, mqtt_int2 *value, uint8_t *length);
mqtt_result mqtt_int2_emit(mqtt_codec *codec, mqtt_byte byte, mqtt_int2_cb cb, mqtt_int2_type type);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_INT2_DECODE_H
