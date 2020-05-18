#ifndef MQTT_CODEC_MQTT_CONNACK_DECODE_H
#define MQTT_CODEC_MQTT_CONNACK_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif
#include "../../mqtt_defs.h"

mqtt_result mqtt_connack_decode_acknowledge_flags(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_connack_decode_reason_code(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_connack_decode_properties_length(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_connack_decode_properties(mqtt_codec *codec, mqtt_byte byte);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_CONNACK_DECODE_H
