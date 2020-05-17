#ifndef MQTT_CODEC_MQTT_INT4_DECODE_H
#define MQTT_CODEC_MQTT_INT4_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../../mqtt_defs.h"

mqtt_result mqtt_int4_decode(mqtt_byte byte, mqtt_int4 *value, uint8_t *length);
mqtt_result mqtt_int4_emit_valid(mqtt_codec *codec, mqtt_byte byte, mqtt_int4_cb cb, mqtt_int4_cb validator);
mqtt_result mqtt_int4_emit(mqtt_codec *codec, mqtt_byte byte, mqtt_int4_cb cb);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_INT4_DECODE_H
