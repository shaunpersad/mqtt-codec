#ifndef MQTT_CODEC_MQTT_CALLBACKS_H
#define MQTT_CODEC_MQTT_CALLBACKS_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../mqtt_defs.h"

mqtt_result mqtt_byte_callback(mqtt_byte_cb cb, mqtt_codec *codec, mqtt_byte value);
mqtt_result mqtt_int2_callback(mqtt_int2_cb cb, mqtt_codec *codec, mqtt_int2 value);
mqtt_result mqtt_int4_callback(mqtt_int4_cb cb, mqtt_codec *codec, mqtt_int4 value);
mqtt_result mqtt_intv_callback(mqtt_intv_cb cb, mqtt_codec *codec, mqtt_intv value);
mqtt_result mqtt_binary_callback(
    mqtt_binary_cb cb, mqtt_codec *codec, const mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);
mqtt_result mqtt_utf8_string_callback(
    mqtt_utf8_string_cb cb, mqtt_codec *codec, const mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);
mqtt_result mqtt_callback(mqtt_cb cb, mqtt_codec *codec);
mqtt_result mqtt_subscription_options_callback(
    mqtt_subscription_options_cb cb, mqtt_codec *codec, mqtt_subscription_options options);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_CALLBACKS_H
