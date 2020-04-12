#include "../../../src/packets/connect/mqtt_connect_decode.h"
#include "../../_catch/catch.hpp"

TEST_CASE("mqtt_connect_decode_protocol_name", "[unit][packets][connect][decode][protocol_name]") {

  SECTION("succeeds for the MQTT protocol") {

  }

  SECTION("fails for all other protocols") {

  }

}

TEST_CASE("mqtt_connect_decode_protocol_version", "[unit][packets][connect][decode][protocol_version]") {

  SECTION("succeeds for versions 5 and 4") {

  }

  SECTION("fails for all other versions") {

  }

}

TEST_CASE("mqtt_connect_decode_flags", "[unit][packets][connect][decode][flags]") {

  SECTION("correctly parses flags") {

  }

  SECTION("fails if the reserved flag is set") {

  }

}

TEST_CASE("mqtt_connect_decode_keep_alive", "[unit][packets][connect][decode][keep_alive]") {

  SECTION("correctly parses keep alive and calls the on_connect_begin callback if set") {

  }

  SECTION("moves on to decode the properties length if mqtt 5") {

  }

  SECTION("moves on to decode the client id if mqtt 4") {

  }

}