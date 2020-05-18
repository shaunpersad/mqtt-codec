#include "test_properties.h"

#include "../_catch/catch.hpp"

static mqtt_byte byte_bytes[1] = { 0x01 };                              // 1
static mqtt_byte int2_bytes[2] = { 0xFF, 0xFF };                        // max int2
static mqtt_byte int4_bytes[4] = { 0xFF, 0xFF, 0xFF, 0xFF };            // max int4
static mqtt_byte intv_bytes[4] = { 0xFF, 0xFF, 0xFF, 0x7F };            // max intv
static mqtt_byte binary_bytes[6] = { 0, 0x04, 0x01, 0x02, 0x03, 0x04 }; // 1234
// clang-format off
static mqtt_byte utf8_string_bytes[15] = {
    0, 0xD,                                 // length
    0x24, MQTT_TOPIC_SEPARATOR,             // $/
    0xC2, 0xA2, MQTT_TOPIC_SEPARATOR,       // ¢/
    0xE2, 0x82, 0xAC, MQTT_TOPIC_SEPARATOR, // €/
    0xF0, 0x90, 0x8D, 0x88                  // 𐍈
};
static mqtt_byte utf8_string_pair_bytes[30] = {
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

mqtt_result test_properties(mqtt_codec *codec,
    const mqtt_property_identifier *properties,
    size_t num_properties,
    mqtt_decoder_state fn,
    int test_context,
    int is_success) {
  context_type properties_to_types[MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE + 1] = {};
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR] = CONTEXT_TYPE_BYTE;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA] = CONTEXT_TYPE_BINARY;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA] = CONTEXT_TYPE_BINARY;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE] = CONTEXT_TYPE_UTF8_STRING;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC] = CONTEXT_TYPE_UTF8_STRING;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER] = CONTEXT_TYPE_INTV;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL] = CONTEXT_TYPE_INT4;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL] = CONTEXT_TYPE_INT4;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER] = CONTEXT_TYPE_UTF8_STRING;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE] = CONTEXT_TYPE_INT2;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD] = CONTEXT_TYPE_UTF8_STRING;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION] = CONTEXT_TYPE_BYTE;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL] = CONTEXT_TYPE_INT4;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION] = CONTEXT_TYPE_BYTE;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION] = CONTEXT_TYPE_UTF8_STRING;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE] = CONTEXT_TYPE_UTF8_STRING;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_REASON_STRING] = CONTEXT_TYPE_UTF8_STRING;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM] = CONTEXT_TYPE_INT2;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM] = CONTEXT_TYPE_INT2;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS] = CONTEXT_TYPE_INT2;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS] = CONTEXT_TYPE_BYTE;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE] = CONTEXT_TYPE_BYTE;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY] = CONTEXT_TYPE_UTF8_STRING_PAIR;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE] = CONTEXT_TYPE_INT4;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE] = CONTEXT_TYPE_BYTE;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE] = CONTEXT_TYPE_BYTE;
  properties_to_types[MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE] = CONTEXT_TYPE_BYTE;

  codec->decoder.properties_length = 0;

  for (size_t index = 0; index < num_properties; index++) {
    mqtt_property_identifier property = properties[index];
    context_type result_type = properties_to_types[property];
    codec->decoder.properties_length += 1;
    switch (result_type) {
      case CONTEXT_TYPE_BYTE:
        codec->decoder.properties_length += 1;
        break;
      case CONTEXT_TYPE_INT2:
        codec->decoder.properties_length += 2;
        break;
      case CONTEXT_TYPE_INT4:
      case CONTEXT_TYPE_INTV:
        codec->decoder.properties_length += 4;
        break;
      case CONTEXT_TYPE_BINARY:
        codec->decoder.properties_length += 6;
        break;
      case CONTEXT_TYPE_UTF8_STRING:
        codec->decoder.properties_length += 15;
        break;
      case CONTEXT_TYPE_UTF8_STRING_PAIR:
        codec->decoder.properties_length += 30;
        break;
      default:
        break;
    }
  }

  auto *context = (codec_context *)codec->context;
  mqtt_property_identifier property;
  context_type result_type;
  mqtt_result result;
  mqtt_byte byte;
  size_t called;

  for (size_t index = 0; index < num_properties; index++) {

    property = properties[index];
    result_type = properties_to_types[property];
    called = context->called;
    result = fn(codec, (mqtt_byte)property);
    REQUIRE(result == MQTT_RESULT_CONTINUE);

    switch (result_type) {
      case CONTEXT_TYPE_BYTE:
        codec->decoder.data = byte_bytes;
        codec->decoder.data_length = 1;
        for (codec->decoder.data_parsed = 0; codec->decoder.data_parsed < codec->decoder.data_length;
             codec->decoder.data_parsed++) {
          byte = codec->decoder.data[codec->decoder.data_parsed];
          result = fn(codec, byte);
          if (is_success) {
            REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
          }
        }
        if (test_context) {
          REQUIRE(context->result.byte == 0x01);
        }
        break;
      case CONTEXT_TYPE_INT2:
        codec->decoder.data = int2_bytes;
        codec->decoder.data_length = 2;
        for (codec->decoder.data_parsed = 0; codec->decoder.data_parsed < codec->decoder.data_length;
             codec->decoder.data_parsed++) {
          byte = codec->decoder.data[codec->decoder.data_parsed];
          result = fn(codec, byte);
          if (is_success) {
            REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
          }
        }
        if (test_context) {
          REQUIRE(context->result.int2 == MQTT_MAX_INT2);
        }
        break;
      case CONTEXT_TYPE_INT4:
        codec->decoder.data = int4_bytes;
        codec->decoder.data_length = 4;
        for (codec->decoder.data_parsed = 0; codec->decoder.data_parsed < codec->decoder.data_length;
             codec->decoder.data_parsed++) {
          byte = codec->decoder.data[codec->decoder.data_parsed];
          result = fn(codec, byte);
          if (is_success) {
            REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
          }
        }
        if (test_context) {
          REQUIRE(context->result.int4 == MQTT_MAX_INT4);
        }
        break;
      case CONTEXT_TYPE_INTV:
        codec->decoder.data = intv_bytes;
        codec->decoder.data_length = 4;
        for (codec->decoder.data_parsed = 0; codec->decoder.data_parsed < codec->decoder.data_length;
             codec->decoder.data_parsed++) {
          byte = codec->decoder.data[codec->decoder.data_parsed];
          result = fn(codec, byte);
          if (is_success) {
            REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
          }
        }
        if (test_context) {
          REQUIRE(context->result.intv == MQTT_MAX_INTV);
        }
        break;
      case CONTEXT_TYPE_BINARY:
        codec->decoder.data = binary_bytes;
        codec->decoder.data_length = 6;
        for (codec->decoder.data_parsed = 0; codec->decoder.data_parsed < codec->decoder.data_length;
             codec->decoder.data_parsed++) {
          byte = codec->decoder.data[codec->decoder.data_parsed];
          result = fn(codec, byte);
          if (is_success) {
            REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
          }
        }
        if (test_context) {
          for (size_t index = 0; index < codec->decoder.data_length; index++) {
            REQUIRE(context->result.binary.data[index] == codec->decoder.data[index + 2]);
          }
          REQUIRE(context->result.binary.length == codec->decoder.data_length - 2);
        }
        break;
      case CONTEXT_TYPE_UTF8_STRING:
        codec->decoder.data = utf8_string_bytes;
        codec->decoder.data_length = 15;
        for (codec->decoder.data_parsed = 0; codec->decoder.data_parsed < codec->decoder.data_length;
             codec->decoder.data_parsed++) {
          byte = codec->decoder.data[codec->decoder.data_parsed];
          result = fn(codec, byte);
          if (is_success) {
            REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
          }
        }
        if (test_context) {
          for (size_t index = 0; index < 13; index++) {
            REQUIRE(context->result.utf8_string.data[index] == codec->decoder.data[index + 2]);
          }
          REQUIRE(context->result.utf8_string.length == 13);
        }
        break;
      case CONTEXT_TYPE_UTF8_STRING_PAIR:
        codec->decoder.data = utf8_string_pair_bytes;
        codec->decoder.data_length = 30;
        for (codec->decoder.data_parsed = 0; codec->decoder.data_parsed < codec->decoder.data_length;
             codec->decoder.data_parsed++) {
          byte = codec->decoder.data[codec->decoder.data_parsed];
          result = fn(codec, byte);
          if (is_success) {
            REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
          }
          if (test_context) {
            if (codec->decoder.data_parsed == 14) {
              for (size_t index = 0; index < 13; index++) {
                REQUIRE(context->result.utf8_string.data[index] == codec->decoder.data[index + 2]);
              }
              REQUIRE(context->result.utf8_string.length == 13);
            }
          }
        }
        if (test_context) {
          for (size_t index = 0; index < 13; index++) {
            REQUIRE(context->result.utf8_string.data[index] == codec->decoder.data[index + 2 + 15]);
          }
          REQUIRE(context->result.utf8_string.length == 13);
        }
        break;
      default:
        break;
    }
    if (test_context) {
      if (result_type == CONTEXT_TYPE_UTF8_STRING_PAIR) {
        REQUIRE(context->called == called + 2);
        REQUIRE(context->type == CONTEXT_TYPE_UTF8_STRING);
      } else {
        REQUIRE(context->called == called + 1);
        REQUIRE(context->type == result_type);
      }
    }
    if (is_success) {
      if (index == num_properties - 1) {
        REQUIRE(result == MQTT_RESULT_DONE);
      } else {
        REQUIRE(result == MQTT_RESULT_IGNORE);
      }
    } else {
      REQUIRE(result == MQTT_RESULT_ERROR);
    };
  }
  return result;
}

void set_allowed_properties(mqtt_codec *codec, const mqtt_property_identifier *properties, size_t num_properties) {
  codec->decoder.allowed_properties = 0;
  for (size_t index = 0; index < num_properties; index++) {
    mqtt_property_identifier property = properties[index];
    codec->decoder.allowed_properties |= ((uint64_t)1u << property);
  }
}