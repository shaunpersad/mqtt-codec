#include "../../../src/types/int2/mqtt_int2_decode.h"

#include "../../_catch/catch.hpp"

TEST_CASE("mqtt_int2_decode", "[unit][types][int2][decode]") {

  mqtt_byte byte = 0;
  mqtt_int2 value = 0;
  uint8_t length = 0;

  SECTION("parses an int2 from its minimum to its limit") {
    auto [byte1, byte2, result] = GENERATE(table<mqtt_byte, mqtt_byte, mqtt_intv>({
        { 0, 0, 0 },                  // min
        { 0xFF, 0xFF, MQTT_MAX_INT2 } // max
    }));
    REQUIRE(mqtt_int2_decode(byte1, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_int2_decode(byte2, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == result);
  }

  SECTION("parses multiple int2s in sequence") {
    byte = 0;
    REQUIRE(mqtt_int2_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_int2_decode(byte, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == 0);
    byte = 0xFF;
    REQUIRE(mqtt_int2_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
    REQUIRE(mqtt_int2_decode(byte, &value, &length) == MQTT_RESULT_DONE);
    REQUIRE(value == MQTT_MAX_INT2);
  }
}