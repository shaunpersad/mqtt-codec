#ifndef MQTT_CODEC_MQTT_INTV_DECODE_H
#define MQTT_CODEC_MQTT_INTV_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../../mqtt_defs.h"

mqtt_result mqtt_intv_decode(mqtt_byte byte, mqtt_intv *value, uint8_t *length);
mqtt_result mqtt_intv_emit_valid(mqtt_codec *codec, mqtt_byte byte, mqtt_intv_cb cb, mqtt_intv_cb validator);
mqtt_result mqtt_intv_emit(mqtt_codec *codec, mqtt_byte byte, mqtt_intv_cb cb);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_INTV_DECODE_H
