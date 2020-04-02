#include "mqtt_codec.h"
#include "packets/_shared/mqtt_header_decode.h"
#include "string.h"

void mqtt_codec_init(mqtt_codec *codec) {
  memset(codec, 0, sizeof(*codec));
  codec->decoder.state = mqtt_header_decode_first_byte;
}

mqtt_result mqtt_codec_decode(mqtt_codec *codec, const mqtt_codec_settings *settings,
                              const mqtt_byte *data, size_t data_length) {
  codec->decoder.data = data;
  codec->decoder.data_parsed = 0;
  codec->decoder.data_length = data_length;
  mqtt_byte byte;
  int result;
  for (codec->decoder.data_parsed = 0; codec->decoder.data_parsed < codec->decoder.data_length;
       codec->decoder.data_parsed++) {
    byte = data[codec->decoder.data_parsed];
    result = codec->decoder.state(codec, byte);
    if (result == MQTT_RESULT_ERROR) {
      break;
    }
  }
  return codec->decoder.data_parsed;
}