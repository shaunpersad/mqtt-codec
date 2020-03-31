#include "../../_catch/catch.hpp"
#include "../../../src/types/int4/mqtt_int4_decode.h"

TEST_CASE( "mqtt_int4_decode", "[types][int4][decode]" ) {

    mqtt_byte byte = 0;
    mqtt_int4 value = 0;
    uint8_t length = 0;
    SECTION("parses a int4 to its minimum") {
        byte = 0;
        REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 0);
    }

    SECTION("parses a int4 to its limit") {
        byte = 255;
        REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 4294967295);
    }

    SECTION("parses multiple int4s in sequence") {
        byte = 0;
        REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 0);
        byte = 255;
        REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_int4_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 4294967295);
    }
}