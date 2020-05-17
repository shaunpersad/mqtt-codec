#include "../../src/_shared/mqtt_properties_emit.h"

#include "../../src/mqtt_codec.h"
#include "../_catch/catch.hpp"
#include "../_fixtures/callbacks.h"

typedef struct {
  mqtt_property_identifier identifier;
  context_type result_type;
} property;

property properties[27] = {
    { MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR, CONTEXT_TYPE_BYTE },
    { MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA, CONTEXT_TYPE_BINARY },
    { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA, CONTEXT_TYPE_BINARY },
    { MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE, CONTEXT_TYPE_UTF8_STRING },
    { MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC, CONTEXT_TYPE_UTF8_STRING },
    { MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER, CONTEXT_TYPE_INTV },
    { MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL, CONTEXT_TYPE_INT4 },
    { MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL, CONTEXT_TYPE_INT4 },
    { MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER, CONTEXT_TYPE_UTF8_STRING },
    { MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE, CONTEXT_TYPE_INT2 },
    { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD, CONTEXT_TYPE_UTF8_STRING },
    { MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION, CONTEXT_TYPE_BYTE },
    { MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL, CONTEXT_TYPE_INT4 },
    { MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION, CONTEXT_TYPE_BYTE },
    { MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION, CONTEXT_TYPE_UTF8_STRING },
    { MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE, CONTEXT_TYPE_UTF8_STRING },
    { MQTT_PROPERTY_IDENTIFIER_REASON_STRING, CONTEXT_TYPE_UTF8_STRING },
    { MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM, CONTEXT_TYPE_INT2 },
    { MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM, CONTEXT_TYPE_INT2 },
    { MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS, CONTEXT_TYPE_INT2 },
    { MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS, CONTEXT_TYPE_BYTE },
    { MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE, CONTEXT_TYPE_BYTE },
    { MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY, CONTEXT_TYPE_UTF8_STRING_PAIR },
    { MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE, CONTEXT_TYPE_INT4 },
    { MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE, CONTEXT_TYPE_BYTE },
    { MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE, CONTEXT_TYPE_BYTE },
    { MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE, CONTEXT_TYPE_BYTE } //
};

TEST_CASE("mqtt_properties_emit", "[unit][shared][properties][emit]") {

  mqtt_byte byte;
  mqtt_result result;

  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  settings.on_property_payload_format_indicator = byte_callback;
  settings.on_property_message_expiry_interval = int4_callback;
  settings.on_property_content_type = utf8_string_callback;
  settings.on_property_response_topic = utf8_string_callback;
  settings.on_property_correlation_data = binary_callback;
  settings.on_property_subscription_identifier = intv_callback;
  settings.on_property_session_expiry_interval = int4_callback;
  settings.on_property_assigned_client_identifier = utf8_string_callback;
  settings.on_property_server_keep_alive = int2_callback;
  settings.on_property_authentication_method = utf8_string_callback;
  settings.on_property_authentication_data = binary_callback;
  settings.on_property_request_problem_information = byte_callback;
  settings.on_property_will_delay_interval = int4_callback;
  settings.on_property_request_response_information = byte_callback;
  settings.on_property_response_information = utf8_string_callback;
  settings.on_property_server_reference = utf8_string_callback;
  settings.on_property_reason_string = utf8_string_callback;
  settings.on_property_receive_maximum = int2_callback;
  settings.on_property_topic_alias_maximum = int2_callback;
  settings.on_property_topic_alias = int2_callback;
  settings.on_property_maximum_qos = byte_callback;
  settings.on_property_retain_available = byte_callback;
  settings.on_property_user_property_name = utf8_string_callback;
  settings.on_property_user_property_value = utf8_string_callback;
  settings.on_property_maximum_packet_size = int4_callback;
  settings.on_property_wildcard_subscription_available = byte_callback;
  settings.on_property_subscription_identifier_available = byte_callback;
  settings.on_property_shared_subscription_available = byte_callback;

  context context;
  context_init(&context);

  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);

  codec.protocol_version = 5;

  mqtt_byte byte_bytes[1] = { 0x01 };                              // 1
  mqtt_byte int2_bytes[2] = { 0xFF, 0xFF };                        // max int2
  mqtt_byte int4_bytes[4] = { 0xFF, 0xFF, 0xFF, 0xFF };            // max int4
  mqtt_byte intv_bytes[4] = { 0xFF, 0xFF, 0xFF, 0x7F };            // max intv
  mqtt_byte binary_bytes[6] = { 0, 0x04, 0x01, 0x02, 0x03, 0x04 }; // 1234
  // clang-format off
  mqtt_byte utf8_string_bytes[15] = {
      0, 0xD,                                 // length
      0x24, MQTT_TOPIC_SEPARATOR,             // $/
      0xC2, 0xA2, MQTT_TOPIC_SEPARATOR,       // ¢/
      0xE2, 0x82, 0xAC, MQTT_TOPIC_SEPARATOR, // €/
      0xF0, 0x90, 0x8D, 0x88                  // 𐍈
  };
  mqtt_byte utf8_string_pair_bytes[30] = {
      0, 0xD,                                 // length
      0x24, MQTT_TOPIC_SEPARATOR,             // $/
      0xC2, 0xA2, MQTT_TOPIC_SEPARATOR,       // ¢/
      0xE2, 0x82, 0xAC, MQTT_TOPIC_SEPARATOR, // €/
      0xF0, 0x90, 0x8D, 0x88,                 // 𐍈
      0, 0xD,                                 // length
      0x24, MQTT_TOPIC_SEPARATOR,             // $/
      0xC2, 0xA2, MQTT_TOPIC_SEPARATOR,       // ¢/
      0xE2, 0x82, 0xAC, MQTT_TOPIC_SEPARATOR, // €/
      0xF0, 0x90, 0x8D, 0x88                  // 𐍈
  };
  // clang-format on

  SECTION("emits all properties") {

    auto [property, result_type] = GENERATE(table<mqtt_property_identifier, context_type>({
        { MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL, CONTEXT_TYPE_INT4 },
        { MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA, CONTEXT_TYPE_BINARY },
        { MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER, CONTEXT_TYPE_INTV },
        { MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL, CONTEXT_TYPE_INT4 },
        { MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE, CONTEXT_TYPE_INT2 },
        { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA, CONTEXT_TYPE_BINARY },
        { MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL, CONTEXT_TYPE_INT4 },
        { MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_REASON_STRING, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM, CONTEXT_TYPE_INT2 },
        { MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM, CONTEXT_TYPE_INT2 },
        { MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS, CONTEXT_TYPE_INT2 },
        { MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY, CONTEXT_TYPE_UTF8_STRING_PAIR },
        { MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE, CONTEXT_TYPE_INT4 },
        { MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE, CONTEXT_TYPE_BYTE } //
    }));

    codec.decoder.allowed_properties = (uint64_t)1u << (uint64_t)property;
    codec.decoder.properties_length = 1;
    switch (result_type) {
      case CONTEXT_TYPE_BYTE:
        codec.decoder.properties_length += 1;
        break;
      case CONTEXT_TYPE_INT2:
        codec.decoder.properties_length += 2;
        break;
      case CONTEXT_TYPE_INT4:
      case CONTEXT_TYPE_INTV:
        codec.decoder.properties_length += 4;
        break;
      case CONTEXT_TYPE_BINARY:
        codec.decoder.properties_length += 6;
        break;
      case CONTEXT_TYPE_UTF8_STRING:
        codec.decoder.properties_length += 15;
        break;
      case CONTEXT_TYPE_UTF8_STRING_PAIR:
        codec.decoder.properties_length += 30;
        break;
      default:
        break;
    }
    REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_CONTINUE);

    if (property == MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA) {
      codec.decoder.seen_properties |= (uint64_t)1u<< (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD;
    }

    switch (result_type) {
      case CONTEXT_TYPE_BYTE:
        codec.decoder.data = byte_bytes;
        codec.decoder.data_length = 1;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
        REQUIRE(context.result.byte == 0x01);
        break;
      case CONTEXT_TYPE_INT2:
        codec.decoder.data = int2_bytes;
        codec.decoder.data_length = 2;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
        REQUIRE(context.result.int2 == MQTT_MAX_INT2);
        break;
      case CONTEXT_TYPE_INT4:
        codec.decoder.data = int4_bytes;
        codec.decoder.data_length = 4;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
        REQUIRE(context.result.int4 == MQTT_MAX_INT4);
        break;
      case CONTEXT_TYPE_INTV:
        codec.decoder.data = intv_bytes;
        codec.decoder.data_length = 4;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
        REQUIRE(context.result.intv == MQTT_MAX_INTV);
        break;
      case CONTEXT_TYPE_BINARY:
        codec.decoder.data = binary_bytes;
        codec.decoder.data_length = 6;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
        for (size_t index = 0; index < codec.decoder.data_length; index++) {
          REQUIRE(context.result.binary.data[index] == codec.decoder.data[index + 2]);
        }
        REQUIRE(context.result.binary.length == codec.decoder.data_length - 2);
        break;
      case CONTEXT_TYPE_UTF8_STRING:
        codec.decoder.data = utf8_string_bytes;
        codec.decoder.data_length = 15;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
        for (size_t index = 0; index < 13; index++) {
          REQUIRE(context.result.utf8_string.data[index] == codec.decoder.data[index + 2]);
        }
        REQUIRE(context.result.utf8_string.length == codec.decoder.data_length - 2);
        break;
      case CONTEXT_TYPE_UTF8_STRING_PAIR:
        codec.decoder.data = utf8_string_pair_bytes;
        codec.decoder.data_length = 30;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
          if (codec.decoder.data_parsed == 14) {
            for (size_t index = 0; index < 13; index++) {
              REQUIRE(context.result.utf8_string.data[index] == codec.decoder.data[index + 2]);
            }
            REQUIRE(context.result.utf8_string.length == 13);
          }
        }
        for (size_t index = 0; index < 13; index++) {
          REQUIRE(context.result.utf8_string.data[index] == codec.decoder.data[index + 2 + 15]);
        }
        REQUIRE(context.result.utf8_string.length == 13);
        break;
      default:
        break;
    }
    if (result_type == CONTEXT_TYPE_UTF8_STRING_PAIR) {
      REQUIRE(context.called == 2);
      REQUIRE(context.type == CONTEXT_TYPE_UTF8_STRING);
    } else {
      REQUIRE(context.called == 1);
      REQUIRE(context.type == result_type);
    }
    REQUIRE(result == MQTT_RESULT_DONE);
  }

  SECTION("emits every property consecutively") {

    codec.decoder.allowed_properties = ~(uint64_t)0;
    codec.decoder.properties_length = 0;

    for (size_t index = 0; index < 27; index++) {
      auto [property, result_type] = properties[index];
      codec.decoder.properties_length += 1;
      switch (result_type) {
        case CONTEXT_TYPE_BYTE:
          codec.decoder.properties_length += 1;
          break;
        case CONTEXT_TYPE_INT2:
          codec.decoder.properties_length += 2;
          break;
        case CONTEXT_TYPE_INT4:
        case CONTEXT_TYPE_INTV:
          codec.decoder.properties_length += 4;
          break;
        case CONTEXT_TYPE_BINARY:
          codec.decoder.properties_length += 6;
          break;
        case CONTEXT_TYPE_UTF8_STRING:
          codec.decoder.properties_length += 15;
          break;
        case CONTEXT_TYPE_UTF8_STRING_PAIR:
          codec.decoder.properties_length += 30;
          break;
        default:
          break;
      }
    }

    for (size_t index = 0; index < 27; index++) {

      size_t called = context.called;
      auto [property, result_type] = properties[index];
      REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_CONTINUE);

      switch (result_type) {
        case CONTEXT_TYPE_BYTE:
          codec.decoder.data = byte_bytes;
          codec.decoder.data_length = 1;
          for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
            byte = codec.decoder.data[codec.decoder.data_parsed];
            result = mqtt_properties_emit(&codec, byte);
            REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
          }
          REQUIRE(context.result.byte == 0x01);
          break;
        case CONTEXT_TYPE_INT2:
          codec.decoder.data = int2_bytes;
          codec.decoder.data_length = 2;
          for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
            byte = codec.decoder.data[codec.decoder.data_parsed];
            result = mqtt_properties_emit(&codec, byte);
            REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
          }
          REQUIRE(context.result.int2 == MQTT_MAX_INT2);
          break;
        case CONTEXT_TYPE_INT4:
          codec.decoder.data = int4_bytes;
          codec.decoder.data_length = 4;
          for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
            byte = codec.decoder.data[codec.decoder.data_parsed];
            result = mqtt_properties_emit(&codec, byte);
            REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
          }
          REQUIRE(context.result.int4 == MQTT_MAX_INT4);
          break;
        case CONTEXT_TYPE_INTV:
          codec.decoder.data = intv_bytes;
          codec.decoder.data_length = 4;
          for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
            byte = codec.decoder.data[codec.decoder.data_parsed];
            result = mqtt_properties_emit(&codec, byte);
            REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
          }
          REQUIRE(context.result.intv == MQTT_MAX_INTV);
          break;
        case CONTEXT_TYPE_BINARY:
          codec.decoder.data = binary_bytes;
          codec.decoder.data_length = 6;
          for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
            byte = codec.decoder.data[codec.decoder.data_parsed];
            result = mqtt_properties_emit(&codec, byte);
            REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
          }
          for (size_t index = 0; index < codec.decoder.data_length; index++) {
            REQUIRE(context.result.binary.data[index] == codec.decoder.data[index + 2]);
          }
          REQUIRE(context.result.binary.length == codec.decoder.data_length - 2);
          break;
        case CONTEXT_TYPE_UTF8_STRING:
          codec.decoder.data = utf8_string_bytes;
          codec.decoder.data_length = 15;
          for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
            byte = codec.decoder.data[codec.decoder.data_parsed];
            result = mqtt_properties_emit(&codec, byte);
            REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
          }
          for (size_t index = 0; index < 13; index++) {
            REQUIRE(context.result.utf8_string.data[index] == codec.decoder.data[index + 2]);
          }
          REQUIRE(context.result.utf8_string.length == 13);
          break;
        case CONTEXT_TYPE_UTF8_STRING_PAIR:
          codec.decoder.data = utf8_string_pair_bytes;
          codec.decoder.data_length = 30;
          for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
            byte = codec.decoder.data[codec.decoder.data_parsed];
            result = mqtt_properties_emit(&codec, byte);
            REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
            if (codec.decoder.data_parsed == 14) {
              for (size_t index = 0; index < 13; index++) {
                REQUIRE(context.result.utf8_string.data[index] == codec.decoder.data[index + 2]);
              }
              REQUIRE(context.result.utf8_string.length == 13);
            }
          }
          for (size_t index = 0; index < 13; index++) {
            REQUIRE(context.result.utf8_string.data[index] == codec.decoder.data[index + 2 + 15]);
          }
          REQUIRE(context.result.utf8_string.length == 13);
          break;
        default:
          break;
      }
      if (result_type == CONTEXT_TYPE_UTF8_STRING_PAIR) {
        REQUIRE(context.called == called + 2);
        REQUIRE(context.type == CONTEXT_TYPE_UTF8_STRING);
      } else {
        REQUIRE(context.called == called + 1);
        REQUIRE(context.type == result_type);
      }
      if (index == 26) {
        REQUIRE(result == MQTT_RESULT_DONE);
      } else {
        REQUIRE(result == MQTT_RESULT_IGNORE);
      }
    }
  }

  SECTION("emits only allowed properties") {
    auto [property, result_type] = GENERATE(table<mqtt_property_identifier, context_type>({
        { MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL, CONTEXT_TYPE_INT4 },
        { MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA, CONTEXT_TYPE_BINARY },
        { MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER, CONTEXT_TYPE_INTV },
        { MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL, CONTEXT_TYPE_INT4 },
        { MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE, CONTEXT_TYPE_INT2 },
        { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA, CONTEXT_TYPE_BINARY },
        { MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL, CONTEXT_TYPE_INT4 },
        { MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_REASON_STRING, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM, CONTEXT_TYPE_INT2 },
        { MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM, CONTEXT_TYPE_INT2 },
        { MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS, CONTEXT_TYPE_INT2 },
        { MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY, CONTEXT_TYPE_UTF8_STRING_PAIR },
        { MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE, CONTEXT_TYPE_INT4 },
        { MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE, CONTEXT_TYPE_BYTE } //
    }));

    codec.decoder.allowed_properties = ~((uint64_t)1u << (uint64_t)property);
    codec.decoder.properties_length = 1;
    REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  }

  SECTION("handles callbacks that do not exist") {

    mqtt_codec_settings_init(&settings);
    auto [property, result_type] = GENERATE(table<mqtt_property_identifier, context_type>({
      { MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR, CONTEXT_TYPE_BYTE },
      { MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL, CONTEXT_TYPE_INT4 },
      { MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE, CONTEXT_TYPE_UTF8_STRING },
      { MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC, CONTEXT_TYPE_UTF8_STRING },
      { MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA, CONTEXT_TYPE_BINARY },
      { MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER, CONTEXT_TYPE_INTV },
      { MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL, CONTEXT_TYPE_INT4 },
      { MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER, CONTEXT_TYPE_UTF8_STRING },
      { MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE, CONTEXT_TYPE_INT2 },
      { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD, CONTEXT_TYPE_UTF8_STRING },
      { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA, CONTEXT_TYPE_BINARY },
      { MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION, CONTEXT_TYPE_BYTE },
      { MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL, CONTEXT_TYPE_INT4 },
      { MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION, CONTEXT_TYPE_BYTE },
      { MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION, CONTEXT_TYPE_UTF8_STRING },
      { MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE, CONTEXT_TYPE_UTF8_STRING },
      { MQTT_PROPERTY_IDENTIFIER_REASON_STRING, CONTEXT_TYPE_UTF8_STRING },
      { MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM, CONTEXT_TYPE_INT2 },
      { MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM, CONTEXT_TYPE_INT2 },
      { MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS, CONTEXT_TYPE_INT2 },
      { MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS, CONTEXT_TYPE_BYTE },
      { MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE, CONTEXT_TYPE_BYTE },
      { MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY, CONTEXT_TYPE_UTF8_STRING_PAIR },
      { MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE, CONTEXT_TYPE_INT4 },
      { MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE, CONTEXT_TYPE_BYTE },
      { MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE, CONTEXT_TYPE_BYTE },
      { MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE, CONTEXT_TYPE_BYTE } //
    }));

    codec.decoder.allowed_properties = (uint64_t)1u << (uint64_t)property;
    codec.decoder.properties_length = 1;
    switch (result_type) {
      case CONTEXT_TYPE_BYTE:
        codec.decoder.properties_length += 1;
        break;
      case CONTEXT_TYPE_INT2:
        codec.decoder.properties_length += 2;
        break;
      case CONTEXT_TYPE_INT4:
      case CONTEXT_TYPE_INTV:
        codec.decoder.properties_length += 4;
        break;
      case CONTEXT_TYPE_BINARY:
        codec.decoder.properties_length += 6;
        break;
      case CONTEXT_TYPE_UTF8_STRING:
        codec.decoder.properties_length += 15;
        break;
      case CONTEXT_TYPE_UTF8_STRING_PAIR:
        codec.decoder.properties_length += 30;
        break;
      default:
        break;
    }
    REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_CONTINUE);

    if (property == MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA) {
      codec.decoder.seen_properties |= (uint64_t)1u<< (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD;
    }

    switch (result_type) {
      case CONTEXT_TYPE_BYTE:
        codec.decoder.data = byte_bytes;
        codec.decoder.data_length = 1;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
        break;
      case CONTEXT_TYPE_INT2:
        codec.decoder.data = int2_bytes;
        codec.decoder.data_length = 2;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
        break;
      case CONTEXT_TYPE_INT4:
        codec.decoder.data = int4_bytes;
        codec.decoder.data_length = 4;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
        break;
      case CONTEXT_TYPE_INTV:
        codec.decoder.data = intv_bytes;
        codec.decoder.data_length = 4;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
        break;
      case CONTEXT_TYPE_BINARY:
        codec.decoder.data = binary_bytes;
        codec.decoder.data_length = 6;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
        break;
      case CONTEXT_TYPE_UTF8_STRING:
        codec.decoder.data = utf8_string_bytes;
        codec.decoder.data_length = 15;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
        break;
      case CONTEXT_TYPE_UTF8_STRING_PAIR:
        codec.decoder.data = utf8_string_pair_bytes;
        codec.decoder.data_length = 30;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
        }
        break;
      default:
        break;
    }
    REQUIRE(context.called == 0);
    REQUIRE(result == MQTT_RESULT_DONE);
  }

  SECTION("should not be called if there are no properties") {
    auto [property, result_type] = GENERATE(table<mqtt_property_identifier, context_type>({
        { MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL, CONTEXT_TYPE_INT4 },
        { MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA, CONTEXT_TYPE_BINARY },
        { MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER, CONTEXT_TYPE_INTV },
        { MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL, CONTEXT_TYPE_INT4 },
        { MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE, CONTEXT_TYPE_INT2 },
        { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA, CONTEXT_TYPE_BINARY },
        { MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL, CONTEXT_TYPE_INT4 },
        { MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_REASON_STRING, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM, CONTEXT_TYPE_INT2 },
        { MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM, CONTEXT_TYPE_INT2 },
        { MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS, CONTEXT_TYPE_INT2 },
        { MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY, CONTEXT_TYPE_UTF8_STRING_PAIR },
        { MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE, CONTEXT_TYPE_INT4 },
        { MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE, CONTEXT_TYPE_BYTE } //
    }));
    codec.decoder.allowed_properties = ~(uint64_t)0;
    codec.decoder.properties_length = 0;
    REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_ERROR);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_UNSPECIFIED_ERROR);
  }

  SECTION("aborts with an error if a property is not allowed at all") {
    SECTION("Spec: It is a Protocol Error to include Authentication Data if there is no Authentication Method") {
      SECTION("in order") {

        property properties[2] = {
            { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD, CONTEXT_TYPE_UTF8_STRING },
            { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA, CONTEXT_TYPE_BINARY } //
        };
        codec.decoder.allowed_properties = ~(uint64_t)0;
        codec.decoder.properties_length = 0;

        for (size_t index = 0; index < 2; index++) {
          auto [property, result_type] = properties[index];
          codec.decoder.properties_length += 1;
          switch (result_type) {

            case CONTEXT_TYPE_BINARY:
              codec.decoder.properties_length += 6;
              break;
            case CONTEXT_TYPE_UTF8_STRING:
              codec.decoder.properties_length += 15;
              break;
            default:
              break;
          }
        }

        for (size_t index = 0; index < 2; index++) {

          size_t called = context.called;
          auto [property, result_type] = properties[index];
          REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_CONTINUE);

          switch (result_type) {
            case CONTEXT_TYPE_BINARY:
              codec.decoder.data = binary_bytes;
              codec.decoder.data_length = 6;
              for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
                byte = codec.decoder.data[codec.decoder.data_parsed];
                result = mqtt_properties_emit(&codec, byte);
                REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
              }
              for (size_t index = 0; index < codec.decoder.data_length; index++) {
                REQUIRE(context.result.binary.data[index] == codec.decoder.data[index + 2]);
              }
              REQUIRE(context.result.binary.length == codec.decoder.data_length - 2);
              break;
            case CONTEXT_TYPE_UTF8_STRING:
              codec.decoder.data = utf8_string_bytes;
              codec.decoder.data_length = 15;
              for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
                byte = codec.decoder.data[codec.decoder.data_parsed];
                result = mqtt_properties_emit(&codec, byte);
                REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
              }
              for (size_t index = 0; index < 13; index++) {
                REQUIRE(context.result.utf8_string.data[index] == codec.decoder.data[index + 2]);
              }
              REQUIRE(context.result.utf8_string.length == 13);
              break;
            default:
              break;
          }
          REQUIRE(context.called == called + 1);
          REQUIRE(context.type == result_type);
          if (index == 1) {
            REQUIRE(result == MQTT_RESULT_DONE);
          } else {
            REQUIRE(result == MQTT_RESULT_IGNORE);
          }
        }
      }
      SECTION("out of order") {
        property properties[2] = {
            { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA, CONTEXT_TYPE_BINARY },
            { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD, CONTEXT_TYPE_UTF8_STRING } //
        };
        codec.decoder.allowed_properties = ~(uint64_t)0;
        codec.decoder.properties_length = 0;

        for (size_t index = 0; index < 2; index++) {
          auto [property, result_type] = properties[index];
          codec.decoder.properties_length += 1;
          switch (result_type) {

            case CONTEXT_TYPE_BINARY:
              codec.decoder.properties_length += 6;
              break;
            case CONTEXT_TYPE_UTF8_STRING:
              codec.decoder.properties_length += 15;
              break;
            default:
              break;
          }
        }

        for (size_t index = 0; index < 2; index++) {

          size_t called = context.called;
          auto [property, result_type] = properties[index];
          REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_CONTINUE);

          switch (result_type) {
            case CONTEXT_TYPE_BINARY:
              codec.decoder.data = binary_bytes;
              codec.decoder.data_length = 6;
              for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
                byte = codec.decoder.data[codec.decoder.data_parsed];
                result = mqtt_properties_emit(&codec, byte);
                REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
              }
              for (size_t index = 0; index < codec.decoder.data_length; index++) {
                REQUIRE(context.result.binary.data[index] == codec.decoder.data[index + 2]);
              }
              REQUIRE(context.result.binary.length == codec.decoder.data_length - 2);
              break;
            case CONTEXT_TYPE_UTF8_STRING:
              codec.decoder.data = utf8_string_bytes;
              codec.decoder.data_length = 15;
              for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
                byte = codec.decoder.data[codec.decoder.data_parsed];
                result = mqtt_properties_emit(&codec, byte);
                REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
              }
              for (size_t index = 0; index < 13; index++) {
                REQUIRE(context.result.utf8_string.data[index] == codec.decoder.data[index + 2]);
              }
              REQUIRE(context.result.utf8_string.length == 13);
              break;
            default:
              break;
          }
          REQUIRE(context.called == called + 1);
          REQUIRE(context.type == result_type);
          if (index == 1) {
            REQUIRE(result == MQTT_RESULT_DONE);
          } else {
            REQUIRE(result == MQTT_RESULT_IGNORE);
          }
        }
      }
      SECTION("missing") {
        codec.decoder.allowed_properties = ((uint64_t)1u << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD) |
                                           ((uint64_t)1u << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA);
        codec.decoder.properties_length = 7;
        REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA) == MQTT_RESULT_CONTINUE);
        codec.decoder.data = binary_bytes;
        codec.decoder.data_length = 5;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
        byte = codec.decoder.data[5];
        result = mqtt_properties_emit(&codec, byte);
        REQUIRE(result == MQTT_RESULT_ERROR);
        REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
      }
    }
  }

  SECTION("aborts with an error if a property is required") {
    SECTION("Spec: [In an Auth packet] it is a Protocol Error to omit the Authentication Method") {
      codec.decoder.packet.header.type = MQTT_PACKET_TYPE_AUTH;
      SECTION("not missing") {
        codec.decoder.allowed_properties = (uint64_t)1u << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD;
        codec.decoder.properties_length = 16;
        REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD) == MQTT_RESULT_CONTINUE);
        codec.decoder.data = utf8_string_bytes;
        codec.decoder.data_length = 15;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
        REQUIRE(result == MQTT_RESULT_DONE);
      }
      SECTION("missing") {
        codec.decoder.allowed_properties = (uint64_t)1u << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING;
        codec.decoder.properties_length = 16;
        REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) == MQTT_RESULT_CONTINUE);
        codec.decoder.data = utf8_string_bytes;
        codec.decoder.data_length = 15;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          if (codec.decoder.data_parsed == 14) {
            REQUIRE(result == MQTT_RESULT_ERROR);
            REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
          } else {
            REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
          }
        }
      }
    }
  }

  SECTION("aborts with an error if a property is not allowed more than once") {
    SECTION("multiple user properties are always allowed") {
      codec.decoder.allowed_properties = (uint64_t)1u << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY;
      codec.decoder.properties_length = (1 + 30) * 2;
      for (size_t x = 0; x < 2; x++) {
        REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY) == MQTT_RESULT_CONTINUE);
        codec.decoder.data = utf8_string_pair_bytes;
        codec.decoder.data_length = 30;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
      }
      REQUIRE(result == MQTT_RESULT_DONE);
    }
    SECTION("multiple subscription identifiers are allowed in publish packets") {
      codec.decoder.packet.header.type = MQTT_PACKET_TYPE_PUBLISH;
      codec.decoder.allowed_properties = (uint64_t)1u << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER;
      codec.decoder.properties_length = (1 + 4) * 2;
      for (size_t x = 0; x < 2; x++) {
        REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER) == MQTT_RESULT_CONTINUE);
        codec.decoder.data = intv_bytes;
        codec.decoder.data_length = 4;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
      }
      REQUIRE(result == MQTT_RESULT_DONE);
    }
    SECTION("all other scenarios are not allowed") {
      auto [property, result_type] = GENERATE(table<mqtt_property_identifier, context_type>({
          { MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR, CONTEXT_TYPE_BYTE },
          { MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL, CONTEXT_TYPE_INT4 },
          { MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE, CONTEXT_TYPE_UTF8_STRING },
          { MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC, CONTEXT_TYPE_UTF8_STRING },
          { MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA, CONTEXT_TYPE_BINARY },
          { MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER, CONTEXT_TYPE_INTV },
          { MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL, CONTEXT_TYPE_INT4 },
          { MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER, CONTEXT_TYPE_UTF8_STRING },
          { MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE, CONTEXT_TYPE_INT2 },
          { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD, CONTEXT_TYPE_UTF8_STRING },
          { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA, CONTEXT_TYPE_BINARY },
          { MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION, CONTEXT_TYPE_BYTE },
          { MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL, CONTEXT_TYPE_INT4 },
          { MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION, CONTEXT_TYPE_BYTE },
          { MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION, CONTEXT_TYPE_UTF8_STRING },
          { MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE, CONTEXT_TYPE_UTF8_STRING },
          { MQTT_PROPERTY_IDENTIFIER_REASON_STRING, CONTEXT_TYPE_UTF8_STRING },
          { MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM, CONTEXT_TYPE_INT2 },
          { MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM, CONTEXT_TYPE_INT2 },
          { MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS, CONTEXT_TYPE_INT2 },
          { MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS, CONTEXT_TYPE_BYTE },
          { MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE, CONTEXT_TYPE_BYTE },
          { MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE, CONTEXT_TYPE_INT4 },
          { MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE, CONTEXT_TYPE_BYTE },
          { MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE, CONTEXT_TYPE_BYTE },
          { MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE, CONTEXT_TYPE_BYTE } //
      }));

      codec.decoder.allowed_properties = (uint64_t)1u << (uint64_t)property;
      codec.decoder.properties_length = 1;
      switch (result_type) {
        case CONTEXT_TYPE_BYTE:
          codec.decoder.properties_length += 1;
          break;
        case CONTEXT_TYPE_INT2:
          codec.decoder.properties_length += 2;
          break;
        case CONTEXT_TYPE_INT4:
        case CONTEXT_TYPE_INTV:
          codec.decoder.properties_length += 4;
          break;
        case CONTEXT_TYPE_BINARY:
          codec.decoder.properties_length += 6;
          break;
        case CONTEXT_TYPE_UTF8_STRING:
          codec.decoder.properties_length += 15;
          break;
        case CONTEXT_TYPE_UTF8_STRING_PAIR:
          codec.decoder.properties_length += 30;
          break;
        default:
          break;
      }
      codec.decoder.properties_length*= 2;

      if (property == MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA) {
        codec.decoder.seen_properties |= (uint64_t)1u<< (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD;
      }
      for (size_t x = 0; x < 2; x++) {
        result = mqtt_properties_emit(&codec, (mqtt_byte)property);
        if (x == 0) {
          REQUIRE(result == MQTT_RESULT_CONTINUE);
        } else {
          REQUIRE(result == MQTT_RESULT_ERROR);
          REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
          break;
        }

        switch (result_type) {
          case CONTEXT_TYPE_BYTE:
            codec.decoder.data = byte_bytes;
            codec.decoder.data_length = 1;
            for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
              byte = codec.decoder.data[codec.decoder.data_parsed];
              result = mqtt_properties_emit(&codec, byte);
              REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
            }
            REQUIRE(context.result.byte == 0x01);
            break;
          case CONTEXT_TYPE_INT2:
            codec.decoder.data = int2_bytes;
            codec.decoder.data_length = 2;
            for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
              byte = codec.decoder.data[codec.decoder.data_parsed];
              result = mqtt_properties_emit(&codec, byte);
              REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
            }
            REQUIRE(context.result.int2 == MQTT_MAX_INT2);
            break;
          case CONTEXT_TYPE_INT4:
            codec.decoder.data = int4_bytes;
            codec.decoder.data_length = 4;
            for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
              byte = codec.decoder.data[codec.decoder.data_parsed];
              result = mqtt_properties_emit(&codec, byte);
              REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
            }
            REQUIRE(context.result.int4 == MQTT_MAX_INT4);
            break;
          case CONTEXT_TYPE_INTV:
            codec.decoder.data = intv_bytes;
            codec.decoder.data_length = 4;
            for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
              byte = codec.decoder.data[codec.decoder.data_parsed];
              result = mqtt_properties_emit(&codec, byte);
              REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
            }
            REQUIRE(context.result.intv == MQTT_MAX_INTV);
            break;
          case CONTEXT_TYPE_BINARY:
            codec.decoder.data = binary_bytes;
            codec.decoder.data_length = 6;
            for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
              byte = codec.decoder.data[codec.decoder.data_parsed];
              result = mqtt_properties_emit(&codec, byte);
              REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
            }
            for (size_t index = 0; index < codec.decoder.data_length; index++) {
              REQUIRE(context.result.binary.data[index] == codec.decoder.data[index + 2]);
            }
            REQUIRE(context.result.binary.length == codec.decoder.data_length - 2);
            break;
          case CONTEXT_TYPE_UTF8_STRING:
            codec.decoder.data = utf8_string_bytes;
            codec.decoder.data_length = 15;
            for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
              byte = codec.decoder.data[codec.decoder.data_parsed];
              result = mqtt_properties_emit(&codec, byte);
              REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
            }
            for (size_t index = 0; index < 13; index++) {
              REQUIRE(context.result.utf8_string.data[index] == codec.decoder.data[index + 2]);
            }
            REQUIRE(context.result.utf8_string.length == codec.decoder.data_length - 2);
            break;
          default:
            break;
        }
        if (x == 0) {
          REQUIRE(context.called == 1);
          REQUIRE(context.type == result_type);
          REQUIRE(result == MQTT_RESULT_IGNORE);
        }
      }
    }
  }

  SECTION("aborts with an error if a property has an invalid value") {

    SECTION("Spec: some byte properties are booleans (only 0 or 1)") {
      auto property = GENERATE(
          MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION,
          MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION,
          MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR,
          MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS,
          MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE,
          MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE,
          MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE,
          MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE
          );
      mqtt_byte byte_bytes[1] = {0x2};
      codec.decoder.allowed_properties = (uint64_t)1u << (uint64_t)property;
      codec.decoder.properties_length = 1 + 1;
      REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_CONTINUE);
      codec.decoder.data = byte_bytes;
      codec.decoder.data_length = 1;
      for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
        byte = codec.decoder.data[codec.decoder.data_parsed];
        result = mqtt_properties_emit(&codec, byte);
      }
      REQUIRE(result == MQTT_RESULT_ERROR);
      REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
    }

    SECTION("Spec: Some int2s cannot be 0") {
      auto property = GENERATE(
          MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM,
          MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS
      );
      mqtt_byte int2_bytes[2] = {0, 0};
      codec.decoder.allowed_properties = (uint64_t)1u << (uint64_t)property;
      codec.decoder.properties_length = 1 + 2;
      REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_CONTINUE);
      codec.decoder.data = int2_bytes;
      codec.decoder.data_length = 2;
      for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
        byte = codec.decoder.data[codec.decoder.data_parsed];
        result = mqtt_properties_emit(&codec, byte);
      }
      REQUIRE(result == MQTT_RESULT_ERROR);
      REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
    }

    SECTION("Spec: Maximum Packet Size cannot be 0") {
      mqtt_byte int4_bytes[4] = {0, 0, 0, 0};
      codec.decoder.allowed_properties = (uint64_t)1u << (uint64_t)MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE;
      codec.decoder.properties_length = 1 + 4;
      REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE) == MQTT_RESULT_CONTINUE);
      codec.decoder.data = int4_bytes;
      codec.decoder.data_length = 4;
      for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
        byte = codec.decoder.data[codec.decoder.data_parsed];
        result = mqtt_properties_emit(&codec, byte);
      }
      REQUIRE(result == MQTT_RESULT_ERROR);
      REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
    }

    SECTION("Spec: Subscription Identifier cannot be 0") {
      mqtt_byte intv_bytes[1] = {0};
      codec.decoder.allowed_properties = (uint64_t)1u << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER;
      codec.decoder.properties_length = 1 + 1;
      REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER) == MQTT_RESULT_CONTINUE);
      codec.decoder.data = intv_bytes;
      codec.decoder.data_length = 1;
      for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
        byte = codec.decoder.data[codec.decoder.data_parsed];
        result = mqtt_properties_emit(&codec, byte);
      }
      REQUIRE(result == MQTT_RESULT_ERROR);
      REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
    }

    SECTION("Spec: Response Topic MUST NOT contain wildcard characters [MQTT-3.3.2-14]") {
      mqtt_byte utf8_string_bytes[5] = {
          0, 0x3,                                // length
          'f', MQTT_TOPIC_SEPARATOR,             // f/
          MQTT_TOPIC_WILDCARD_SINGLE_LEVEL       // +
      };
      codec.decoder.allowed_properties = (uint64_t)1u << (uint64_t)MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC;
      codec.decoder.properties_length = 1 + 5;
      REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC) == MQTT_RESULT_CONTINUE);
      codec.decoder.data = utf8_string_bytes;
      codec.decoder.data_length = 5;
      for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
        byte = codec.decoder.data[codec.decoder.data_parsed];
        result = mqtt_properties_emit(&codec, byte);
      }
      REQUIRE(result == MQTT_RESULT_ERROR);
    }
  }

  SECTION("aborts with an error if the reported property length is smaller than the actual properties") {
    codec.decoder.allowed_properties = (uint64_t)1u << (uint64_t)MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE;
    codec.decoder.properties_length = (1 + 15) - 5; // less
    REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE) == MQTT_RESULT_CONTINUE);
    codec.decoder.data = utf8_string_bytes;
    codec.decoder.data_length = 15 - 5;
    for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
      byte = codec.decoder.data[codec.decoder.data_parsed];
      result = mqtt_properties_emit(&codec, byte);
    }
    REQUIRE(result == MQTT_RESULT_ERROR);
  }

  SECTION("aborts with an error if any emitters return an error") {

    settings.on_property_payload_format_indicator = error_byte_callback;
    settings.on_property_message_expiry_interval = error_int4_callback;
    settings.on_property_content_type = error_utf8_string_callback;
    settings.on_property_response_topic = error_utf8_string_callback;
    settings.on_property_correlation_data = error_binary_callback;
    settings.on_property_subscription_identifier = error_intv_callback;
    settings.on_property_session_expiry_interval = error_int4_callback;
    settings.on_property_assigned_client_identifier = error_utf8_string_callback;
    settings.on_property_server_keep_alive = error_int2_callback;
    settings.on_property_authentication_method = error_utf8_string_callback;
    settings.on_property_authentication_data = error_binary_callback;
    settings.on_property_request_problem_information = error_byte_callback;
    settings.on_property_will_delay_interval = error_int4_callback;
    settings.on_property_request_response_information = error_byte_callback;
    settings.on_property_response_information = error_utf8_string_callback;
    settings.on_property_server_reference = error_utf8_string_callback;
    settings.on_property_reason_string = error_utf8_string_callback;
    settings.on_property_receive_maximum = error_int2_callback;
    settings.on_property_topic_alias_maximum = error_int2_callback;
    settings.on_property_topic_alias = error_int2_callback;
    settings.on_property_maximum_qos = error_byte_callback;
    settings.on_property_retain_available = error_byte_callback;
    settings.on_property_user_property_name = error_utf8_string_callback;
    settings.on_property_user_property_value = error_utf8_string_callback;
    settings.on_property_maximum_packet_size = error_int4_callback;
    settings.on_property_wildcard_subscription_available = error_byte_callback;
    settings.on_property_subscription_identifier_available = error_byte_callback;
    settings.on_property_shared_subscription_available = error_byte_callback;

    auto [property, result_type] = GENERATE(table<mqtt_property_identifier, context_type>({
                                                                                              { MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR, CONTEXT_TYPE_BYTE },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL, CONTEXT_TYPE_INT4 },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE, CONTEXT_TYPE_UTF8_STRING },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC, CONTEXT_TYPE_UTF8_STRING },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA, CONTEXT_TYPE_BINARY },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER, CONTEXT_TYPE_INTV },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL, CONTEXT_TYPE_INT4 },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER, CONTEXT_TYPE_UTF8_STRING },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE, CONTEXT_TYPE_INT2 },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD, CONTEXT_TYPE_UTF8_STRING },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA, CONTEXT_TYPE_BINARY },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION, CONTEXT_TYPE_BYTE },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL, CONTEXT_TYPE_INT4 },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION, CONTEXT_TYPE_BYTE },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION, CONTEXT_TYPE_UTF8_STRING },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE, CONTEXT_TYPE_UTF8_STRING },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_REASON_STRING, CONTEXT_TYPE_UTF8_STRING },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM, CONTEXT_TYPE_INT2 },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM, CONTEXT_TYPE_INT2 },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS, CONTEXT_TYPE_INT2 },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS, CONTEXT_TYPE_BYTE },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE, CONTEXT_TYPE_BYTE },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY, CONTEXT_TYPE_UTF8_STRING_PAIR },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE, CONTEXT_TYPE_INT4 },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE, CONTEXT_TYPE_BYTE },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE, CONTEXT_TYPE_BYTE },
                                                                                              { MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE, CONTEXT_TYPE_BYTE } //
                                                                                          }));

    codec.decoder.allowed_properties = (uint64_t)1u << (uint64_t)property;
    codec.decoder.properties_length = 1;
    switch (result_type) {
      case CONTEXT_TYPE_BYTE:
        codec.decoder.properties_length += 1;
        break;
      case CONTEXT_TYPE_INT2:
        codec.decoder.properties_length += 2;
        break;
      case CONTEXT_TYPE_INT4:
      case CONTEXT_TYPE_INTV:
        codec.decoder.properties_length += 4;
        break;
      case CONTEXT_TYPE_BINARY:
        codec.decoder.properties_length += 6;
        break;
      case CONTEXT_TYPE_UTF8_STRING:
        codec.decoder.properties_length += 15;
        break;
      case CONTEXT_TYPE_UTF8_STRING_PAIR:
        codec.decoder.properties_length += 30;
        break;
      default:
        break;
    }
    REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_CONTINUE);

    if (property == MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA) {
      codec.decoder.seen_properties |= (uint64_t)1u<< (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD;
    }
    switch (result_type) {
      case CONTEXT_TYPE_BYTE:
        codec.decoder.data = byte_bytes;
        codec.decoder.data_length = 1;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
        }
        break;
      case CONTEXT_TYPE_INT2:
        codec.decoder.data = int2_bytes;
        codec.decoder.data_length = 2;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
        }
        break;
      case CONTEXT_TYPE_INT4:
        codec.decoder.data = int4_bytes;
        codec.decoder.data_length = 4;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
        }
        break;
      case CONTEXT_TYPE_INTV:
        codec.decoder.data = intv_bytes;
        codec.decoder.data_length = 4;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
        }
        break;
      case CONTEXT_TYPE_BINARY:
        codec.decoder.data = binary_bytes;
        codec.decoder.data_length = 6;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
        }
        break;
      case CONTEXT_TYPE_UTF8_STRING:
        codec.decoder.data = utf8_string_bytes;
        codec.decoder.data_length = 15;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
        }
        break;
      case CONTEXT_TYPE_UTF8_STRING_PAIR:
        codec.decoder.data = utf8_string_pair_bytes;
        codec.decoder.data_length = 15;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
        }
        break;
      default:
        break;
    }
    REQUIRE(result == MQTT_RESULT_ERROR);
  }
}