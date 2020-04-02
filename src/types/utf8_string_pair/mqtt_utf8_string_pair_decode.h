#ifndef MQTT_CODEC_MQTT_UTF8_STRING_PAIR_DECODE_H
#define MQTT_CODEC_MQTT_UTF8_STRING_PAIR_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../../mqtt_defs.h"

mqtt_result mqtt_utf8_string_pair_emit(mqtt_codec *codec, mqtt_byte byte,
                                       mqtt_utf8_string_cb name_cb, mqtt_utf8_string_cb value_cb);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_UTF8_STRING_PAIR_DECODE_H
