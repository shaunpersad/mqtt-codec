#include "../../_catch/catch.hpp"
#include "../../../src/types/int2/mqtt_int2_decode.h"

TEST_CASE( "mqtt_int2_decode", "[types][int2][decode]" ) {

    mqtt_byte byte = 0;
    mqtt_int2 value = 0;
    uint8_t length = 0;
    SECTION("parses an int2 to its minimum") {
        byte = 0;
        REQUIRE(mqtt_int2_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_int2_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 0);
    }

    SECTION("parses an int2 to its limit") {
        byte = 255;
        REQUIRE(mqtt_int2_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_int2_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 65535);
    }

    SECTION("parses multiple int2s in sequence") {
        byte = 0;
        REQUIRE(mqtt_int2_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_int2_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 0);
        byte = 255;
        REQUIRE(mqtt_int2_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_int2_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 65535);
    }
}