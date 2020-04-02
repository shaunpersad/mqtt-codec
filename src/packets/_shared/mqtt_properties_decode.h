#ifndef MQTT_CODEC_MQTT_PROPERTIES_DECODE_H
#define MQTT_CODEC_MQTT_PROPERTIES_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../../mqtt_defs.h"

mqtt_result mqtt_properties_emit(mqtt_codec *codec, mqtt_byte byte);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_PROPERTIES_DECODE_H
