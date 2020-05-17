#include "../../../src/types/intv/mqtt_intv_decode.h"

#include "../../_catch/catch.hpp"

TEST_CASE("mqtt_intv_decode", "[unit][types][intv][decode]") {

  mqtt_byte byte = 0;
  mqtt_intv value = 0;
  uint8_t length = 0;

  SECTION("parses a 1-byte intv from its minimum to its limit") {
    auto [byte1, result] = GENERATE(table<mqtt_byte, mqtt_intv>({
        { 0x0, 0x0 },    // min
        { 0x7F, 0x7F } // max
    }));
    REQUIRE(mqtt_intv_decode(byte1, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == result);
  }

  SECTION("parses a 2-byte intv from its minimum to its limit") {
    auto [byte1, byte2, result] = GENERATE(table<mqtt_byte, mqtt_byte, mqtt_intv>({
        { 0x80, 0x01, 0x80 }, // min
        { 0xFF, 0x7F, 16383 } // max
    }));
    REQUIRE(mqtt_intv_decode(byte1, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_intv_decode(byte2, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == result);
  }

  SECTION("parses a 3-byte intv from its minimum to its limit") {
    auto [byte1, byte2, byte3, result] = GENERATE(table<mqtt_byte, mqtt_byte, mqtt_byte, mqtt_intv>({
        { 0x80, 0x80, 0x01, 16384 },  // min
        { 0xFF, 0xFF, 0x7F, 2097151 } // max
    }));
    REQUIRE(mqtt_intv_decode(byte1, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_intv_decode(byte2, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_intv_decode(byte3, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == result);
  }

  SECTION("parses a 4-byte intv from its minimum to its limit") {
    auto [byte1, byte2, byte3, byte4, result] = GENERATE(table<mqtt_byte, mqtt_byte, mqtt_byte, mqtt_byte, mqtt_intv>({
        { 0x80, 0x80, 0x80, 0x01, 2097152 },      // min
        { 0xFF, 0xFF, 0xFF, 0x7F, MQTT_MAX_INTV } // max
    }));
    REQUIRE(mqtt_intv_decode(byte1, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_intv_decode(byte2, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_intv_decode(byte3, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_intv_decode(byte4, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == result);
  }

  SECTION("parses multiple intvs in sequence") {
    byte = 0;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == 0);
    byte = 0x7F;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == 0x7F);
    byte = 0x80;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    byte = 1;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == 0x80);
    byte = 0xFF;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    byte = 0x7F;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == 16383);
    byte = 0x80;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    byte = 1;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == 16384);
    byte = 0xFF;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    byte = 0x7F;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == 2097151);
    byte = 0x80;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    byte = 1u;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == 2097152);
    byte = 0xFF;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    byte = 0x7F;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == MQTT_MAX_INTV);
    byte = 0x7F;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == 0x7F);
  }

  SECTION("Spec: The maximum number of bytes in the Variable Byte Integer field is four") {
    byte = 0xFF;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_ERROR);
  }

  SECTION("Spec: The encoded value MUST use the minimum number of bytes necessary to represent the value [MQTT-1.5.5-1]") {
    byte = 0x81;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    byte = 0;
    REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_ERROR);
  }
}