#ifndef MQTT_CODEC_MQTT_UTF8_STRING_DECODE_H
#define MQTT_CODEC_MQTT_UTF8_STRING_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../../mqtt_defs.h"

mqtt_result mqtt_utf8_string_decode(mqtt_byte byte, mqtt_int2 *total_size,
                                    uint8_t *total_size_length, mqtt_int2 *length,
                                    uint32_t *utf8_state, uint32_t *utf8_code_point);
mqtt_result mqtt_utf8_string_emit(mqtt_codec *codec, mqtt_byte byte, mqtt_utf8_string_cb cb);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_UTF8_STRING_DECODE_H
