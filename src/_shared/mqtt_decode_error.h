#ifndef MQTT_CODEC_MQTT_DECODE_ERROR_H
#define MQTT_CODEC_MQTT_DECODE_ERROR_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../mqtt.h"

mqtt_result mqtt_decode_error(mqtt_codec *codec, mqtt_decode_error_type type);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_DECODE_ERROR_H
