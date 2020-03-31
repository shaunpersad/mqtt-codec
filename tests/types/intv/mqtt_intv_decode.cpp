#define CATCH_CONFIG_MAIN
#include "../../_catch/catch.hpp"
#include "../../../src/types/intv/mqtt_intv_decode.h"

TEST_CASE( "mqtt_intv_decode", "[types][intv][decode]" ) {

    mqtt_byte byte = 0;
    mqtt_intv value = 0;
    uint8_t length = 0;
    SECTION("parses a 1-byte intv to its minimum") {
        byte = 0;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 0);
    }

    SECTION("parses a 1-byte intv to its limit") {
        byte = 127;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 127);
    }
    SECTION("parses a 2-byte intv to its minimum") {
        byte = 128;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        byte = 1;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 128);
    }
    SECTION("parses a 2-byte intv to its limit") {
        byte = 255;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        byte = 127;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 16383);
    }
    SECTION("parses a 3-byte intv to its minimum") {
        byte = 128;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        byte = 1;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 16384);
    }
    SECTION("parses a 3-byte intv to its limit") {
        byte = 255;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        byte = 127;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 2097151);
    }
    SECTION("parses a 4-byte intv to its minimum") {
        byte = 128;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        byte = 1;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 2097152);
    }
    SECTION("parses a 4-byte intv to its limit") {
        byte = 255;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        byte = 127;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 268435455);
    }

    SECTION("parses multiple intvs in sequence") {
        byte = 0;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 0);
        byte = 127;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 127);
        byte = 128;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        byte = 1;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 128);
        byte = 255;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        byte = 127;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 16383);
        byte = 128;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        byte = 1;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 16384);
        byte = 255;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        byte = 127;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 2097151);
        byte = 128;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        byte = 1u;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 2097152);
        byte = 255;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        byte = 127;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 268435455);
        byte = 127;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_DONE);
        REQUIRE(value == 127);
    }

    SECTION("Spec: The maximum number of bytes in the Variable Byte Integer field is four") {
        byte = 255;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_ERROR);
    }
    SECTION("Spec: The encoded value MUST use the minimum number of bytes necessary to represent the value") {
        byte = 129;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_IGNORE);
        byte = 0;
        REQUIRE(mqtt_intv_decode(byte, &value, &length) == MQTT_RESULT_ERROR);
    }
}