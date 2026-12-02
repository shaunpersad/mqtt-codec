#include "mqtt_codec.h"

#include <string.h>

void mqtt_codec_settings_init(mqtt_codec_settings *settings) {
  memset(settings, 0, sizeof(*settings));
}

void mqtt_codec_init(mqtt_codec *codec, mqtt_codec_mode mode, mqtt_codec_settings *settings, void *context) {
  memset(codec, 0, sizeof(*codec));
  codec->mode = mode;
  codec->settings = settings;
  codec->context = context;
}

mqtt_result mqtt_codec_decode(mqtt_codec *codec, const mqtt_byte *data, size_t data_length) {
  (void)data;
  (void)data_length;
  codec->decoder.reason_code = MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR;
  return MQTT_RESULT_ERROR;
}

mqtt_result mqtt_codec_encode(
    mqtt_codec *codec, const mqtt_message *message, mqtt_byte *out, size_t capacity, size_t *length) {
  (void)message;
  (void)out;
  (void)capacity;
  *length = 0;
  codec->encoder.reason_code = MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR;
  return MQTT_RESULT_ERROR;
}

mqtt_result mqtt_codec_fail(mqtt_codec *codec, mqtt_reason_code reason_code, const char *reason_string) {
  (void)reason_string;
  codec->decoder.reason_code = reason_code;
  return MQTT_RESULT_ERROR;
}

mqtt_connect_return_code mqtt_reason_code_to_connect_return_code(mqtt_reason_code reason_code) {
  (void)reason_code;
  return MQTT_CONNECT_RETURN_CODE_SERVER_UNAVAILABLE;
}
