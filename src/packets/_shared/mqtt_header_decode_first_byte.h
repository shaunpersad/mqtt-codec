#ifndef MQTT_CODEC_MQTT_HEADER_DECODE_FIRST_BYTE_H
#define MQTT_CODEC_MQTT_HEADER_DECODE_FIRST_BYTE_H
#ifdef __cplusplus
extern "C" {
#endif
#include "../../mqtt_defs.h"
mqtt_result mqtt_header_decode_first_byte(mqtt_codec *codec, const mqtt_codec_settings *settings, mqtt_byte byte);
#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_HEADER_DECODE_FIRST_BYTE_H
