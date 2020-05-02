#include "../../src/_shared/mqtt_properties_emit.h"
#include "../../src/mqtt_codec.h"
#include "../_catch/catch.hpp"

TEST_CASE("mqtt_properties_emit", "[unit][shared][properties][emit]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, nullptr);
  codec.protocol_version = 5;

  SECTION("emits all properties") {

  }

  SECTION("handles callbacks that do not exist") {

  }

  SECTION("resets its state between groups of properties") {

  }

  SECTION("aborts with an error if a property is not allowed") {

  }

  SECTION("aborts with an error if a property is invalid") {

  }

  SECTION("aborts with an error if the reported property length is smaller than the actual properties") {

  }

  SECTION("aborts with an error if the reported property length is larger than the actual properties") {

  }

  SECTION("aborts with an error if any emitters return an error") {

  }

}