#ifndef MQTT_CODEC_MQTT_PUBCOMP_DECODE_H
#define MQTT_CODEC_MQTT_PUBCOMP_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../../mqtt_defs.h"

mqtt_result mqtt_pubcomp_decode_packet_identifier(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_pubcomp_decode_reason_code(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_pubcomp_decode_properties_length(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_pubcomp_decode_properties(mqtt_codec *codec, mqtt_byte byte);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_PUBCOMP_DECODE_H
