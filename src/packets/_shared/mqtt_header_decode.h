#ifndef MQTT_CODEC_MQTT_HEADER_DECODE_H
#define MQTT_CODEC_MQTT_HEADER_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../../mqtt_defs.h"

mqtt_result mqtt_header_decode_first_byte(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_header_decode_remaining_length(mqtt_codec *codec, mqtt_byte byte);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_HEADER_DECODE_H
