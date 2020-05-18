#include "../../src/_shared/mqtt_callbacks.h"

#include "../../src/mqtt_codec.h"
#include "../_catch/catch.hpp"
#include "../_fixtures/callbacks.h"

TEST_CASE("mqtt_byte_callback", "[unit][shared][byte][callback]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  mqtt_codec codec;
  codec_context context;
  context_init(&context);
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("emits the value") {
    mqtt_byte value = GENERATE(take(1, random(0, MQTT_MAX_BYTE)));
    REQUIRE(mqtt_byte_callback(byte_callback, &codec, value) == MQTT_RESULT_DONE);
    REQUIRE(context.type == CONTEXT_TYPE_BYTE);
    REQUIRE(context.result.byte == value);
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
  codec_context context;
  context_init(&context);
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("emits the value") {
    mqtt_int2 value = GENERATE(take(1, random(0, MQTT_MAX_INT2)));
    REQUIRE(mqtt_int2_callback(int2_callback, &codec, value) == MQTT_RESULT_DONE);
    REQUIRE(context.type == CONTEXT_TYPE_INT2);
    REQUIRE(context.result.int2 == value);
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
  codec_context context;
  context_init(&context);
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("emits the value") {
    mqtt_int4 value = GENERATE(take(1, random((mqtt_int4)0, (mqtt_int4)MQTT_MAX_INT4)));
    REQUIRE(mqtt_int4_callback(int4_callback, &codec, value) == MQTT_RESULT_DONE);
    REQUIRE(context.type == CONTEXT_TYPE_INT4);
    REQUIRE(context.result.int4 == value);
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
  codec_context context;
  context_init(&context);
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("emits the value") {
    mqtt_intv value = GENERATE(take(1, random((mqtt_intv)0, (mqtt_intv)MQTT_MAX_INTV)));
    REQUIRE(mqtt_intv_callback(intv_callback, &codec, value) == MQTT_RESULT_DONE);
    REQUIRE(context.type == CONTEXT_TYPE_INTV);
    REQUIRE(context.result.intv == value);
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
  codec_context context;
  context_init(&context);
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("emits the value") {
    mqtt_int2 length = 6;
    mqtt_byte data[6] = { 'h', 'e', 'l', 'l', 'o' };
    REQUIRE(mqtt_binary_callback(binary_callback, &codec, data, length, length) == MQTT_RESULT_DONE);
    REQUIRE(context.type == CONTEXT_TYPE_BINARY);
    REQUIRE(context.result.binary.length == length);
    REQUIRE(context.result.binary.data == data);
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
  codec_context context;
  context_init(&context);
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("emits the value") {
    mqtt_int2 length = 6;
    mqtt_byte data[6] = { 'h', 'e', 'l', 'l', 'o' };
    REQUIRE(mqtt_utf8_string_callback(utf8_string_callback, &codec, data, length, length) == MQTT_RESULT_DONE);
    REQUIRE(context.type == CONTEXT_TYPE_UTF8_STRING);
    REQUIRE(context.result.utf8_string.length == length);
    REQUIRE(context.result.utf8_string.data == data);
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
  codec_context context;
  context_init(&context);
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("emits the codec only") {
    REQUIRE(mqtt_callback(callback, &codec) == MQTT_RESULT_DONE);
    REQUIRE(context.type == CONTEXT_TYPE_NONE);
    REQUIRE(context.result.codec == &codec);
  }

  SECTION("handles callbacks that do not exist") {
    REQUIRE(mqtt_callback(nullptr, &codec) == MQTT_RESULT_DONE);
  }

  SECTION("aborts with an error if the callback returns an error") {
    REQUIRE(mqtt_callback(error_callback, &codec) == MQTT_RESULT_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}