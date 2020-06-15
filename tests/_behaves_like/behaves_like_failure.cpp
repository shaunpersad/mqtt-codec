#include "behaves_like_failure.h"

#include "../_catch/catch.hpp"

void fails_with(mqtt_codec *codec, mqtt_reason_code reason_code, const char *reason_string) {
  REQUIRE(codec->decoder.reason_code == reason_code);
  REQUIRE(strcmp((const char *)codec->decoder.reason_string.data, reason_string) == 0);
}

void behaves_like_failure(mqtt_codec *codec, mqtt_decoder_state fn) {
  mqtt_result result;
  mqtt_byte byte;

  for (codec->decoder.data_parsed = 0; codec->decoder.data_parsed < codec->decoder.data_length; codec->decoder.data_parsed++) {
    byte = codec->decoder.data[codec->decoder.data_parsed];
    result = fn(codec, byte);
    if (result == MQTT_RESULT_ERROR) {
      break;
    }
  }
  REQUIRE(result == MQTT_RESULT_ERROR);
}

void behaves_like_failure_if_repeated(mqtt_codec *codec, mqtt_decoder_state fn, size_t num_repeated) {
  mqtt_result result;
  mqtt_byte byte;

  for (size_t repeat = 0; repeat < num_repeated; repeat++) {
    for (codec->decoder.data_parsed = 0; codec->decoder.data_parsed < codec->decoder.data_length; codec->decoder.data_parsed++) {
      byte = codec->decoder.data[codec->decoder.data_parsed];
      result = fn(codec, byte);
      if (result == MQTT_RESULT_ERROR) {
        break;
      }
    }
  }
  REQUIRE(result == MQTT_RESULT_ERROR);
}