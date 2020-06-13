#include "mqtt_binary_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_decode_error.h"
#include "../int2/mqtt_int2_decode.h"
#include <stdio.h>

mqtt_result mqtt_binary_decode(mqtt_byte byte, mqtt_int2 *total_size, uint8_t *total_size_length, mqtt_int2 *length) {
  switch (*length) {
    case 0:
      *total_size = 0;
      if (mqtt_int2_decode(byte, total_size, total_size_length) != MQTT_RESULT_IGNORE) {
        return MQTT_RESULT_ERROR;
      }
      (*length)++;
      return MQTT_RESULT_IGNORE;
    case 1:
      if (mqtt_int2_decode(byte, total_size, total_size_length) != MQTT_RESULT_DONE) {
        return MQTT_RESULT_ERROR;
      }
      if (*total_size == 0) {
        *length = 0;
        return MQTT_RESULT_DONE;
      }
      (*length)++;
      return MQTT_RESULT_IGNORE;
    default:
      if (++(*length) == (*total_size + 2)) {
        *length = 0;
        return MQTT_RESULT_DONE;
      }
      return MQTT_RESULT_CONTINUE;
  }
}

mqtt_result mqtt_binary_emit(mqtt_codec *codec, const mqtt_byte byte, const mqtt_binary_cb cb) {
  mqtt_result result = mqtt_binary_decode(
      byte, &codec->decoder.binary_total_size, &codec->decoder.binary_total_size_length, &codec->decoder.binary_length);

  if (result == MQTT_RESULT_DONE && codec->decoder.binary_total_size == 0) {
    printf("in here\n");
    return MQTT_RESULT_DONE;
  }
  if (result == MQTT_RESULT_ERROR) {
    return mqtt_decode_error(codec, "Could not decode binary value.", MQTT_REASON_CODE_MALFORMED_PACKET);
  }
  if (result != MQTT_RESULT_DONE && codec->decoder.binary_length <= 2) {
    return MQTT_RESULT_IGNORE;
  }
  if (!codec->decoder.binary_start_index_set) {
    codec->decoder.binary_start_index = codec->decoder.data_parsed;
    codec->decoder.binary_start_index_set = 1;
  }
  if (result == MQTT_RESULT_DONE || codec->decoder.data_parsed == (codec->decoder.data_length - 1)) {
    codec->decoder.binary_start_index_set = 0;
    if (mqtt_binary_callback(cb,
                             codec,
                             &codec->decoder.data[codec->decoder.binary_start_index],
                             (codec->decoder.data_parsed + 1) - codec->decoder.binary_start_index,
                             codec->decoder.binary_total_size) != MQTT_RESULT_DONE) {
      return MQTT_RESULT_ERROR;
    }
  }
  return result;
}