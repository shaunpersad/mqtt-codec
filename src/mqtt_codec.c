#include "mqtt_codec.h"
#include "_shared/mqtt_header_decode.h"
#include "mqtt_defs.h"
#include "string.h"

void mqtt_codec_settings_init(mqtt_codec_settings *settings) {
  memset(settings, 0, sizeof(*settings));
}

void mqtt_codec_init(mqtt_codec *codec, mqtt_codec_settings *settings, void *context) {
  memset(codec, 0, sizeof(*codec));
  codec->decoder.state = mqtt_header_decode_first_byte;
  codec->settings = settings;
  codec->context = context;
}

mqtt_result mqtt_codec_decode(mqtt_codec *codec, const mqtt_byte *data, size_t data_length) {
  codec->decoder.data = data;
  codec->decoder.data_parsed = 0;
  codec->decoder.data_length = data_length;
  mqtt_result result = MQTT_RESULT_ERROR;
  mqtt_byte byte;
  for (codec->decoder.data_parsed = 0; codec->decoder.data_parsed < codec->decoder.data_length;
       codec->decoder.data_parsed++) {
    byte = data[codec->decoder.data_parsed];
    result = codec->decoder.state(codec, byte);
    if (result == MQTT_RESULT_ERROR) {
      if (!codec->decoder.reason_code) {
        codec->decoder.reason_code = MQTT_REASON_CODE_UNSPECIFIED_ERROR;
      }
      break;
    }
  }
  return result;
}