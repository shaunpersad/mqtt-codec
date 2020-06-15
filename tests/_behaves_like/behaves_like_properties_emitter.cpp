#include "behaves_like_properties_emitter.h"

#include "../_catch/catch.hpp"

static mqtt_byte byte_bytes[2] = { 0, 0x01 };                              // 1
static mqtt_byte int2_bytes[3] = { 0, 0xFF, 0xFF };                        // max int2
static mqtt_byte int4_bytes[5] = { 0, 0xFF, 0xFF, 0xFF, 0xFF };            // max int4
static mqtt_byte intv_bytes[5] = { 0, 0xFF, 0xFF, 0xFF, 0x7F };            // max intv
static mqtt_byte binary_bytes[7] = { 0, 0, 0x04, 0x01, 0x02, 0x03, 0x04 }; // 1234
// clang-format off
static mqtt_byte utf8_string_bytes[16] = {
    0,
    0, 0xD,                                 // length
    0x24, MQTT_TOPIC_SEPARATOR,             // $/
    0xC2, 0xA2, MQTT_TOPIC_SEPARATOR,       // ¢/
    0xE2, 0x82, 0xAC, MQTT_TOPIC_SEPARATOR, // €/
    0xF0, 0x90, 0x8D, 0x88                  // 𐍈
};
static mqtt_byte utf8_string_pair_bytes[31] = {
    0,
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

spy_value_type value_type_for_property(mqtt_property_identifier property) {
  switch (property) {
    case MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR:
      return SPY_VALUE_TYPE_BYTE_PAYLOAD_FORMAT;
    case MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL:
      return SPY_VALUE_TYPE_INT4_ANY;
    case MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE:
      return SPY_VALUE_TYPE_UTF8_STRING_ANY;
    case MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC:
      return SPY_VALUE_TYPE_UTF8_STRING_TOPIC_NAME;
    case MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA:
      return SPY_VALUE_TYPE_BINARY;
    case MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER:
      return SPY_VALUE_TYPE_INTV_NON_ZERO;
    case MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL:
      return SPY_VALUE_TYPE_INT4_ANY;
    case MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER:
      return SPY_VALUE_TYPE_UTF8_STRING_ANY;
    case MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE:
      return SPY_VALUE_TYPE_INT2_ANY;
    case MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD:
      return SPY_VALUE_TYPE_UTF8_STRING_ANY;
    case MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA:
      return SPY_VALUE_TYPE_BINARY;
    case MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION:
      return SPY_VALUE_TYPE_BYTE_BOOLEAN;
    case MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL:
      return SPY_VALUE_TYPE_INT4_ANY;
    case MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION:
      return SPY_VALUE_TYPE_BYTE_BOOLEAN;
    case MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION:
      return SPY_VALUE_TYPE_UTF8_STRING_ANY;
    case MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE:
      return SPY_VALUE_TYPE_UTF8_STRING_ANY;
    case MQTT_PROPERTY_IDENTIFIER_REASON_STRING:
      return SPY_VALUE_TYPE_UTF8_STRING_ANY;
    case MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM:
      return SPY_VALUE_TYPE_INT2_NON_ZERO;
    case MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM:
      return SPY_VALUE_TYPE_INT2_ANY;
    case MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS:
      return SPY_VALUE_TYPE_INT2_NON_ZERO;
    case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS:
      return SPY_VALUE_TYPE_BYTE_BOOLEAN;
    case MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE:
      return SPY_VALUE_TYPE_BYTE_BOOLEAN;
    case MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY:
      return SPY_VALUE_TYPE_UTF8_STRING_PAIR;
    case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE:
      return SPY_VALUE_TYPE_INT4_NON_ZERO;
    case MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE:
      return SPY_VALUE_TYPE_BYTE_BOOLEAN;
    case MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE:
      return SPY_VALUE_TYPE_BYTE_BOOLEAN;
    case MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE:
      return SPY_VALUE_TYPE_BYTE_BOOLEAN;
  }
}

void set_properties_callbacks(mqtt_codec_settings *settings, mqtt_property_identifier *properties, size_t num_properties) {
  for (size_t index = 0; index < num_properties; index++) {
    mqtt_property_identifier property = properties[index];
    switch (property) {
      case MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR:
        settings->on_property_payload_format_indicator = spy_byte_payload_format_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL:
        settings->on_property_message_expiry_interval = spy_int4_any_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE:
        settings->on_property_content_type = spy_utf8_string_any_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC:
        settings->on_property_response_topic = spy_utf8_string_topic_name_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA:
        settings->on_property_correlation_data = spy_binary_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER:
        settings->on_property_subscription_identifier = spy_intv_non_zero_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL:
        settings->on_property_session_expiry_interval = spy_int4_any_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER:
        settings->on_property_assigned_client_identifier = spy_utf8_string_any_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE:
        settings->on_property_server_keep_alive = spy_int2_any_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD:
        settings->on_property_authentication_method = spy_utf8_string_any_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA:
        settings->on_property_authentication_data = spy_binary_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION:
        settings->on_property_request_problem_information = spy_byte_boolean_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL:
        settings->on_property_will_delay_interval = spy_int4_any_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION:
        settings->on_property_request_response_information = spy_byte_boolean_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION:
        settings->on_property_response_information = spy_utf8_string_any_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE:
        settings->on_property_server_reference = spy_utf8_string_any_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_REASON_STRING:
        settings->on_property_reason_string = spy_utf8_string_any_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM:
        settings->on_property_receive_maximum = spy_int2_non_zero_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM:
        settings->on_property_topic_alias_maximum = spy_int2_any_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS:
        settings->on_property_topic_alias = spy_int2_non_zero_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS:
        settings->on_property_maximum_qos = spy_byte_boolean_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE:
        settings->on_property_retain_available = spy_byte_boolean_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY:
        settings->on_property_user_property_name = spy_utf8_string_pair_name_callback;
        settings->on_property_user_property_value = spy_utf8_string_pair_value_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE:
        settings->on_property_maximum_packet_size = spy_int4_non_zero_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE:
        settings->on_property_wildcard_subscription_available = spy_byte_boolean_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE:
        settings->on_property_subscription_identifier_available = spy_byte_boolean_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE:
        settings->on_property_shared_subscription_available = spy_byte_boolean_callback;
        break;
    }
  }
}

void set_properties_error_callbacks(mqtt_codec_settings *settings, mqtt_property_identifier *properties, size_t num_properties) {
  for (size_t index = 0; index < num_properties; index++) {
    mqtt_property_identifier property = properties[index];
    switch (property) {
      case MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR:
        settings->on_property_payload_format_indicator = spy_byte_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL:
        settings->on_property_message_expiry_interval = spy_int4_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE:
        settings->on_property_content_type = spy_utf8_string_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC:
        settings->on_property_response_topic = spy_utf8_string_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA:
        settings->on_property_correlation_data = spy_binary_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER:
        settings->on_property_subscription_identifier = spy_intv_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL:
        settings->on_property_session_expiry_interval = spy_int4_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER:
        settings->on_property_assigned_client_identifier = spy_utf8_string_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE:
        settings->on_property_server_keep_alive = spy_int2_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD:
        settings->on_property_authentication_method = spy_utf8_string_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA:
        settings->on_property_authentication_data = spy_binary_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION:
        settings->on_property_request_problem_information = spy_byte_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL:
        settings->on_property_will_delay_interval = spy_int4_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION:
        settings->on_property_request_response_information = spy_byte_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION:
        settings->on_property_response_information = spy_utf8_string_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE:
        settings->on_property_server_reference = spy_utf8_string_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_REASON_STRING:
        settings->on_property_reason_string = spy_utf8_string_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM:
        settings->on_property_receive_maximum = spy_int2_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM:
        settings->on_property_topic_alias_maximum = spy_int2_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS:
        settings->on_property_topic_alias = spy_int2_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS:
        settings->on_property_maximum_qos = spy_byte_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE:
        settings->on_property_retain_available = spy_byte_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY:
        settings->on_property_user_property_name = spy_utf8_string_error_callback;
        settings->on_property_user_property_value = spy_utf8_string_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE:
        settings->on_property_maximum_packet_size = spy_int4_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE:
        settings->on_property_wildcard_subscription_available = spy_byte_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE:
        settings->on_property_subscription_identifier_available = spy_byte_error_callback;
        break;
      case MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE:
        settings->on_property_shared_subscription_available = spy_byte_error_callback;
        break;
    }
  }
}

void set_allowed_properties(mqtt_codec *codec, mqtt_property_identifier *properties, size_t num_properties) {
  codec->decoder.allowed_properties = 0;
  for (size_t index = 0; index < num_properties; index++) {
    mqtt_property_identifier property = properties[index];
    codec->decoder.allowed_properties |= ((uint64_t)1u << property);
  }
}

void set_properties_length(mqtt_codec *codec, mqtt_property_identifier *properties, size_t num_properties) {
  codec->decoder.properties_length = 0;
  for (size_t index = 0; index < num_properties; index++) {
    mqtt_property_identifier property = properties[index];
    spy_value_type value_type = value_type_for_property(property);
    switch (value_type) {
      case SPY_VALUE_TYPE_BYTE_ANY:
      case SPY_VALUE_TYPE_BYTE_BOOLEAN:
      case SPY_VALUE_TYPE_BYTE_PAYLOAD_FORMAT:
        codec->decoder.properties_length += 2;
        break;
      case SPY_VALUE_TYPE_INT2_ANY:
      case SPY_VALUE_TYPE_INT2_NON_ZERO:
        codec->decoder.properties_length += 3;
        break;
      case SPY_VALUE_TYPE_INT4_ANY:
      case SPY_VALUE_TYPE_INT4_NON_ZERO:
      case SPY_VALUE_TYPE_INTV_ANY:
      case SPY_VALUE_TYPE_INTV_NON_ZERO:
      case SPY_VALUE_TYPE_INTV_PROPERTIES_LENGTH:
        codec->decoder.properties_length += 5;
        break;
      case SPY_VALUE_TYPE_BINARY:
        codec->decoder.properties_length += 7;
        break;
      case SPY_VALUE_TYPE_UTF8_STRING_ANY:
      case SPY_VALUE_TYPE_UTF8_STRING_TOPIC_NAME:
      case SPY_VALUE_TYPE_UTF8_STRING_TOPIC_FILTER:
        codec->decoder.properties_length += 16;
        break;
      case SPY_VALUE_TYPE_UTF8_STRING_PAIR:
        codec->decoder.properties_length += 31;
        break;
      default:
        break;
    }
  }
}

void set_value_for_property(mqtt_codec *codec, mqtt_property_identifier property) {
  spy_value_type value_type = value_type_for_property(property);
  switch (value_type) {
    case SPY_VALUE_TYPE_BYTE_ANY:
    case SPY_VALUE_TYPE_BYTE_BOOLEAN:
    case SPY_VALUE_TYPE_BYTE_PAYLOAD_FORMAT:
      codec->decoder.data = byte_bytes;
      codec->decoder.data_length = 2;
      break;
    case SPY_VALUE_TYPE_INT2_ANY:
    case SPY_VALUE_TYPE_INT2_NON_ZERO:
      codec->decoder.data = int2_bytes;
      codec->decoder.data_length = 3;
      break;
    case SPY_VALUE_TYPE_INT4_ANY:
    case SPY_VALUE_TYPE_INT4_NON_ZERO:
      codec->decoder.data = int4_bytes;
      codec->decoder.data_length = 5;
      break;
    case SPY_VALUE_TYPE_INTV_ANY:
    case SPY_VALUE_TYPE_INTV_NON_ZERO:
    case SPY_VALUE_TYPE_INTV_PROPERTIES_LENGTH:
      codec->decoder.data = intv_bytes;
      codec->decoder.data_length = 5;
      break;
    case SPY_VALUE_TYPE_BINARY:
      codec->decoder.data = binary_bytes;
      codec->decoder.data_length = 7;
      break;
    case SPY_VALUE_TYPE_UTF8_STRING_ANY:
    case SPY_VALUE_TYPE_UTF8_STRING_TOPIC_NAME:
    case SPY_VALUE_TYPE_UTF8_STRING_TOPIC_FILTER:
      codec->decoder.data = utf8_string_bytes;
      codec->decoder.data_length = 16;
      break;
    case SPY_VALUE_TYPE_UTF8_STRING_PAIR:
      codec->decoder.data = utf8_string_pair_bytes;
      codec->decoder.data_length = 31;
      break;
    default:
      break;
  }
  codec->decoder.data[0] = property;
}

void behaves_like_properties_emitter(
    mqtt_codec *codec, mqtt_property_identifier *properties, size_t num_properties, mqtt_decoder_state fn) {

  auto *context = (spy_context *)codec->context;
  mqtt_property_identifier property;
  spy_value_type value_type;
  mqtt_result result;
  mqtt_byte byte;

  for (size_t index = 0; index < num_properties; index++) {
    property = properties[index];
    value_type = value_type_for_property(property);
    set_value_for_property(codec, property);
    context->times_called = 0;

    for (codec->decoder.data_parsed = 0; codec->decoder.data_parsed < codec->decoder.data_length; codec->decoder.data_parsed++) {
      byte = codec->decoder.data[codec->decoder.data_parsed];
      result = fn(codec, byte);
      if (codec->decoder.data_parsed == 0) {
        REQUIRE(result == MQTT_RESULT_CONTINUE);
      } else {
        REQUIRE_FALSE(result == MQTT_RESULT_ERROR);
      }
    }
    switch (context->value_type) {
      case SPY_VALUE_TYPE_BYTE_ANY:
      case SPY_VALUE_TYPE_BYTE_BOOLEAN:
      case SPY_VALUE_TYPE_BYTE_PAYLOAD_FORMAT:
        REQUIRE(context->value.byte == byte);
        break;
      case SPY_VALUE_TYPE_INT2_ANY:
      case SPY_VALUE_TYPE_INT2_NON_ZERO:
        REQUIRE(context->value.int2 == MQTT_MAX_INT2);
        break;
      case SPY_VALUE_TYPE_INT4_ANY:
      case SPY_VALUE_TYPE_INT4_NON_ZERO:
        REQUIRE(context->value.int4 == MQTT_MAX_INT4);
        break;
      case SPY_VALUE_TYPE_INTV_ANY:
      case SPY_VALUE_TYPE_INTV_NON_ZERO:
      case SPY_VALUE_TYPE_INTV_PROPERTIES_LENGTH:
        REQUIRE(context->value.intv == MQTT_MAX_INTV);
        break;
      case SPY_VALUE_TYPE_BINARY:
        for (size_t i = 0; i < codec->decoder.data_length; i++) {
          REQUIRE(context->value.binary.data[i] == codec->decoder.data[i + 3]);
        }
        REQUIRE(context->value.binary.length == codec->decoder.data_length - 3);
        break;
      case SPY_VALUE_TYPE_UTF8_STRING_ANY:
      case SPY_VALUE_TYPE_UTF8_STRING_TOPIC_NAME:
      case SPY_VALUE_TYPE_UTF8_STRING_TOPIC_FILTER:
        for (size_t i = 0; i < 13; i++) {
          REQUIRE(context->value.utf8_string.data[i] == codec->decoder.data[i + 3]);
        }
        REQUIRE(context->value.utf8_string.length == 13);
        break;
      case SPY_VALUE_TYPE_UTF8_STRING_PAIR:
        for (size_t i = 0; i < 13; i++) {
          REQUIRE(context->value.utf8_string_pair_name.data[i] == codec->decoder.data[i + 3]);
        }
        REQUIRE(context->value.utf8_string_pair_name.length == 13);
        for (size_t i = 0; i < 13; i++) {
          REQUIRE(context->value.utf8_string_pair_value.data[i] == codec->decoder.data[i + 3 + 13 + 2]);
        }
        REQUIRE(context->value.utf8_string_pair_value.length == 13);
        REQUIRE(context->times_called == 2);
        break;
      default:
        break;
    }
  }
}
