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
    { MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY, CONTEXT_TYPE_UTF8_STRING },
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
        { MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY, CONTEXT_TYPE_UTF8_STRING },
        { MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE, CONTEXT_TYPE_INT4 },
        { MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE, CONTEXT_TYPE_BYTE },
        { MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE, CONTEXT_TYPE_BYTE } //
    }));

    codec.decoder.allowed_properties = (uint64_t)1u << (uint64_t)property;
    codec.decoder.properties_length = 2; // 1 for the property byte
    REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_CONTINUE);

    switch (result_type) {
      case CONTEXT_TYPE_BYTE:
        codec.decoder.data = byte_bytes;
        codec.decoder.data_length = 1;
        codec.decoder.properties_length = codec.decoder.data_length;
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
        codec.decoder.properties_length = codec.decoder.data_length;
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
        codec.decoder.properties_length = codec.decoder.data_length;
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
        codec.decoder.properties_length = codec.decoder.data_length;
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
        codec.decoder.properties_length = codec.decoder.data_length;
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
        codec.decoder.properties_length = codec.decoder.data_length;
        for (codec.decoder.data_parsed = 0; codec.decoder.data_parsed < codec.decoder.data_length; codec.decoder.data_parsed++) {
          byte = codec.decoder.data[codec.decoder.data_parsed];
          result = mqtt_properties_emit(&codec, byte);
          REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
        }
        for (size_t index = 0; index < codec.decoder.data_length; index++) {
          REQUIRE(context.result.utf8_string.data[index] == codec.decoder.data[index + 2]);
        }
        REQUIRE(context.result.utf8_string.length == codec.decoder.data_length - 2);
        break;
      default:
        break;
    }
    REQUIRE(context.called == 1);
    REQUIRE(context.type == result_type);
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
        default:
          break;
      }
    }

    for (size_t index = 0; index < 27; index++) {

      auto [property, result_type] = properties[index];
      REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_CONTINUE);
      printf("property %X type %d\n", property, result_type);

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
          for (size_t index = 0; index < codec.decoder.data_length; index++) {
            REQUIRE(context.result.utf8_string.data[index] == codec.decoder.data[index + 2]);
          }
          REQUIRE(context.result.utf8_string.length == codec.decoder.data_length - 2);
          break;
        default:
          break;
      }
      REQUIRE(context.called == index + 1);
      REQUIRE(context.type == result_type);
//      REQUIRE(result == MQTT_RESULT_DONE || result == MQTT_RESULT_IGNORE);
    }
    REQUIRE(result == MQTT_RESULT_DONE);
  }

  SECTION("emits only allowed properties") {}

  SECTION("handles callbacks that do not exist") {}

  SECTION("properly completes if there are no properties") {}

  SECTION("resets its state between groups of properties") {}

  SECTION("aborts with an error if a property is not allowed at all") {

    SECTION("Spec: It is a Protocol Error to include Authentication Data if there is no Authentication Method") {}
  }

  SECTION("aborts with an error if a property is required") {
    SECTION("Spec: [In an Auth packet] it is a Protocol Error to omit the Authentication Method") {}
  }

  SECTION("aborts with an error if a property is not allowed more than once") {}

  SECTION("aborts with an error if a property has an invalid value") {
    SECTION("Response Topic must be a valid topic name") {}
    SECTION("Spec: Receive Maximum cannot be 0") {}
    SECTION("Spec: Maximum Packet Size cannot be 0") {}
    SECTION("Spec: Request Response Information can only be 0 or 1") {}
    SECTION("Spec: Request Problem Information can only be 0 or 1") {}
    SECTION("Spec: Payload Format Indicator can only be 0 or 1") {}
    SECTION("Spec: Maximum QoS can only be 0 or 1") {}
    SECTION("Spec: Retain Available can only be 0 or 1") {}
    SECTION("Spec: Wildcard Subscription Available can only be 0 or 1") {}
    SECTION("Spec: Subscription Identifiers Available can only be 0 or 1") {}
    SECTION("Spec: Shared Subscription Available can only be 0 or 1") {}
    SECTION("Spec: Topic Alias cannot be 0") {}
    SECTION("Spec: Response Topic MUST NOT contain wildcard characters [MQTT-3.3.2-14]") {}
    SECTION("Spec: Subscription Identifier cannot be 0") {}
  }

  SECTION("aborts with an error if the reported property length is smaller than the actual properties") {}

  SECTION("aborts with an error if the reported property length is larger than the actual properties") {}

  SECTION("aborts with an error if any emitters return an error") {}
}