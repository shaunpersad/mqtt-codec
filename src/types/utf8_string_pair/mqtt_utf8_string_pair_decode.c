#include "mqtt_utf8_string_pair_decode.h"
#include "../utf8_string/mqtt_utf8_string_decode.h"

mqtt_result mqtt_utf8_string_pair_emit(mqtt_codec *codec, mqtt_byte byte,
                                       mqtt_utf8_string_cb name_cb, mqtt_utf8_string_cb value_cb) {
  mqtt_utf8_string_cb cb = codec->decoder.utf8_string_pair_length == 0 ? name_cb : value_cb;
  int result = mqtt_utf8_string_emit(codec, byte, cb, 0);
  if (result == MQTT_RESULT_DONE) {
    if (++codec->decoder.utf8_string_pair_length == 2) {
      codec->decoder.utf8_string_pair_length = 0;
      return MQTT_RESULT_DONE;
    }
    return MQTT_RESULT_CONTINUE;
  }
  return result;
}