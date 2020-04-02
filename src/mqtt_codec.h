#ifndef MQTT_CODEC_MQTT_CODEC_H
#define MQTT_CODEC_MQTT_CODEC_H
#ifdef __cplusplus
extern "C" {
#endif

#include "mqtt_defs.h"

void mqtt_codec_init(mqtt_codec *codec);

enum mqtt_result mqtt_codec_decode(mqtt_codec *codec, const mqtt_codec_settings *settings,
                                   const mqtt_byte *data, size_t data_length);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_CODEC_H
