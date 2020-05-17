#include "../../../src/packets/connect/mqtt_connect_decode.h"

#include "../../../src/mqtt_codec.h"
#include "../../_catch/catch.hpp"

TEST_CASE("mqtt_connect_decode_protocol_name", "[unit][packets][connect][decode][protocol_name]") {

  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, nullptr);

  SECTION("succeeds for the MQTT protocol") {
    mqtt_byte bytes[4] = { 'M', 'Q', 'T', 'T' };
    mqtt_byte byte;
    mqtt_result result;

    codec.decoder.data = bytes;
    codec.decoder.data_length = 4;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_protocol_name(&codec, byte);
      if (codec.decoder.data_parsed == 3) {
        REQUIRE(result == MQTT_RESULT_DONE);
        REQUIRE(codec.decoder.state == mqtt_connect_decode_protocol_version);
      } else {
        REQUIRE(result == MQTT_RESULT_IGNORE);
      }
    }
  }

  SECTION("fails for all other protocols") {
    mqtt_byte bytes[4] = { 'M', 'Q', 'T', 'f' };
    mqtt_byte byte;
    mqtt_result result;

    codec.decoder.data = bytes;
    codec.decoder.data_length = 4;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_protocol_name(&codec, byte);
      if (codec.decoder.data_parsed == 3) {
        REQUIRE(result == MQTT_RESULT_ERROR);
        REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION);
      } else {
        REQUIRE(result == MQTT_RESULT_IGNORE);
      }
    }
  }
}

TEST_CASE("mqtt_connect_decode_protocol_version", "[unit][packets][connect][decode][protocol_version]") {

  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, nullptr);

  SECTION("succeeds for versions 5 and 4") {
    mqtt_byte byte = GENERATE(0x5, 0x4);
    REQUIRE(mqtt_connect_decode_protocol_version(&codec, byte) == MQTT_RESULT_DONE);
    REQUIRE(codec.protocol_version == byte);
    REQUIRE(codec.decoder.packet.body.connect.protocol_version == byte);
    REQUIRE(codec.decoder.state == mqtt_connect_decode_flags);
  }

  SECTION("fails for all other versions") {
    mqtt_byte byte = GENERATE(0x1, 0x2, 0x3, 0x6);
    REQUIRE(mqtt_connect_decode_protocol_version(&codec, byte) == MQTT_RESULT_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION);
  }
}

TEST_CASE("mqtt_connect_decode_flags", "[unit][packets][connect][decode][flags]") {

  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, nullptr);

  SECTION("correctly parses flags") {
    mqtt_byte clean = GENERATE(0, 1);
    mqtt_byte will = GENERATE(0, 1);
    mqtt_byte will_qos = GENERATE(0, 1, 2);
    mqtt_byte will_retain = GENERATE(0, 1);
    mqtt_byte password = GENERATE(0, 1);
    mqtt_byte username = GENERATE(0, 1);
    if (will == 0) {
      will_qos = 0;
      will_retain = 0;
    }
    mqtt_byte byte = 0;
    byte |= clean << 1u;
    byte |= will << 2u;
    byte |= will_qos << 3u;
    byte |= will_retain << 5u;
    byte |= password << 6u;
    byte |= username << 7u;
    REQUIRE(mqtt_connect_decode_flags(&codec, byte) == MQTT_RESULT_DONE);
    REQUIRE(codec.decoder.packet.body.connect.flags.clean == clean);
    REQUIRE(codec.decoder.packet.body.connect.flags.will == will);
    REQUIRE(codec.decoder.packet.body.connect.flags.will_qos == will_qos);
    REQUIRE(codec.decoder.packet.body.connect.flags.will_retain == will_retain);
    REQUIRE(codec.decoder.packet.body.connect.flags.password == password);
    REQUIRE(codec.decoder.packet.body.connect.flags.username == username);
    REQUIRE(codec.decoder.state == mqtt_connect_decode_keep_alive);
  }

  SECTION("Spec: If the Will Flag is set to 0, then the Will QoS MUST be set to 0 (0x00) [MQTT-3.1.2-11]") {
    mqtt_byte clean = GENERATE(0, 1);
    mqtt_byte will = 0;
    mqtt_byte will_qos = GENERATE(0, 1, 2);
    mqtt_byte will_retain = 0;
    mqtt_byte password = GENERATE(0, 1);
    mqtt_byte username = GENERATE(0, 1);
    mqtt_byte byte = 0;

    byte |= clean << 1u;
    byte |= will << 2u;
    byte |= will_qos << 3u;
    byte |= will_retain << 5u;
    byte |= password << 6u;
    byte |= username << 7u;

    if (will == 0 && will_qos != 0) {
      REQUIRE(mqtt_connect_decode_flags(&codec, byte) == MQTT_RESULT_ERROR);
    } else {
      REQUIRE(mqtt_connect_decode_flags(&codec, byte) == MQTT_RESULT_DONE);
      REQUIRE(codec.decoder.packet.body.connect.flags.clean == clean);
      REQUIRE(codec.decoder.packet.body.connect.flags.will == will);
      REQUIRE(codec.decoder.packet.body.connect.flags.will_qos == will_qos);
      REQUIRE(codec.decoder.packet.body.connect.flags.will_retain == will_retain);
      REQUIRE(codec.decoder.packet.body.connect.flags.password == password);
      REQUIRE(codec.decoder.packet.body.connect.flags.username == username);
    }
  }

  SECTION("Spec: If the Will Flag is set to 1, the value of Will QoS can be 0 (0x00), 1 (0x01), or 2 (0x02) [MQTT-3.1.2-12]") {
    mqtt_byte clean = GENERATE(0, 1);
    mqtt_byte will = 1;
    mqtt_byte will_qos = GENERATE(0, 1, 2);
    mqtt_byte will_retain = GENERATE(0, 1);
    mqtt_byte password = GENERATE(0, 1);
    mqtt_byte username = GENERATE(0, 1);

    mqtt_byte byte = 0;
    byte |= clean << 1u;
    byte |= will << 2u;
    byte |= will_qos << 3u;
    byte |= will_retain << 5u;
    byte |= password << 6u;
    byte |= username << 7u;

    REQUIRE(mqtt_connect_decode_flags(&codec, byte) == MQTT_RESULT_DONE);
    REQUIRE(codec.decoder.packet.body.connect.flags.clean == clean);
    REQUIRE(codec.decoder.packet.body.connect.flags.will == will);
    REQUIRE(codec.decoder.packet.body.connect.flags.will_qos == will_qos);
    REQUIRE(codec.decoder.packet.body.connect.flags.will_retain == will_retain);
    REQUIRE(codec.decoder.packet.body.connect.flags.password == password);
    REQUIRE(codec.decoder.packet.body.connect.flags.username == username);
  }

  SECTION("Spec: A Will Flag value of 3 (0x03) is a Malformed Packet") {
    mqtt_byte clean = GENERATE(0, 1);
    mqtt_byte will = GENERATE(0, 1);
    mqtt_byte will_qos = 3;
    mqtt_byte will_retain = GENERATE(0, 1);
    mqtt_byte password = GENERATE(0, 1);
    mqtt_byte username = GENERATE(0, 1);

    mqtt_byte byte = 0;
    byte |= clean << 1u;
    byte |= will << 2u;
    byte |= will_qos << 3u;
    byte |= will_retain << 5u;
    byte |= password << 6u;
    byte |= username << 7u;

    REQUIRE(mqtt_connect_decode_flags(&codec, byte) == MQTT_RESULT_ERROR);
  }

  SECTION("Spec: If the Will Flag is set to 0, then Will Retain MUST be set to 0 [MQTT-3.1.2-13]") {
    mqtt_byte clean = GENERATE(0, 1);
    mqtt_byte will = 0;
    mqtt_byte will_qos = 0;
    mqtt_byte will_retain = GENERATE(0, 1);
    mqtt_byte password = GENERATE(0, 1);
    mqtt_byte username = GENERATE(0, 1);
    mqtt_byte byte = 0;

    byte |= clean << 1u;
    byte |= will << 2u;
    byte |= will_qos << 3u;
    byte |= will_retain << 5u;
    byte |= password << 6u;
    byte |= username << 7u;

    if (will == 0 && will_retain != 0) {
      REQUIRE(mqtt_connect_decode_flags(&codec, byte) == MQTT_RESULT_ERROR);
    } else {
      REQUIRE(mqtt_connect_decode_flags(&codec, byte) == MQTT_RESULT_DONE);
      REQUIRE(codec.decoder.packet.body.connect.flags.clean == clean);
      REQUIRE(codec.decoder.packet.body.connect.flags.will == will);
      REQUIRE(codec.decoder.packet.body.connect.flags.will_qos == will_qos);
      REQUIRE(codec.decoder.packet.body.connect.flags.will_retain == will_retain);
      REQUIRE(codec.decoder.packet.body.connect.flags.password == password);
      REQUIRE(codec.decoder.packet.body.connect.flags.username == username);
    }
  }

  SECTION("The Server MUST validate that the reserved flag in the CONNECT packet is set to 0 [MQTT-3.1.2-3]") {
    mqtt_byte clean = GENERATE(0, 1);
    mqtt_byte will = GENERATE(0, 1);
    mqtt_byte will_qos = GENERATE(0, 1, 2);
    mqtt_byte will_retain = GENERATE(0, 1);
    mqtt_byte password = GENERATE(0, 1);
    mqtt_byte username = GENERATE(0, 1);
    mqtt_byte initial = GENERATE(0, 1);
    if (will == 0) {
      will_qos = 0;
      will_retain = 0;
    }
    mqtt_byte byte = initial;
    byte |= clean << 1u;
    byte |= will << 2u;
    byte |= will_qos << 3u;
    byte |= will_retain << 5u;
    byte |= password << 6u;
    byte |= username << 7u;
    if (initial) {
      REQUIRE(mqtt_connect_decode_flags(&codec, byte) == MQTT_RESULT_ERROR);
    } else {
      REQUIRE(mqtt_connect_decode_flags(&codec, byte) == MQTT_RESULT_DONE);
      REQUIRE(codec.decoder.state == mqtt_connect_decode_keep_alive);
    }
  }
}

TEST_CASE("mqtt_connect_decode_keep_alive", "[unit][packets][connect][decode][keep_alive]") {

  SECTION("correctly parses keep alive and calls the on_connect_begin callback if set") {}

  SECTION("moves on to decode the properties length if mqtt 5") {}

  SECTION("moves on to decode the client id if mqtt 4") {}
}