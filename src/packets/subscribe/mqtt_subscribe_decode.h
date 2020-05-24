#ifndef MQTT_CODEC_MQTT_SUBSCRIBE_DECODE_H
#define MQTT_CODEC_MQTT_SUBSCRIBE_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../../mqtt_defs.h"

mqtt_result mqtt_subscribe_decode_packet_identifier(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_subscribe_decode_properties_length(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_subscribe_decode_properties(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_subscribe_decode_topic_filter(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_subscribe_decode_subscription_options(mqtt_codec *codec, mqtt_byte byte);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_SUBSCRIBE_DECODE_H
