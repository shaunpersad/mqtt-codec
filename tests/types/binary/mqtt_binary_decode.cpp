#include "../../../src/types/binary/mqtt_binary_decode.h"

#include "../../../src/mqtt_codec.h"
#include "../../_catch/catch.hpp"
#include "../../_helpers/spy.h"

TEST_CASE("mqtt_binary_decode", "[unit][types][binary][decode]") {

  mqtt_byte byte = 0;
  mqtt_int2 total_size = 0;
  uint8_t total_size_length = 0;
  mqtt_int2 length = 0;
  SECTION("parses binary correctly") {
    byte = 0;
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_IGNORE);
    byte = 0x2;
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(total_size == 2);
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_CONTINUE);
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_DONE);
  }

  SECTION("properly handles zero-length binary") {
    byte = 0;
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_IGNORE);
    byte = 0;
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_DONE);
    REQUIRE(total_size == 0);
  }

  SECTION("properly handles 1-length binary") {
    byte = 0;
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_IGNORE);
    byte = 0x1;
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(total_size == 1);
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_DONE);
  }

  SECTION("parses multiple binary in sequence") {
    byte = 0;
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_IGNORE);
    byte = 0x2;
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(total_size == 2);
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_CONTINUE);
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_DONE);
    byte = 0;
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_IGNORE);
    byte = 0;
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_DONE);
    REQUIRE(total_size == 0);
    byte = 0;
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_IGNORE);
    byte = 0x1;
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(total_size == 1);
    REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_DONE);
  }
}

TEST_CASE("mqtt_binary_emit", "[unit][types][binary][emit]") {

  mqtt_codec codec;
  mqtt_codec_settings settings;
  spy_context context;
  spy_context_init(&context);
  mqtt_codec_settings_init(&settings);
  mqtt_codec_init(&codec, &settings, &context);
  mqtt_byte binary_length[2] = { 0, 0x7 };
  mqtt_byte binary_data[7] = { 'a', 'b', 'c', 'd', 'e', 'f', 'g' };
  mqtt_byte byte;
  mqtt_result result;

  context.times_called = 0;

  SECTION("emits binary that is the exact size as the buffer") {
    codec.decoder.data = binary_length;
    codec.decoder.data_length = 2;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_binary_emit(&codec, byte, spy_binary_callback);
      REQUIRE(result == MQTT_RESULT_IGNORE);
    }
    codec.decoder.data = binary_data;
    codec.decoder.data_length = 7;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_binary_emit(&codec, byte, spy_binary_callback);
      REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
    }
    for (size_t index = 0; index < codec.decoder.data_length; index++) {
      REQUIRE(context.value.binary.data[index] == codec.decoder.data[index]);
    }
    REQUIRE(result == MQTT_RESULT_DONE);
    REQUIRE(context.value.binary.length == codec.decoder.data_length);
    REQUIRE(context.times_called == 1);
  }

  SECTION("emits binary that is less than the size of the buffer") {
    binary_length[1] = 0x5;
    codec.decoder.data = binary_length;
    codec.decoder.data_length = 2;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_binary_emit(&codec, byte, spy_binary_callback);
      REQUIRE(result == MQTT_RESULT_IGNORE);
    }
    codec.decoder.data = binary_data;
    codec.decoder.data_length = 7;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length - 2; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_binary_emit(&codec, byte, spy_binary_callback);
      REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
    }
    REQUIRE(result == MQTT_RESULT_DONE);
    for (size_t index = 0; index < codec.decoder.data_length - 2; index++) {
      REQUIRE(context.value.binary.data[index] == codec.decoder.data[index]);
    }
    REQUIRE(context.value.binary.length == codec.decoder.data_length - 2);
    REQUIRE(context.times_called == 1);
  }

  SECTION("emits binary that is the exact size as two buffers") {
    codec.decoder.data = binary_length;
    codec.decoder.data_length = 2;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_binary_emit(&codec, byte, spy_binary_callback);
      REQUIRE(result == MQTT_RESULT_IGNORE);
    }
    codec.decoder.data = binary_data;
    codec.decoder.data_length = 4;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < 4; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_binary_emit(&codec, byte, spy_binary_callback);
      REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
    }
    REQUIRE(result == MQTT_RESULT_CONTINUE);
    for (size_t index = 0; index < 4; index++) {
      REQUIRE(context.value.binary.data[index] == codec.decoder.data[index]);
    }
    REQUIRE(context.value.binary.length == 4);
    REQUIRE(context.times_called == 1);

    codec.decoder.data = &binary_data[4];
    codec.decoder.data_length = 3;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < 3; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_binary_emit(&codec, byte, spy_binary_callback);
      REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
    }
    REQUIRE(result == MQTT_RESULT_DONE);
    for (size_t index = 0; index < 3; index++) {
      REQUIRE(context.value.binary.data[index] == codec.decoder.data[index]);
    }
    REQUIRE(context.value.binary.length == 3);
    REQUIRE(context.times_called == 2);
  }

  SECTION("emits binary that is less than the size of two buffers") {
    binary_length[1] = 0x6;
    codec.decoder.data = binary_length;
    codec.decoder.data_length = 2;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_binary_emit(&codec, byte, spy_binary_callback);
      REQUIRE(result == MQTT_RESULT_IGNORE);
    }
    codec.decoder.data = binary_data;
    codec.decoder.data_length = 4;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < 4; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_binary_emit(&codec, byte, spy_binary_callback);
      REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
    }
    REQUIRE(result == MQTT_RESULT_CONTINUE);
    for (size_t index = 0; index < 4; index++) {
      REQUIRE(context.value.binary.data[index] == codec.decoder.data[index]);
    }
    REQUIRE(context.value.binary.length == 4);
    REQUIRE(context.times_called == 1);

    codec.decoder.data = &binary_data[4];
    codec.decoder.data_length = 3;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < 2; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_binary_emit(&codec, byte, spy_binary_callback);
      REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
    }
    REQUIRE(result == MQTT_RESULT_DONE);
    for (size_t index = 0; index < 2; index++) {
      REQUIRE(context.value.binary.data[index] == codec.decoder.data[index]);
    }
    REQUIRE(context.value.binary.length == 2);
    REQUIRE(context.times_called == 2);
  }

  SECTION("handles 0-length binary without error") {
    binary_length[1] = 0;
    codec.decoder.data = binary_length;
    codec.decoder.data_length = 2;
    result = mqtt_binary_emit(&codec, 0, spy_binary_callback);
    REQUIRE(result == MQTT_RESULT_IGNORE);
    result = mqtt_binary_emit(&codec, 0, spy_binary_callback);
    REQUIRE(result == MQTT_RESULT_DONE);
    REQUIRE(context.times_called == 0);
  }

  SECTION("emits 1-length binary") {
    binary_length[1] = 0x1;
    codec.decoder.data = binary_length;
    codec.decoder.data_length = 2;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_binary_emit(&codec, byte, spy_binary_callback);
      REQUIRE(result == MQTT_RESULT_IGNORE);
    }
    codec.decoder.data = binary_data;
    codec.decoder.data_length = 7;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < 1; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_binary_emit(&codec, byte, spy_binary_callback);
      REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
    }
    REQUIRE(result == MQTT_RESULT_DONE);
    for (size_t index = 0; index < 1; index++) {
      REQUIRE(context.value.binary.data[index] == codec.decoder.data[index]);
    }
    REQUIRE(context.value.binary.length == 1);
    REQUIRE(context.times_called == 1);
  }

  SECTION("emits consecutive binary") {
    codec.decoder.data = binary_length;
    codec.decoder.data_length = 2;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_binary_emit(&codec, byte, spy_binary_callback);
      REQUIRE(result == MQTT_RESULT_IGNORE);
    }
    codec.decoder.data = binary_data;
    codec.decoder.data_length = 7;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_binary_emit(&codec, byte, spy_binary_callback);
      REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
    }
    for (size_t index = 0; index < codec.decoder.data_length; index++) {
      REQUIRE(context.value.binary.data[index] == codec.decoder.data[index]);
    }
    REQUIRE(result == MQTT_RESULT_DONE);

    REQUIRE(context.value.binary.length == codec.decoder.data_length);
    REQUIRE(context.times_called == 1);
    codec.decoder.data = binary_length;
    codec.decoder.data_length = 2;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_binary_emit(&codec, byte, spy_binary_callback);
      REQUIRE(result == MQTT_RESULT_IGNORE);
    }
    codec.decoder.data = binary_data;
    codec.decoder.data_length = 7;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_binary_emit(&codec, byte, spy_binary_callback);
      REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
    }
    for (size_t index = 0; index < codec.decoder.data_length; index++) {
      REQUIRE(context.value.binary.data[index] == codec.decoder.data[index]);
    }
    REQUIRE(result == MQTT_RESULT_DONE);
    REQUIRE(context.value.binary.length == codec.decoder.data_length);
    REQUIRE(context.times_called == 2);
  }
}