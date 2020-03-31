#ifndef MQTT_CODEC_MQTT_INT4_DECODE_H
#define MQTT_CODEC_MQTT_INT4_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif
#include "../../mqtt_defs.h"
mqtt_result mqtt_int4_decode(mqtt_byte byte, mqtt_int4 *value, uint8_t *length);
#ifdef __cplusplus
}
#endif
#endif //MQTT_CODEC_MQTT_INT4_DECODE_H
