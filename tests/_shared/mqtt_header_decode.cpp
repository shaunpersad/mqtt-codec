#include "../_catch/catch.hpp"

TEST_CASE("mqtt_header_decode_first_byte", "[unit][_shared][header][decode]") {

  SECTION("parses the packet type correctly and moves on to the remaining length") {

  }

  SECTION("aborts with an error if the packet type is not recognized") {

  }

  SECTION("recognizes publish flags correctly") {

  }

  SECTION("Spec: Where a flag bit is marked as \"Reserved\", it is reserved for future use and MUST be set to the value listed") {

  }
}

TEST_CASE("mqtt_header_decode_remaining_length", "[unit][_shared][header][decode]") {

  SECTION("parses the remaining length correctly and moves on to the proper state") {

  }

  SECTION("aborts with an error if there was an error parsing the number") {

  }

}