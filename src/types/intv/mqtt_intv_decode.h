#ifndef MQTT_CODEC_MQTT_INTV_DECODE_H
#define MQTT_CODEC_MQTT_INTV_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif
#include "../../mqtt_defs.h"
mqtt_result mqtt_intv_decode(mqtt_byte byte, mqtt_intv *value, uint8_t *length);
#ifdef __cplusplus
}
#endif
#endif //MQTT_CODEC_MQTT_INTV_DECODE_H
