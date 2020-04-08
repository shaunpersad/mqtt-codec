#include "../../../src/types/utf8_string/mqtt_utf8_string_decode.h"
#include "../../_catch/catch.hpp"

// some good examples here: https://www.cl.cam.ac.uk/~mgk25/ucs/examples/UTF-8-test.txt
TEST_CASE("mqtt_utf8_string_decode", "[unit][types][utf8_string][decode]") {

  mqtt_byte byte = 0;
  mqtt_int2 total_size = 0;
  uint8_t total_size_length = 0;
  mqtt_int2 length = 0;
  uint32_t utf8_state = 0;
  uint32_t utf8_code_point = 0;

  mqtt_byte dollar_sign_bytes[1] = {36}; // $
  uint32_t dollar_sign_code_point = 36;
  mqtt_byte cent_sign_bytes[2] = {194, 162}; // ¢
  uint32_t cent_sign_code_point = 162;
  mqtt_byte euro_sign_bytes[3] = {226, 130, 172}; // €
  uint32_t euro_sign_code_point = 8364;
  mqtt_byte hwair_bytes[4] = {240, 144, 141, 136}; // 𐍈
  uint32_t hwair_code_point = 66376;

  SECTION("parses 1-byte utf8") {
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 1;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = dollar_sign_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_DONE);
    REQUIRE(utf8_code_point == dollar_sign_code_point);
  }

  SECTION("parses 2-byte utf8") {
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 2;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = cent_sign_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = cent_sign_bytes[1];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_DONE);
    REQUIRE(utf8_code_point == cent_sign_code_point);
  }

  SECTION("parses 3-byte utf8") {
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 3;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = euro_sign_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = euro_sign_bytes[1];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = euro_sign_bytes[2];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_DONE);
    REQUIRE(utf8_code_point == euro_sign_code_point);
  }

  SECTION("parses 4-byte utf8") {
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 4;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = hwair_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = hwair_bytes[1];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = hwair_bytes[2];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = hwair_bytes[3];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_DONE);
    REQUIRE(utf8_code_point == hwair_code_point);
  }

  SECTION("properly handles zero-length utf8") {
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_DONE);
  }

  SECTION("parses multiple utf8 characters in sequence") {
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 1;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = dollar_sign_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_DONE);
    REQUIRE(utf8_code_point == dollar_sign_code_point);
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 2;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = cent_sign_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = cent_sign_bytes[1];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_DONE);
    REQUIRE(utf8_code_point == cent_sign_code_point);
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 3;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = euro_sign_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = euro_sign_bytes[1];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = euro_sign_bytes[2];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_DONE);
    REQUIRE(utf8_code_point == euro_sign_code_point);
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 4;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = hwair_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = hwair_bytes[1];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = hwair_bytes[2];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = hwair_bytes[3];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_DONE);
    REQUIRE(utf8_code_point == hwair_code_point);
  }

  SECTION("parses multi-character utf8") {
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 10;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = dollar_sign_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_CONTINUE);
    REQUIRE(utf8_code_point == dollar_sign_code_point);
    byte = cent_sign_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = cent_sign_bytes[1];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_CONTINUE);
    REQUIRE(utf8_code_point == cent_sign_code_point);
    byte = euro_sign_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = euro_sign_bytes[1];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = euro_sign_bytes[2];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_CONTINUE);
    REQUIRE(utf8_code_point == euro_sign_code_point);
    byte = hwair_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = hwair_bytes[1];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = hwair_bytes[2];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = hwair_bytes[3];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_DONE);
    REQUIRE(utf8_code_point == hwair_code_point);
  }

  SECTION("Handles unexpected continuation bytes") {
    for (mqtt_byte bad_byte = 128; bad_byte <= 191; bad_byte++) {
      total_size = 0;
      total_size_length = 0;
      length = 0;
      utf8_state = 0;
      utf8_code_point = 0;
      byte = 0;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      byte = 1;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      REQUIRE(mqtt_utf8_string_decode(bad_byte, &total_size, &total_size_length, &length, &utf8_state,
                                      &utf8_code_point) == MQTT_RESULT_ERROR);
    }
  }

  SECTION("Handles unexpected continuation byte after a valid character") {
    for (mqtt_byte bad_byte = 128; bad_byte <= 191; bad_byte++) {
      total_size = 0;
      total_size_length = 0;
      length = 0;
      utf8_state = 0;
      utf8_code_point = 0;
      byte = 0;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      byte = 2;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      byte = 'a';
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_CONTINUE);
      REQUIRE(mqtt_utf8_string_decode(bad_byte, &total_size, &total_size_length, &length, &utf8_state,
                                      &utf8_code_point) == MQTT_RESULT_ERROR);
    }
  }

  SECTION("Handles missing continuation bytes for 2-byte characters before an ascii") {
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 2;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = cent_sign_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 'a';
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_ERROR);
  }

  SECTION("Handles missing continuation bytes for 3-byte characters before an ascii") {
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 3;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = hwair_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = hwair_bytes[1];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 'a';
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_ERROR);
  }

  SECTION("Handles missing continuation bytes for 2-byte characters before a multi-byte character") {
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 2;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = cent_sign_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = cent_sign_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_ERROR);
  }

  SECTION("Handles missing continuation bytes for 3-byte characters before a multi-byte character") {
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 3;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = hwair_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = hwair_bytes[1];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = cent_sign_bytes[0];
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_ERROR);
  }

  SECTION("Handles impossible 5-byte characters") {
    for (mqtt_byte bad_byte = 248; bad_byte <= 251; bad_byte++) {
      total_size = 0;
      total_size_length = 0;
      length = 0;
      utf8_state = 0;
      utf8_code_point = 0;
      byte = 0;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      byte = 1;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      REQUIRE(mqtt_utf8_string_decode(bad_byte, &total_size, &total_size_length, &length, &utf8_state,
                                      &utf8_code_point) == MQTT_RESULT_ERROR);
    }
  }

  SECTION("Handles overlong 2-byte characters") {
    for (mqtt_byte bad_byte = 192; bad_byte <= 193; bad_byte++) {
      total_size = 0;
      total_size_length = 0;
      length = 0;
      utf8_state = 0;
      utf8_code_point = 0;
      byte = 0;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      byte = 2;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      REQUIRE(mqtt_utf8_string_decode(bad_byte, &total_size, &total_size_length, &length, &utf8_state,
                                      &utf8_code_point) == MQTT_RESULT_ERROR);
    }
  }

  SECTION("Handles overlong  3-byte characters") {
    for (mqtt_byte bad_byte = 128; bad_byte <= 159; bad_byte++) {
      total_size = 0;
      total_size_length = 0;
      length = 0;
      utf8_state = 0;
      utf8_code_point = 0;
      byte = 0;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      byte = 3;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      byte = 224;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      REQUIRE(mqtt_utf8_string_decode(bad_byte, &total_size, &total_size_length, &length, &utf8_state,
                                      &utf8_code_point) == MQTT_RESULT_ERROR);
    }
  }

  SECTION("Handles overlong  4-byte characters") {
    for (mqtt_byte bad_byte = 128; bad_byte <= 143; bad_byte++) {
      total_size = 0;
      total_size_length = 0;
      length = 0;
      utf8_state = 0;
      utf8_code_point = 0;
      byte = 0;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      byte = 4;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      byte = 240;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      REQUIRE(mqtt_utf8_string_decode(bad_byte, &total_size, &total_size_length, &length, &utf8_state,
                                      &utf8_code_point) == MQTT_RESULT_ERROR);
    }
  }

  SECTION("Spec: The character data MUST NOT include encodings of code points between U+D800 and "
          "U+DFFF") {
    for (mqtt_byte second_byte = 160; second_byte <= 191; second_byte++) {
      total_size = 0;
      total_size_length = 0;
      length = 0;
      utf8_state = 0;
      utf8_code_point = 0;
      byte = 0;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      byte = 3;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      byte = 237;
      REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
              MQTT_RESULT_IGNORE);
      REQUIRE(mqtt_utf8_string_decode(second_byte, &total_size, &total_size_length, &length, &utf8_state,
                                      &utf8_code_point) == MQTT_RESULT_ERROR);
    }
  }

  SECTION("Spec: A UTF-8 Encoded String MUST NOT include an encoding of the null character U+0000") {
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 1;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_ERROR);
  }

  SECTION("Spec: A UTF-8 encoded sequence 0xEF 0xBB 0xBF is always interpreted as U+FEFF (\"ZERO "
          "WIDTH NO-BREAK SPACE\") wherever it appears in a string and MUST NOT be skipped over or "
          "stripped off by a packet receiver") {
    byte = 0;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 3;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 239;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 187;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_IGNORE);
    byte = 191;
    REQUIRE(mqtt_utf8_string_decode(byte, &total_size, &total_size_length, &length, &utf8_state, &utf8_code_point) ==
            MQTT_RESULT_DONE);
    REQUIRE(utf8_code_point == 65279);
  }

  /**
   * Won't implement this for now
   */
  //    SECTION("Spec: The data SHOULD NOT include the Disallowed Unicode code points") {
  //
  //    }
}