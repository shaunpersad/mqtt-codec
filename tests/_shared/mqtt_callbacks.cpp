#include "../../src/_shared/mqtt_callbacks.h"

#include "../../src/mqtt_codec.h"
#include "../_catch/catch.hpp"
#include "../_helpers/spy.h"

TEST_CASE("mqtt_byte_callback", "[unit][shared][byte][callback]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  spy_context context;
  spy_context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);
  mqtt_byte value = GENERATE(take(1, random(0, MQTT_MAX_BYTE)));

  SECTION("emits the value") {
    REQUIRE(mqtt_byte_callback(spy_byte_any_callback, &codec, value) == MQTT_RESULT_DONE);
    REQUIRE(context.times_called == 1);
    REQUIRE(context.value_type == SPY_VALUE_TYPE_BYTE_ANY);
    REQUIRE(context.value.byte == value);
  }

  SECTION("handles callbacks that do not exist") {
    REQUIRE(mqtt_byte_callback(nullptr, &codec, value) == MQTT_RESULT_DONE);
  }

  SECTION("aborts with an error if the callback returns an error") {
    REQUIRE(mqtt_byte_callback(spy_byte_error_callback, &codec, value) == MQTT_RESULT_ERROR);
    REQUIRE(context.times_called == 1);
    REQUIRE(context.value_type == SPY_VALUE_TYPE_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}

TEST_CASE("mqtt_int2_callback", "[unit][shared][int2][callback]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  spy_context context;
  spy_context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);
  mqtt_int2 value = GENERATE(take(1, random(0, MQTT_MAX_INT2)));

  SECTION("emits the value") {
    REQUIRE(mqtt_int2_callback(spy_int2_any_callback, &codec, value) == MQTT_RESULT_DONE);
    REQUIRE(context.times_called == 1);
    REQUIRE(context.value_type == SPY_VALUE_TYPE_INT2_ANY);
    REQUIRE(context.value.int2 == value);
  }

  SECTION("handles callbacks that do not exist") {
    REQUIRE(mqtt_int2_callback(nullptr, &codec, value) == MQTT_RESULT_DONE);
  }

  SECTION("aborts with an error if the callback returns an error") {
    REQUIRE(mqtt_int2_callback(spy_int2_error_callback, &codec, value) == MQTT_RESULT_ERROR);
    REQUIRE(context.times_called == 1);
    REQUIRE(context.value_type == SPY_VALUE_TYPE_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}

TEST_CASE("mqtt_int4_callback", "[unit][shared][int4][callback]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  spy_context context;
  spy_context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);
  mqtt_int4 value = GENERATE(take(1, random((mqtt_int4)0, (mqtt_int4)MQTT_MAX_INT4)));

  SECTION("emits the value") {
    REQUIRE(mqtt_int4_callback(spy_int4_any_callback, &codec, value) == MQTT_RESULT_DONE);
    REQUIRE(context.value_type == SPY_VALUE_TYPE_INT4_ANY);
    REQUIRE(context.value.int4 == value);
  }

  SECTION("handles callbacks that do not exist") {
    REQUIRE(mqtt_int4_callback(nullptr, &codec, value) == MQTT_RESULT_DONE);
  }

  SECTION("aborts with an error if the callback returns an error") {
    REQUIRE(mqtt_int4_callback(spy_int4_error_callback, &codec, value) == MQTT_RESULT_ERROR);
    REQUIRE(context.times_called == 1);
    REQUIRE(context.value_type == SPY_VALUE_TYPE_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}

TEST_CASE("mqtt_intv_callback", "[unit][shared][intv][callback]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  spy_context context;
  spy_context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);
  mqtt_intv value = GENERATE(take(1, random((mqtt_intv)0, (mqtt_intv)MQTT_MAX_INTV)));

  SECTION("emits the value") {
    REQUIRE(mqtt_intv_callback(spy_intv_any_callback, &codec, value) == MQTT_RESULT_DONE);
    REQUIRE(context.value_type == SPY_VALUE_TYPE_INTV_ANY);
    REQUIRE(context.value.intv == value);
  }

  SECTION("handles callbacks that do not exist") {
    REQUIRE(mqtt_intv_callback(nullptr, &codec, value) == MQTT_RESULT_DONE);
  }

  SECTION("aborts with an error if the callback returns an error") {
    REQUIRE(mqtt_intv_callback(spy_intv_error_callback, &codec, value) == MQTT_RESULT_ERROR);
    REQUIRE(context.times_called == 1);
    REQUIRE(context.value_type == SPY_VALUE_TYPE_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}

TEST_CASE("mqtt_binary_callback", "[unit][shared][binary][callback]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  spy_context context;
  spy_context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);
  mqtt_int2 length = 6;
  mqtt_byte data[6] = { 'h', 'e', 'l', 'l', 'o' };

  SECTION("emits the value") {
    REQUIRE(mqtt_binary_callback(spy_binary_callback, &codec, data, length, length) == MQTT_RESULT_DONE);
    REQUIRE(context.value_type == SPY_VALUE_TYPE_BINARY);
    REQUIRE(context.value.binary.length == length);
    REQUIRE(context.value.binary.data == data);
  }

  SECTION("handles callbacks that do not exist") {
    REQUIRE(mqtt_binary_callback(nullptr, &codec, data, length, length) == MQTT_RESULT_DONE);
  }

  SECTION("aborts with an error if the callback returns an error") {
    REQUIRE(mqtt_binary_callback(spy_binary_error_callback, &codec, data, length, length) == MQTT_RESULT_ERROR);
    REQUIRE(context.times_called == 1);
    REQUIRE(context.value_type == SPY_VALUE_TYPE_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}

TEST_CASE("mqtt_utf8_string_callback", "[unit][shared][utf8_string][callback]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  spy_context context;
  spy_context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);
  mqtt_int2 length = 6;
  mqtt_byte data[6] = { 'h', 'e', 'l', 'l', 'o' };

  SECTION("emits the value") {
    REQUIRE(mqtt_utf8_string_callback(spy_utf8_string_any_callback, &codec, data, length, length) == MQTT_RESULT_DONE);
    REQUIRE(context.value_type == SPY_VALUE_TYPE_UTF8_STRING_ANY);
    REQUIRE(context.value.utf8_string.length == length);
    REQUIRE(context.value.utf8_string.data == data);
  }

  SECTION("handles callbacks that do not exist") {
    REQUIRE(mqtt_utf8_string_callback(nullptr, &codec, data, length, length) == MQTT_RESULT_DONE);
  }

  SECTION("aborts with an error if the callback returns an error") {
    REQUIRE(mqtt_utf8_string_callback(spy_utf8_string_error_callback, &codec, data, length, length) == MQTT_RESULT_ERROR);
    REQUIRE(context.times_called == 1);
    REQUIRE(context.value_type == SPY_VALUE_TYPE_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}

TEST_CASE("mqtt_callback", "[unit][shared][callback]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  spy_context context;
  spy_context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("emits the codec only") {
    REQUIRE(mqtt_callback(spy_codec_callback, &codec) == MQTT_RESULT_DONE);
    REQUIRE(context.value_type == SPY_VALUE_TYPE_CODEC);
    REQUIRE(context.value.codec == &codec);
  }

  SECTION("handles callbacks that do not exist") {
    REQUIRE(mqtt_callback(nullptr, &codec) == MQTT_RESULT_DONE);
  }

  SECTION("aborts with an error if the callback returns an error") {
    REQUIRE(mqtt_callback(spy_codec_error_callback, &codec) == MQTT_RESULT_ERROR);
    REQUIRE(context.times_called == 1);
    REQUIRE(context.value_type == SPY_VALUE_TYPE_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}