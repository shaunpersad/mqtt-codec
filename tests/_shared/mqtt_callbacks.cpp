#include "../../src/_shared/mqtt_callbacks.h"
#include "../../src/mqtt_codec.h"
#include "../_catch/catch.hpp"

mqtt_result byte_callback(mqtt_codec *codec, mqtt_byte value) {
  *(mqtt_byte *)codec->context = value;
  return MQTT_RESULT_DONE;
}

mqtt_result error_byte_callback(mqtt_codec *codec, mqtt_byte value) {
  return MQTT_RESULT_ERROR;
}

mqtt_result int2_callback(mqtt_codec *codec, mqtt_int2 value) {
  *(mqtt_int2 *)codec->context = value;
  return MQTT_RESULT_DONE;
}

mqtt_result error_int2_callback(mqtt_codec *codec, mqtt_int2 value) {
  return MQTT_RESULT_ERROR;
}

mqtt_result int4_callback(mqtt_codec *codec, mqtt_int4 value) {
  *(mqtt_int4 *)codec->context = value;
  return MQTT_RESULT_DONE;
}

mqtt_result error_int4_callback(mqtt_codec *codec, mqtt_int4 value) {
  return MQTT_RESULT_ERROR;
}

mqtt_result intv_callback(mqtt_codec *codec, mqtt_intv value) {
  *(mqtt_intv *)codec->context = value;
  return MQTT_RESULT_DONE;
}

mqtt_result error_intv_callback(mqtt_codec *codec, mqtt_intv value) {
  return MQTT_RESULT_ERROR;
}

mqtt_result binary_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  auto *binary = (mqtt_binary *)codec->context;
  binary->length = length;
  binary->data = at;
  return MQTT_RESULT_DONE;
}

mqtt_result error_binary_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  return MQTT_RESULT_ERROR;
}

mqtt_result utf8_string_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  auto utf8_string = (mqtt_utf8_string *)codec->context;
  utf8_string->length = length;
  utf8_string->data = at;
  return MQTT_RESULT_DONE;
}

mqtt_result error_utf8_string_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  return MQTT_RESULT_ERROR;
}

mqtt_result callback(mqtt_codec *codec) {
  *(int *)codec->context = 1;
  return MQTT_RESULT_DONE;
}

mqtt_result error_callback(mqtt_codec *codec) {
  return MQTT_RESULT_ERROR;
}

TEST_CASE("mqtt_byte_callback", "[unit][shared][byte][callback]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  mqtt_codec codec;
  mqtt_byte context;
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("emits the value") {
    mqtt_byte value = GENERATE(take(1, random(0, MQTT_MAX_BYTE)));
    REQUIRE(mqtt_byte_callback(byte_callback, &codec, value) == MQTT_RESULT_DONE);
    REQUIRE(context == value);
  }

  SECTION("handles callbacks that do not exist") {
    mqtt_byte value = GENERATE(take(1, random(0, MQTT_MAX_BYTE)));
    REQUIRE(mqtt_byte_callback(nullptr, &codec, value) == MQTT_RESULT_DONE);
  }

  SECTION("aborts with an error if the callback returns an error") {
    mqtt_byte value = GENERATE(take(1, random(0, MQTT_MAX_BYTE)));
    REQUIRE(mqtt_byte_callback(error_byte_callback, &codec, value) == MQTT_RESULT_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}

TEST_CASE("mqtt_int2_callback", "[unit][shared][int2][callback]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  mqtt_codec codec;
  mqtt_int2 context;
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("emits the value") {
    mqtt_int2 value = GENERATE(take(1, random(0, MQTT_MAX_INT2)));
    REQUIRE(mqtt_int2_callback(int2_callback, &codec, value) == MQTT_RESULT_DONE);
    REQUIRE(context == value);
  }

  SECTION("handles callbacks that do not exist") {
    mqtt_int2 value = GENERATE(take(1, random(0, MQTT_MAX_INT2)));
    REQUIRE(mqtt_int2_callback(nullptr, &codec, value) == MQTT_RESULT_DONE);
  }

  SECTION("aborts with an error if the callback returns an error") {
    mqtt_int2 value = GENERATE(take(1, random(0, MQTT_MAX_INT2)));
    REQUIRE(mqtt_int2_callback(error_int2_callback, &codec, value) == MQTT_RESULT_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}

TEST_CASE("mqtt_int4_callback", "[unit][shared][int4][callback]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  mqtt_codec codec;
  mqtt_int4 context;
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("emits the value") {
    mqtt_int4 value = GENERATE(take(1, random((mqtt_int4)0, (mqtt_int4)MQTT_MAX_INT4)));
    REQUIRE(mqtt_int4_callback(int4_callback, &codec, value) == MQTT_RESULT_DONE);
    REQUIRE(context == value);
  }

  SECTION("handles callbacks that do not exist") {
    mqtt_int4 value = GENERATE(take(1, random((mqtt_int4)0, (mqtt_int4)MQTT_MAX_INT4)));
    REQUIRE(mqtt_int4_callback(nullptr, &codec, value) == MQTT_RESULT_DONE);
  }

  SECTION("aborts with an error if the callback returns an error") {
    mqtt_int4 value = GENERATE(take(1, random((mqtt_int4)0, (mqtt_int4)MQTT_MAX_INT4)));
    REQUIRE(mqtt_int4_callback(error_int4_callback, &codec, value) == MQTT_RESULT_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}

TEST_CASE("mqtt_intv_callback", "[unit][shared][intv][callback]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  mqtt_codec codec;
  mqtt_intv context;
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("emits the value") {
    mqtt_intv value = GENERATE(take(1, random((mqtt_intv)0, (mqtt_intv)MQTT_MAX_INTV)));
    REQUIRE(mqtt_intv_callback(intv_callback, &codec, value) == MQTT_RESULT_DONE);
    REQUIRE(context == value);
  }

  SECTION("handles callbacks that do not exist") {
    mqtt_intv value = GENERATE(take(1, random((mqtt_intv)0, (mqtt_intv)MQTT_MAX_INTV)));
    REQUIRE(mqtt_intv_callback(nullptr, &codec, value) == MQTT_RESULT_DONE);
  }

  SECTION("aborts with an error if the callback returns an error") {
    mqtt_intv value = GENERATE(take(1, random((mqtt_intv)0, (mqtt_intv)MQTT_MAX_INTV)));
    REQUIRE(mqtt_intv_callback(error_intv_callback, &codec, value) == MQTT_RESULT_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}

TEST_CASE("mqtt_binary_callback", "[unit][shared][binary][callback]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  mqtt_codec codec;
  mqtt_binary context;
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("emits the value") {
    mqtt_int2 length = 6;
    mqtt_byte data[6] = { 'h', 'e', 'l', 'l', 'o' };
    REQUIRE(mqtt_binary_callback(binary_callback, &codec, data, length, length) == MQTT_RESULT_DONE);
    REQUIRE(context.length == length);
    REQUIRE(context.data == data);
  }

  SECTION("handles callbacks that do not exist") {
    mqtt_int2 length = 6;
    mqtt_byte data[6] = { 'h', 'e', 'l', 'l', 'o' };
    REQUIRE(mqtt_binary_callback(nullptr, &codec, data, length, length) == MQTT_RESULT_DONE);
  }

  SECTION("aborts with an error if the callback returns an error") {
    mqtt_int2 length = 6;
    mqtt_byte data[6] = { 'h', 'e', 'l', 'l', 'o' };
    REQUIRE(mqtt_binary_callback(error_binary_callback, &codec, data, length, length) == MQTT_RESULT_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}

TEST_CASE("mqtt_utf8_string_callback", "[unit][shared][utf8_string][callback]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  mqtt_codec codec;
  mqtt_utf8_string context;
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("emits the value") {
    mqtt_int2 length = 6;
    mqtt_byte data[6] = { 'h', 'e', 'l', 'l', 'o' };
    REQUIRE(mqtt_utf8_string_callback(utf8_string_callback, &codec, data, length, length) == MQTT_RESULT_DONE);
    REQUIRE(context.length == length);
    REQUIRE(context.data == data);
  }

  SECTION("handles callbacks that do not exist") {
    mqtt_int2 length = 6;
    mqtt_byte data[6] = { 'h', 'e', 'l', 'l', 'o' };
    REQUIRE(mqtt_utf8_string_callback(nullptr, &codec, data, length, length) == MQTT_RESULT_DONE);
  }

  SECTION("aborts with an error if the callback returns an error") {
    mqtt_int2 length = 6;
    mqtt_byte data[6] = { 'h', 'e', 'l', 'l', 'o' };
    REQUIRE(mqtt_utf8_string_callback(error_utf8_string_callback, &codec, data, length, length) == MQTT_RESULT_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}

TEST_CASE("mqtt_callback", "[unit][shared][callback]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  mqtt_codec codec;
  int context = 0;
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("emits the codec only") {
    REQUIRE(mqtt_callback(callback, &codec) == MQTT_RESULT_DONE);
    REQUIRE(context == 1);
  }

  SECTION("handles callbacks that do not exist") {
    REQUIRE(mqtt_callback(nullptr, &codec) == MQTT_RESULT_DONE);
  }

  SECTION("aborts with an error if the callback returns an error") {
    REQUIRE(mqtt_callback(error_callback, &codec) == MQTT_RESULT_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}