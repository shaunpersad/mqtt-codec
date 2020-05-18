#include "../../../src/packets/connect/mqtt_connect_decode.h"

#include "../../../src/_shared/mqtt_header_decode.h"
#include "../../../src/mqtt_codec.h"
#include "../../_catch/catch.hpp"
#include "../../_fixtures/callbacks.h"
#include "../../_helpers/test_properties.h"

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

  SECTION("correctly sets flags") {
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

  SECTION("Spec: The Server MUST validate that the reserved flag in the CONNECT packet is set to 0 [MQTT-3.1.2-3]") {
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

  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  codec_context context;
  context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("correctly sets keep alive and calls the on_connect_begin callback if set") {
    mqtt_byte bytes[2] = { 0x0, 0x2 };
    mqtt_byte byte;
    mqtt_result result;

    settings.on_connect_begin = callback;
    codec.decoder.data = bytes;
    codec.decoder.data_length = 2;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_keep_alive(&codec, byte);
      if (codec.decoder.data_parsed == 1) {
        REQUIRE(result == MQTT_RESULT_DONE);
      } else {
        REQUIRE(result == MQTT_RESULT_IGNORE);
      }
    }
    REQUIRE(context.called == 1);
    REQUIRE(context.type == CONTEXT_TYPE_NONE);
    REQUIRE(context.result.codec == &codec);
    REQUIRE(codec.decoder.packet.body.connect.keep_alive == 2);
  }

  SECTION("moves on to decode the properties length if mqtt 5") {
    codec.protocol_version = 5;
    mqtt_byte bytes[2] = { 0x0, 0x2 };
    mqtt_byte byte;
    mqtt_result result;

    codec.decoder.data = bytes;
    codec.decoder.data_length = 2;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_keep_alive(&codec, byte);
      if (codec.decoder.data_parsed == 1) {
        REQUIRE(result == MQTT_RESULT_DONE);
      } else {
        REQUIRE(result == MQTT_RESULT_IGNORE);
      }
    }
    REQUIRE(codec.decoder.packet.body.connect.keep_alive == 2);
    REQUIRE(codec.decoder.state == mqtt_connect_decode_properties_length);
  }

  SECTION("moves on to decode the client id if mqtt 4") {
    codec.protocol_version = 4;
    mqtt_byte bytes[2] = { 0x0, 0x2 };
    mqtt_byte byte;
    mqtt_result result;

    codec.decoder.data = bytes;
    codec.decoder.data_length = 2;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_keep_alive(&codec, byte);
      if (codec.decoder.data_parsed == 1) {
        REQUIRE(result == MQTT_RESULT_DONE);
      } else {
        REQUIRE(result == MQTT_RESULT_IGNORE);
      }
    }
    REQUIRE(codec.decoder.packet.body.connect.keep_alive == 2);
    REQUIRE(codec.decoder.state == mqtt_connect_decode_client_identifier);
  }

  SECTION("aborts with an error if on_connect_begin returns an error") {
    mqtt_byte bytes[2] = { 0x0, 0x2 };
    mqtt_byte byte;
    mqtt_result result;

    settings.on_connect_begin = error_callback;
    codec.decoder.data = bytes;
    codec.decoder.data_length = 2;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_keep_alive(&codec, byte);
    }
    REQUIRE(result == MQTT_RESULT_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}

TEST_CASE("mqtt_connect_decode_properties_length", "[unit][packets][connect][decode][properties_length]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  codec_context context;
  context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("correctly sets the properties length and calls the on_connect_properties_begin callback if set") {
    mqtt_byte bytes[4] = { 0xFF, 0xFF, 0xFF, 0x7F };
    mqtt_byte byte;
    mqtt_result result;
    uint64_t FLAG = 1u;
    uint64_t allowed_properties = (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL) |
                                  (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD) |
                                  (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA) |
                                  (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION) |
                                  (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION) |
                                  (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM) |
                                  (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM) |
                                  (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY) |
                                  (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE);

    settings.on_connect_properties_begin = intv_callback;
    codec.decoder.data = bytes;
    codec.decoder.data_length = 4;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_properties_length(&codec, byte);
      if (codec.decoder.data_parsed == 3) {
        REQUIRE(result == MQTT_RESULT_DONE);
      } else {
        REQUIRE(result == MQTT_RESULT_IGNORE);
      }
    }
    REQUIRE(context.called == 1);
    REQUIRE(context.type == CONTEXT_TYPE_INTV);
    REQUIRE(context.result.intv == MQTT_MAX_INTV);
    REQUIRE(codec.decoder.properties_length == MQTT_MAX_INTV);
    REQUIRE(codec.decoder.allowed_properties == allowed_properties);
    REQUIRE(codec.decoder.state == mqtt_connect_decode_properties);
  }

  SECTION("moves on to decode the client identifier without calling the callback if the length is 0") {
    mqtt_byte bytes[1] = { 0x0 };
    mqtt_byte byte;
    mqtt_result result;

    settings.on_connect_properties_begin = intv_callback;
    codec.decoder.data = bytes;
    codec.decoder.data_length = 1;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_properties_length(&codec, byte);
      REQUIRE(result == MQTT_RESULT_DONE);
    }
    REQUIRE(context.called == 0);
    REQUIRE(codec.decoder.state == mqtt_connect_decode_client_identifier);
  }

  SECTION("aborts with an error if on_connect_properties_begin returns an error") {
    mqtt_byte bytes[4] = { 0xFF, 0xFF, 0xFF, 0x7F };
    mqtt_byte byte;
    mqtt_result result;

    settings.on_connect_properties_begin = error_intv_callback;
    codec.decoder.data = bytes;
    codec.decoder.data_length = 4;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_properties_length(&codec, byte);
      if (codec.decoder.data_parsed == 3) {
        REQUIRE(result == MQTT_RESULT_ERROR);
      } else {
        REQUIRE(result == MQTT_RESULT_IGNORE);
      }
    }
    REQUIRE(context.called == 1);
  }
}

TEST_CASE("mqtt_connect_decode_properties", "[unit][packets][connect][decode][properties]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  codec_context context;
  context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("correctly parses the properties and calls their callbacks if set") {

    settings.on_property_session_expiry_interval = int4_callback;
    settings.on_property_authentication_method = utf8_string_callback;
    settings.on_property_authentication_data = binary_callback;
    settings.on_property_request_problem_information = byte_callback;
    settings.on_property_request_response_information = byte_callback;
    settings.on_property_receive_maximum = int2_callback;
    settings.on_property_topic_alias_maximum = int2_callback;
    settings.on_property_user_property_name = utf8_string_callback;
    settings.on_property_user_property_value = utf8_string_callback;
    settings.on_property_maximum_packet_size = int4_callback;

    mqtt_property_identifier properties[9] = {
      MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL,
      MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD,
      MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA,
      MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION,
      MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION,
      MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM,
      MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM,
      MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY,
      MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE //
    };
    set_allowed_properties(&codec, properties, 9);
    mqtt_result result = test_properties(&codec, properties, 9, mqtt_connect_decode_properties, 1, 1);
    REQUIRE(result == MQTT_RESULT_DONE);
    REQUIRE(codec.decoder.state == mqtt_connect_decode_client_identifier);
  }

  SECTION("correctly parses the properties even without callbacks") {

    mqtt_property_identifier properties[9] = {
      MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL,
      MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD,
      MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA,
      MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION,
      MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION,
      MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM,
      MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM,
      MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY,
      MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE //
    };
    set_allowed_properties(&codec, properties, 9);
    mqtt_result result = test_properties(&codec, properties, 9, mqtt_connect_decode_properties, 0, 1);
    REQUIRE(result == MQTT_RESULT_DONE);
    REQUIRE(codec.decoder.state == mqtt_connect_decode_client_identifier);
  }

  SECTION("aborts with an error if any callbacks return an error") {
    settings.on_property_session_expiry_interval = error_int4_callback;
    settings.on_property_authentication_method = error_utf8_string_callback;
    settings.on_property_authentication_data = error_binary_callback;
    settings.on_property_request_problem_information = error_byte_callback;
    settings.on_property_request_response_information = error_byte_callback;
    settings.on_property_receive_maximum = error_int2_callback;
    settings.on_property_topic_alias_maximum = error_int2_callback;
    settings.on_property_user_property_name = error_utf8_string_callback;
    settings.on_property_user_property_value = error_utf8_string_callback;
    settings.on_property_maximum_packet_size = error_int4_callback;

    mqtt_property_identifier property = GENERATE(MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD,
        MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA,
        MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM,
        MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM,
        MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY,
        MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE //
    );
    mqtt_property_identifier properties[1] = { property };
    set_allowed_properties(&codec, properties, 1);
    mqtt_result result = test_properties(&codec, properties, 1, mqtt_connect_decode_properties, 0, 0);
    REQUIRE(result == MQTT_RESULT_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}

TEST_CASE("mqtt_connect_decode_client_identifier", "[unit][packets][connect][decode][client_identifier]") {

  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  codec_context context;
  context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);

  // clang-format off
  mqtt_byte utf8_string_bytes[15] = {
      0, 0xD,                                 // length
      0x24, MQTT_TOPIC_SEPARATOR,             // $/
      0xC2, 0xA2, MQTT_TOPIC_SEPARATOR,       // ¢/
      0xE2, 0x82, 0xAC, MQTT_TOPIC_SEPARATOR, // €/
      0xF0, 0x90, 0x8D, 0x88                  // 𐍈
  };
  // clang-format on

  SECTION("correctly parses the client identifier and calls the on_connect_payload_client_identifier callback if set") {
    mqtt_byte byte;
    mqtt_result result;

    codec.protocol_version = GENERATE(4, 5);
    codec.decoder.packet.body.connect.flags.will = GENERATE(0, 1);
    codec.decoder.packet.body.connect.flags.username = GENERATE(0, 1);
    codec.decoder.packet.body.connect.flags.password = GENERATE(0, 1);

    settings.on_connect_payload_client_identifier = utf8_string_callback;
    codec.decoder.data = utf8_string_bytes;
    codec.decoder.data_length = 15;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_client_identifier(&codec, byte);
      if (codec.decoder.data_parsed == 14) {
        REQUIRE(result == MQTT_RESULT_DONE);
      } else {
        REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
      }
    }
    REQUIRE(context.called == 1);
    REQUIRE(context.type == CONTEXT_TYPE_UTF8_STRING);
    for (size_t index = 0; index < 13; index++) {
      REQUIRE(context.result.utf8_string.data[index] == utf8_string_bytes[index + 2]);
    }
    REQUIRE(context.result.utf8_string.length == 13);
    if (codec.decoder.packet.body.connect.flags.will && codec.protocol_version == 5) {
      REQUIRE(codec.decoder.state == mqtt_connect_decode_will_properties_length);
    }
    if (codec.decoder.packet.body.connect.flags.will && codec.protocol_version == 4) {
      REQUIRE(codec.decoder.state == mqtt_connect_decode_will_topic);
    }
    if (!codec.decoder.packet.body.connect.flags.will && codec.decoder.packet.body.connect.flags.username) {
      REQUIRE(codec.decoder.state == mqtt_connect_decode_username);
    }
    if (!codec.decoder.packet.body.connect.flags.will && !codec.decoder.packet.body.connect.flags.username &&
        codec.decoder.packet.body.connect.flags.password) {
      REQUIRE(codec.decoder.state == mqtt_connect_decode_password);
    }
    if (!codec.decoder.packet.body.connect.flags.will && !codec.decoder.packet.body.connect.flags.username &&
        !codec.decoder.packet.body.connect.flags.password) {
      REQUIRE(codec.decoder.state == mqtt_header_decode_first_byte);
    }
  }

  SECTION("aborts with an error if on_connect_properties_begin returns an error") {
    mqtt_byte byte;
    mqtt_result result;

    codec.protocol_version = GENERATE(4, 5);
    codec.decoder.packet.body.connect.flags.will = GENERATE(0, 1);
    codec.decoder.packet.body.connect.flags.username = GENERATE(0, 1);
    codec.decoder.packet.body.connect.flags.password = GENERATE(0, 1);

    settings.on_connect_payload_client_identifier = error_utf8_string_callback;
    codec.decoder.data = utf8_string_bytes;
    codec.decoder.data_length = 15;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_client_identifier(&codec, byte);
      if (codec.decoder.data_parsed == 14) {
        REQUIRE(result == MQTT_RESULT_ERROR);
      } else {
        REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
      }
    }
    REQUIRE(context.called == 1);
  }
}

TEST_CASE("mqtt_connect_decode_will_properties_length", "[unit][packets][connect][decode][will_properties_length]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  codec_context context;
  context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("correctly sets the properties length and calls the on_connect_payload_will_properties_begin callback if set") {
    mqtt_byte bytes[4] = { 0xFF, 0xFF, 0xFF, 0x7F };
    mqtt_byte byte;
    mqtt_result result;
    uint64_t FLAG = 1u;
    uint64_t allowed_properties = (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR) |
                                  (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL) |
                                  (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE) |
                                  (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC) |
                                  (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA) |
                                  (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL) |
                                  (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);

    settings.on_connect_payload_will_properties_begin = intv_callback;
    codec.decoder.data = bytes;
    codec.decoder.data_length = 4;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_will_properties_length(&codec, byte);
      if (codec.decoder.data_parsed == 3) {
        REQUIRE(result == MQTT_RESULT_DONE);
      } else {
        REQUIRE(result == MQTT_RESULT_IGNORE);
      }
    }
    REQUIRE(context.called == 1);
    REQUIRE(context.type == CONTEXT_TYPE_INTV);
    REQUIRE(context.result.intv == MQTT_MAX_INTV);
    REQUIRE(codec.decoder.properties_length == MQTT_MAX_INTV);
    REQUIRE(codec.decoder.allowed_properties == allowed_properties);
    REQUIRE(codec.decoder.state == mqtt_connect_decode_will_properties);
  }

  SECTION("moves on to decode the will topic without calling the callback if the length is 0") {
    mqtt_byte bytes[1] = { 0x0 };
    mqtt_byte byte;
    mqtt_result result;

    settings.on_connect_payload_will_properties_begin = intv_callback;
    codec.decoder.data = bytes;
    codec.decoder.data_length = 1;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_will_properties_length(&codec, byte);
      REQUIRE(result == MQTT_RESULT_DONE);
    }
    REQUIRE(context.called == 0);
    REQUIRE(codec.decoder.state == mqtt_connect_decode_will_topic);
  }

  SECTION("aborts with an error if on_connect_payload_will_properties_begin returns an error") {
    mqtt_byte bytes[4] = { 0xFF, 0xFF, 0xFF, 0x7F };
    mqtt_byte byte;
    mqtt_result result;

    settings.on_connect_payload_will_properties_begin = error_intv_callback;
    codec.decoder.data = bytes;
    codec.decoder.data_length = 4;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_will_properties_length(&codec, byte);
      if (codec.decoder.data_parsed == 3) {
        REQUIRE(result == MQTT_RESULT_ERROR);
      } else {
        REQUIRE(result == MQTT_RESULT_IGNORE);
      }
    }
    REQUIRE(context.called == 1);
  }
}

TEST_CASE("mqtt_connect_decode_will_properties", "[unit][packets][connect][decode][will_properties]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  codec_context context;
  context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("correctly parses the properties and calls their callbacks if set") {

    settings.on_property_payload_format_indicator = byte_callback;
    settings.on_property_message_expiry_interval = int4_callback;
    settings.on_property_content_type = utf8_string_callback;
    settings.on_property_response_topic = utf8_string_callback;
    settings.on_property_correlation_data = binary_callback;
    settings.on_property_will_delay_interval = int4_callback;
    settings.on_property_user_property_name = utf8_string_callback;
    settings.on_property_user_property_value = utf8_string_callback;

    mqtt_property_identifier properties[7] = {
      MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR,
      MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL,
      MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE,
      MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC,
      MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA,
      MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL,
      MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY //
    };
    set_allowed_properties(&codec, properties, 7);
    mqtt_result result = test_properties(&codec, properties, 7, mqtt_connect_decode_will_properties, 1, 1);
    REQUIRE(result == MQTT_RESULT_DONE);
    REQUIRE(codec.decoder.state == mqtt_connect_decode_will_topic);
  }

  SECTION("correctly parses the properties even without callbacks") {

    mqtt_property_identifier properties[9] = {
      MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR,
      MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL,
      MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE,
      MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC,
      MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA,
      MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL,
      MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY //
    };
    set_allowed_properties(&codec, properties, 7);
    mqtt_result result = test_properties(&codec, properties, 7, mqtt_connect_decode_will_properties, 0, 1);
    REQUIRE(result == MQTT_RESULT_DONE);
    REQUIRE(codec.decoder.state == mqtt_connect_decode_will_topic);
  }

  SECTION("aborts with an error if any callbacks return an error") {
    settings.on_property_payload_format_indicator = error_byte_callback;
    settings.on_property_message_expiry_interval = error_int4_callback;
    settings.on_property_content_type = error_utf8_string_callback;
    settings.on_property_response_topic = error_utf8_string_callback;
    settings.on_property_correlation_data = error_binary_callback;
    settings.on_property_will_delay_interval = error_int4_callback;
    settings.on_property_user_property_name = error_utf8_string_callback;
    settings.on_property_user_property_value = error_utf8_string_callback;

    mqtt_property_identifier property = GENERATE(MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR,
        MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE,
        MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC,
        MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA,
        MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY //
    );
    mqtt_property_identifier properties[1] = { property };
    set_allowed_properties(&codec, properties, 1);
    mqtt_result result = test_properties(&codec, properties, 1, mqtt_connect_decode_will_properties, 0, 0);
    REQUIRE(result == MQTT_RESULT_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}

TEST_CASE("mqtt_connect_decode_will_topic", "[unit][packets][connect][decode][will_topic]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  codec_context context;
  context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);

  // clang-format off
  mqtt_byte utf8_string_bytes[15] = {
      0, 0xD,                                 // length
      0x24, MQTT_TOPIC_SEPARATOR,             // $/
      0xC2, 0xA2, MQTT_TOPIC_SEPARATOR,       // ¢/
      0xE2, 0x82, 0xAC, MQTT_TOPIC_SEPARATOR, // €/
      0xF0, 0x90, 0x8D, 0x88                  // 𐍈
  };
  mqtt_byte error_utf8_string_bytes[12] = {
      0, 0xD,                                 // length
      0x24, MQTT_TOPIC_SEPARATOR,             // $/
      0xC2, 0xA2, MQTT_TOPIC_SEPARATOR,       // ¢/
      0xE2, 0x82, 0xAC, MQTT_TOPIC_SEPARATOR, // €/
      MQTT_TOPIC_WILDCARD_SINGLE_LEVEL        // +
  };
  // clang-format on

  SECTION("correctly parses the will topic and calls the on_connect_payload_will_topic callback if set") {
    mqtt_byte byte;
    mqtt_result result;

    settings.on_connect_payload_will_topic = utf8_string_callback;
    codec.decoder.data = utf8_string_bytes;
    codec.decoder.data_length = 15;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_will_topic(&codec, byte);
      if (codec.decoder.data_parsed == 14) {
        REQUIRE(result == MQTT_RESULT_DONE);
      } else {
        REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
      }
    }
    REQUIRE(context.called == 1);
    REQUIRE(context.type == CONTEXT_TYPE_UTF8_STRING);
    for (size_t index = 0; index < 13; index++) {
      REQUIRE(context.result.utf8_string.data[index] == utf8_string_bytes[index + 2]);
    }
    REQUIRE(context.result.utf8_string.length == 13);
    REQUIRE(codec.decoder.state == mqtt_connect_decode_will_payload);
  }

  SECTION("correctly parses the will topic even without the callback") {
    mqtt_byte byte;
    mqtt_result result;

    codec.decoder.data = utf8_string_bytes;
    codec.decoder.data_length = 15;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_will_topic(&codec, byte);
      if (codec.decoder.data_parsed == 14) {
        REQUIRE(result == MQTT_RESULT_DONE);
      } else {
        REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
      }
    }
    REQUIRE(context.called == 0);
    REQUIRE(codec.decoder.state == mqtt_connect_decode_will_payload);
  }

  SECTION("aborts with an error if the topic is not valid") {
    mqtt_byte byte;
    mqtt_result result;

    settings.on_connect_payload_will_topic = utf8_string_callback;
    codec.decoder.data = error_utf8_string_bytes;
    codec.decoder.data_length = 12;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_will_topic(&codec, byte);
      if (codec.decoder.data_parsed == 11) {
        REQUIRE(result == MQTT_RESULT_ERROR);
      } else {
        REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
      }
    }
  }

  SECTION("aborts with an error if on_connect_payload_will_topic returns an error") {
    mqtt_byte byte;
    mqtt_result result;

    settings.on_connect_payload_will_topic = error_utf8_string_callback;
    codec.decoder.data = utf8_string_bytes;
    codec.decoder.data_length = 15;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_will_topic(&codec, byte);
      if (codec.decoder.data_parsed == 14) {
        REQUIRE(result == MQTT_RESULT_ERROR);
      } else {
        REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
      }
    }
    REQUIRE(context.called == 1);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  }
}

TEST_CASE("mqtt_connect_decode_will_payload", "[unit][packets][connect][decode][will_payload]") {

  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  codec_context context;
  context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);
  mqtt_byte binary_bytes[6] = { 0, 0x04, 0x01, 0x02, 0x03, 0x04 }; // 1234

  SECTION("correctly parses the will payload and calls the on_connect_payload_will_payload callback if set") {
    mqtt_byte byte;
    mqtt_result result;

    codec.decoder.packet.body.connect.flags.username = GENERATE(0, 1);
    codec.decoder.packet.body.connect.flags.password = GENERATE(0, 1);

    settings.on_connect_payload_will_payload = binary_callback;
    codec.decoder.data = binary_bytes;
    codec.decoder.data_length = 6;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_will_payload(&codec, byte);
      if (codec.decoder.data_parsed == 5) {
        REQUIRE(result == MQTT_RESULT_DONE);
      } else {
        REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
      }
    }
    REQUIRE(context.called == 1);
    REQUIRE(context.type == CONTEXT_TYPE_BINARY);
    for (size_t index = 0; index < 4; index++) {
      REQUIRE(context.result.binary.data[index] == binary_bytes[index + 2]);
    }
    REQUIRE(context.result.binary.length == 4);
    if (codec.decoder.packet.body.connect.flags.username) {
      REQUIRE(codec.decoder.state == mqtt_connect_decode_username);
    }
    if (!codec.decoder.packet.body.connect.flags.username && codec.decoder.packet.body.connect.flags.password) {
      REQUIRE(codec.decoder.state == mqtt_connect_decode_password);
    }
    if (!codec.decoder.packet.body.connect.flags.username && !codec.decoder.packet.body.connect.flags.password) {
      REQUIRE(codec.decoder.state == mqtt_header_decode_first_byte);
    }
  }

  SECTION("aborts with an error if on_connect_payload_will_payload returns an error") {
    mqtt_byte byte;
    mqtt_result result;

    codec.decoder.packet.body.connect.flags.username = GENERATE(0, 1);
    codec.decoder.packet.body.connect.flags.password = GENERATE(0, 1);

    settings.on_connect_payload_will_payload = error_binary_callback;
    codec.decoder.data = binary_bytes;
    codec.decoder.data_length = 6;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_will_payload(&codec, byte);
      if (codec.decoder.data_parsed == 5) {
        REQUIRE(result == MQTT_RESULT_ERROR);
      } else {
        REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
      }
    }
    REQUIRE(context.called == 1);
  }
}

TEST_CASE("mqtt_connect_decode_username", "[unit][packets][connect][decode][username]") {

  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  codec_context context;
  context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);
  // clang-format off
  mqtt_byte utf8_string_bytes[15] = {
      0, 0xD,                                 // length
      0x24, MQTT_TOPIC_SEPARATOR,             // $/
      0xC2, 0xA2, MQTT_TOPIC_SEPARATOR,       // ¢/
      0xE2, 0x82, 0xAC, MQTT_TOPIC_SEPARATOR, // €/
      0xF0, 0x90, 0x8D, 0x88                  // 𐍈
  };
  // clang-format on

  SECTION("correctly parses the username and calls the on_connect_payload_username callback if set") {
    mqtt_byte byte;
    mqtt_result result;

    codec.decoder.packet.body.connect.flags.password = GENERATE(0, 1);

    settings.on_connect_payload_username = utf8_string_callback;
    codec.decoder.data = utf8_string_bytes;
    codec.decoder.data_length = 15;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_username(&codec, byte);
      if (codec.decoder.data_parsed == 14) {
        REQUIRE(result == MQTT_RESULT_DONE);
      } else {
        REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
      }
    }
    REQUIRE(context.called == 1);
    REQUIRE(context.type == CONTEXT_TYPE_UTF8_STRING);
    for (size_t index = 0; index < 13; index++) {
      REQUIRE(context.result.utf8_string.data[index] == utf8_string_bytes[index + 2]);
    }
    REQUIRE(context.result.utf8_string.length == 13);
    if (codec.decoder.packet.body.connect.flags.password) {
      REQUIRE(codec.decoder.state == mqtt_connect_decode_password);
    } else {
      REQUIRE(codec.decoder.state == mqtt_header_decode_first_byte);
    }
  }

  SECTION("aborts with an error if on_connect_payload_username returns an error") {
    mqtt_byte byte;
    mqtt_result result;

    codec.decoder.packet.body.connect.flags.password = GENERATE(0, 1);

    settings.on_connect_payload_username = error_utf8_string_callback;
    codec.decoder.data = utf8_string_bytes;
    codec.decoder.data_length = 15;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_username(&codec, byte);
      if (codec.decoder.data_parsed == 14) {
        REQUIRE(result == MQTT_RESULT_ERROR);
      } else {
        REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
      }
    }
    REQUIRE(context.called == 1);
  }
}

TEST_CASE("mqtt_connect_decode_password", "[unit][packets][connect][decode][password]") {

  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  codec_context context;
  context_init(&context);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);
  mqtt_byte binary_bytes[6] = { 0, 0x04, 0x01, 0x02, 0x03, 0x04 }; // 1234

  SECTION("correctly parses the password and calls the on_connect_payload_password callback if set") {
    mqtt_byte byte;
    mqtt_result result;

    settings.on_connect_payload_password = binary_callback;
    codec.decoder.data = binary_bytes;
    codec.decoder.data_length = 6;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_password(&codec, byte);
      if (codec.decoder.data_parsed == 5) {
        REQUIRE(result == MQTT_RESULT_DONE);
      } else {
        REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
      }
    }
    REQUIRE(context.called == 1);
    REQUIRE(context.type == CONTEXT_TYPE_BINARY);
    for (size_t index = 0; index < 4; index++) {
      REQUIRE(context.result.binary.data[index] == binary_bytes[index + 2]);
    }
    REQUIRE(context.result.binary.length == 4);
    REQUIRE(codec.decoder.state == mqtt_header_decode_first_byte);
  }

  SECTION("aborts with an error if on_connect_payload_password returns an error") {
    mqtt_byte byte;
    mqtt_result result;

    settings.on_connect_payload_password = error_binary_callback;
    codec.decoder.data = binary_bytes;
    codec.decoder.data_length = 6;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_connect_decode_password(&codec, byte);
      if (codec.decoder.data_parsed == 5) {
        REQUIRE(result == MQTT_RESULT_ERROR);
      } else {
        REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
      }
    }
    REQUIRE(context.called == 1);
  }
}