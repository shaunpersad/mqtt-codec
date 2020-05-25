#include "mqtt_decode_error.h"

#include <string.h>

mqtt_result mqtt_decode_error(mqtt_codec *codec, const char *reason, mqtt_reason_code code) {
  codec->decoder.reason_code = code;
  if (!codec->decoder.reason_string.length) {
    codec->decoder.reason_string.data = (mqtt_byte *)reason;
    codec->decoder.reason_string.length = strlen(reason);
  }
  return MQTT_RESULT_ERROR;
}