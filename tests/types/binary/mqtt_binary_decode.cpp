#include "../../_catch/catch.hpp"
#include "../../../src/types/binary/mqtt_binary_decode.h"

TEST_CASE( "mqtt_binary_decode", "[types][binary][decode]" ) {

    mqtt_byte byte = 0;
    mqtt_int2 total_size = 0;
    uint8_t total_size_length = 0;
    mqtt_int2 length = 0;
    SECTION("parses binary correctly") {
        byte = 0;
        REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_IGNORE);
        byte = 2;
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
        byte = 1;
        REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(total_size == 1);
        REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_DONE);
    }

    SECTION("parses multiple binary in sequence") {
        byte = 0;
        REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_IGNORE);
        byte = 2;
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
        byte = 1;
        REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_IGNORE);
        REQUIRE(total_size == 1);
        REQUIRE(mqtt_binary_decode(byte, &total_size, &total_size_length, &length) == MQTT_RESULT_DONE);
    }
}