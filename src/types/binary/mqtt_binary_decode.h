#ifndef MQTT_CODEC_MQTT_BINARY_DECODE_H
#define MQTT_CODEC_MQTT_BINARY_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../../mqtt_defs.h"

mqtt_result mqtt_binary_decode(mqtt_byte byte, mqtt_int2 *total_size, uint8_t *total_size_length,
                               mqtt_int2 *length);
mqtt_result mqtt_binary_emit(mqtt_codec *codec, mqtt_byte byte, mqtt_binary_cb cb);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_BINARY_DECODE_H
