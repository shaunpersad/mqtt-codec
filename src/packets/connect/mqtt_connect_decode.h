#ifndef MQTT_CODEC_MQTT_CONNECT_DECODE_H
#define MQTT_CODEC_MQTT_CONNECT_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif
#include "../../mqtt_defs.h"

mqtt_result mqtt_connect_decode_protocol_name(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_connect_decode_protocol_version(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_connect_decode_flags(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_connect_decode_keep_alive(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_connect_decode_properties_length(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_connect_decode_properties(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_connect_decode_client_identifier(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_connect_decode_will_properties_length(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_connect_decode_will_properties(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_connect_decode_will_topic(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_connect_decode_will_payload(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_connect_decode_username(mqtt_codec *codec, mqtt_byte byte);
mqtt_result mqtt_connect_decode_password(mqtt_codec *codec, mqtt_byte byte);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_CONNECT_DECODE_H
