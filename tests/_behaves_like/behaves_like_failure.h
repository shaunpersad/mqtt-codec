#ifndef MQTT_CODEC_BEHAVES_LIKE_FAILURE_H
#define MQTT_CODEC_BEHAVES_LIKE_FAILURE_H
#include "../../src/mqtt_codec.h"
#ifdef __cplusplus
extern "C" {
#endif

void fails_with(mqtt_codec *codec, mqtt_reason_code reason_code, const char *reason_string);
void behaves_like_failure(mqtt_codec *codec, mqtt_decoder_state fn);
void behaves_like_failure_if_repeated(mqtt_codec *codec, mqtt_decoder_state fn, size_t num_repeated);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_BEHAVES_LIKE_FAILURE_H
