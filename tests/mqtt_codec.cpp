#include "_catch/catch.hpp"

TEST_CASE("mqtt_codec_settings_init", "[unit][api][settings][init]") {

}

TEST_CASE("mqtt_codec_init", "[unit][api][codec][init]") {

}

TEST_CASE("mqtt_codec_decode", "[unit][api][codec][decode]") {

}

SCENARIO("decoding", "[integration][api][codec][decode]") {
  GIVEN("an arbitrary packet") {
    WHEN("an error is encountered") {
      THEN("parsing is aborted immediately with that error") {

      }
    }
    WHEN("the packet is greater than the max packet size setting") {
      THEN("parsing is aborted with an error") {

      }
    }
  }

  GIVEN("an mqtt 5 non-connect packet") {
    WHEN("the packet is greater than the negotiated max packet size") {
      THEN("parsing is aborted with an error") {

      }
    }
  }
}