#include "../../../src/packets/connect/mqtt_connect_decode.h"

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
    uint64_t allowed_properties =
        (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL) |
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
    mqtt_result result = test_properties(&codec, properties, 9, mqtt_connect_decode_properties, 1);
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
    mqtt_result result = test_properties(&codec, properties, 9, mqtt_connect_decode_properties, 0);
    REQUIRE(result == MQTT_RESULT_DONE);
    REQUIRE(codec.decoder.state == mqtt_connect_decode_client_identifier);
  }

  SECTION("aborts with an error if any callbacks return an error") {

  }
}

TEST_CASE("mqtt_connect_decode_client_identifier", "[unit][packets][connect][decode][client_identifier]") {

  SECTION("correctly parses the client identifier and calls the on_connect_payload_client_identifier callback if set") {

  }

  SECTION("moves on to decode the will properties length if the will flag is set and the protocol is 5") {

  }

  SECTION("moves on to decode the will topic if the will flag is set and the protocol is 4") {

  }

  SECTION("moves on to decode the username if the will flag is not set") {

  }

  SECTION("moves on to decode the password if the will flag and username flag are not set") {

  }

  SECTION("finishes decoding the connect packet if the will flag, username flag, and password flag are not set") {

  }

  SECTION("aborts with an error if on_connect_properties_begin returns an error") {

  }

}