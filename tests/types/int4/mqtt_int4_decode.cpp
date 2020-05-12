#include "../../../src/types/int4/mqtt_int4_decode.h"

#include "../../_catch/catch.hpp"

TEST_CASE("mqtt_int4_decode", "[unit][types][int4][decode]") {

  mqtt_byte byte = 0;
  mqtt_int4 value = 0;
  uint8_t length = 0;

  SECTION("parses an int4 from its minimum to its limit") {
    auto [byte1, byte2, byte3, byte4, result] = GENERATE(table<mqtt_byte, mqtt_byte, mqtt_byte, mqtt_byte, mqtt_intv>({
        { 0, 0, 0, 0, 0 },                        // min
        { 0xFF, 0xFF, 0xFF, 0xFF, MQTT_MAX_INT4 } // max
    }));
    REQUIRE(mqtt_int4_decode(byte1, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_int4_decode(byte2, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_int4_decode(byte3, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_int4_decode(byte4, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == result);
  }

  SECTION("parses multiple int4s in sequence") {
    byte = 0;
    REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == 0);
    byte = 0xFF;
    REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == MQTT_MAX_INT4);
  }
}