#include "string.h"
#include "mqtt_codec.h"

void mqtt_codec_settings_init(mqtt_codec_settings *settings) {
  memset(settings, 0, sizeof(*settings));
}
void mqtt_codec_init(mqtt_codec *codec, void *context) {
  memset(codec, 0, sizeof(*codec));
  codec->context = context;
}

mqtt_result mqtt_codec_decode(mqtt_codec *codec, const mqtt_codec_settings *settings, const mqtt_byte *data, size_t data_length) {

}