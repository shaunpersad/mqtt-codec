#ifndef MQTT_CODEC_MQTT_INT2_DECODE_H
#define MQTT_CODEC_MQTT_INT2_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif
#include "../../mqtt_defs.h"
mqtt_result mqtt_int2_decode(mqtt_byte byte, mqtt_int2 *value, uint8_t *length);
#ifdef __cplusplus
}
#endif
#endif //MQTT_CODEC_MQTT_INT2_DECODE_H
