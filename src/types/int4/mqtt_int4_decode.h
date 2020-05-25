#ifndef MQTT_CODEC_MQTT_INT4_DECODE_H
#define MQTT_CODEC_MQTT_INT4_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../../mqtt_defs.h"

typedef enum mqtt_int4_type {
  MQTT_INT4_TYPE_ANY,
  MQTT_INT4_TYPE_NON_ZERO
} mqtt_int4_type;

mqtt_result mqtt_int4_decode(mqtt_byte byte, mqtt_int4 *value, uint8_t *length);
mqtt_result mqtt_int4_emit(mqtt_codec *codec, mqtt_byte byte, mqtt_int4_cb cb, mqtt_int4_type type);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_INT4_DECODE_H
