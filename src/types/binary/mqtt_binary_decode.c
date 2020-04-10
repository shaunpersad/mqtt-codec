#include "mqtt_binary_decode.h"
#include "../../_shared/mqtt_callbacks.h"
#include "../int2/mqtt_int2_decode.h"

mqtt_result mqtt_binary_decode(mqtt_byte byte, mqtt_int2 *total_size, uint8_t *total_size_length,
                               mqtt_int2 *length) {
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
  size_t index = codec->decoder.data_parsed;
  mqtt_result result =
      mqtt_binary_decode(byte, &codec->decoder.binary_total_size,
                         &codec->decoder.binary_total_size_length, &codec->decoder.binary_length);
  mqtt_int2 binary_remainder =
      codec->decoder.binary_total_size - (codec->decoder.binary_length - 2);
  size_t buffer_remainder = codec->decoder.data_length - index;
  size_t skip = (buffer_remainder > binary_remainder ? binary_remainder : buffer_remainder);
  switch (result) {
    case MQTT_RESULT_DONE:
      if (codec->decoder.binary_total_size == 0) {
        return MQTT_RESULT_DONE;
      }
      // intentional fallthrough
    case MQTT_RESULT_CONTINUE:
      codec->decoder.data_parsed += (skip - 1);
      codec->decoder.binary_length += skip;
      if (mqtt_binary_callback(cb, codec, &codec->decoder.data[index],
                               codec->decoder.binary_length - 2,
                               codec->decoder.binary_total_size) == MQTT_RESULT_ERROR) {
        return MQTT_RESULT_ERROR;
      }
      break;
    case MQTT_RESULT_ERROR:
      codec->decoder.reason_code = MQTT_REASON_CODE_MALFORMED_PACKET;
      break;
    default:
      break;
  }
  return result;
}