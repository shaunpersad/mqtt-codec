#include "../../src/_shared/mqtt_properties_emit.h"

#include "../../src/mqtt_codec.h"
#include "../_behaves_like/behaves_like_failure.h"
#include "../_behaves_like/behaves_like_properties_emitter.h"
#include "../_catch/catch.hpp"

TEST_CASE("mqtt_properties_emit", "[unit][shared][properties][emit]") {

  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);

  spy_context context;
  spy_context_init(&context);

  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, &context);

  codec.protocol_version = 5;

  SECTION("emits all properties") {

    mqtt_property_identifier property = GENERATE( //
        MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR,
        MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE,
        MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC,
        MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA,
        MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER,
        MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER,
        MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE,
        MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD,
        MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA,
        MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE,
        MQTT_PROPERTY_IDENTIFIER_REASON_STRING,
        MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM,
        MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM,
        MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS,
        MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS,
        MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE,
        MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY,
        MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE,
        MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE,
        MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE,
        MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE //
    );
    mqtt_property_identifier properties[1] = { property };
    if (property == MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA) {
      codec.decoder.seen_properties |= (uint64_t)1u << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD;
    }

    set_properties_callbacks(&settings, properties, 1);
    set_allowed_properties(&codec, properties, 1);
    set_properties_length(&codec, properties, 1);
    behaves_like_properties_emitter(&codec, properties, 1, mqtt_properties_emit);
  }

  SECTION("emits every property consecutively") {
    mqtt_property_identifier properties[27] = {
      MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR,
      MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL,
      MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE,
      MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC,
      MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA,
      MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER,
      MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL,
      MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER,
      MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE,
      MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD,
      MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA,
      MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION,
      MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL,
      MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION,
      MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION,
      MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE,
      MQTT_PROPERTY_IDENTIFIER_REASON_STRING,
      MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM,
      MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM,
      MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS,
      MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS,
      MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE,
      MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY,
      MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE,
      MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE,
      MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE,
      MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE //
    };

    set_properties_callbacks(&settings, properties, 27);
    set_allowed_properties(&codec, properties, 27);
    set_properties_length(&codec, properties, 27);
    behaves_like_properties_emitter(&codec, properties, 27, mqtt_properties_emit);
  }

  SECTION("emits only allowed properties") {
    mqtt_property_identifier property = GENERATE(MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR,
        MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE,
        MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC,
        MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA,
        MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER,
        MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER,
        MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE,
        MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD,
        MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA,
        MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE,
        MQTT_PROPERTY_IDENTIFIER_REASON_STRING,
        MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM,
        MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM,
        MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS,
        MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS,
        MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE,
        MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY,
        MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE,
        MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE,
        MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE,
        MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE);

    codec.decoder.allowed_properties = ~((uint64_t)1u << (uint64_t)property);
    codec.decoder.properties_length = 1;
    REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_ERROR);
    fails_with(&codec, MQTT_REASON_CODE_PROTOCOL_ERROR, MQTT_REASON_PROPERTY_NOT_ALLOWED);
  }

  SECTION("handles callbacks that do not exist") {

    mqtt_codec_settings_init(&settings);
    mqtt_property_identifier property = GENERATE(MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR,
        MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE,
        MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC,
        MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA,
        MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER,
        MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER,
        MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE,
        MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD,
        MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA,
        MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE,
        MQTT_PROPERTY_IDENTIFIER_REASON_STRING,
        MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM,
        MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM,
        MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS,
        MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS,
        MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE,
        MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY,
        MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE,
        MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE,
        MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE,
        MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE);
    mqtt_property_identifier properties[1] = { property };
    if (property == MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA) {
      codec.decoder.seen_properties |= (uint64_t)1u << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD;
    }
    set_allowed_properties(&codec, properties, 1);
    set_properties_length(&codec, properties, 1);
    behaves_like_properties_emitter(&codec, properties, 1, mqtt_properties_emit);
  }

  SECTION("should not be called if there are no properties") {
    mqtt_property_identifier property = GENERATE(MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR,
        MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE,
        MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC,
        MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA,
        MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER,
        MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER,
        MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE,
        MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD,
        MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA,
        MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE,
        MQTT_PROPERTY_IDENTIFIER_REASON_STRING,
        MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM,
        MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM,
        MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS,
        MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS,
        MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE,
        MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY,
        MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE,
        MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE,
        MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE,
        MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE);
    codec.decoder.allowed_properties = ~(uint64_t)0;
    codec.decoder.properties_length = 0;
    REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_ERROR);
  }

  SECTION("aborts with an error if a property is not allowed at all") {
    SECTION("Spec: [In a Connect packet] it is a Protocol Error to include Authentication Data if there is no Authentication "
            "Method") {
      codec.decoder.packet.header.type = MQTT_PACKET_TYPE_CONNECT;
      codec.decoder.allowed_properties = MQTT_CONNECT_PROPERTIES;
      SECTION("in order") {
        mqtt_property_identifier properties[2] = {
          MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD,
          MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA //
        };

        set_properties_callbacks(&settings, properties, 2);
        set_properties_length(&codec, properties, 2);
        behaves_like_properties_emitter(&codec, properties, 2, mqtt_properties_emit);
      }
      SECTION("out of order") {
        mqtt_property_identifier properties[2] = {
          MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA,
          MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD //
        };

        set_properties_callbacks(&settings, properties, 2);
        set_properties_length(&codec, properties, 2);
        behaves_like_properties_emitter(&codec, properties, 2, mqtt_properties_emit);
      }
      SECTION("missing") {
        mqtt_property_identifier properties[1] = { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA };

        set_properties_callbacks(&settings, properties, 1);
        set_properties_length(&codec, properties, 1);
        set_value_for_property(&codec, properties[0]);
        behaves_like_failure(&codec, mqtt_properties_emit);
        fails_with(&codec, MQTT_REASON_CODE_PROTOCOL_ERROR, MQTT_REASON_NO_AUTHENTICATION_METHOD);
      }
    }
  }

  SECTION("aborts with an error if a property is required") {
    SECTION("Spec: [In an Auth packet] it is a Protocol Error to omit the Authentication Method") {
      codec.decoder.packet.header.type = MQTT_PACKET_TYPE_AUTH;
      codec.decoder.allowed_properties = MQTT_AUTH_PROPERTIES;
      SECTION("not missing") {
        mqtt_property_identifier properties[1] = { MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD };

        set_properties_callbacks(&settings, properties, 1);
        set_properties_length(&codec, properties, 1);
        behaves_like_properties_emitter(&codec, properties, 1, mqtt_properties_emit);
      }
      SECTION("missing") {
        mqtt_property_identifier properties[1] = { MQTT_PROPERTY_IDENTIFIER_REASON_STRING };

        set_properties_callbacks(&settings, properties, 1);
        set_properties_length(&codec, properties, 1);
        set_value_for_property(&codec, properties[0]);
        behaves_like_failure(&codec, mqtt_properties_emit);
        fails_with(&codec, MQTT_REASON_CODE_PROTOCOL_ERROR, MQTT_REASON_NO_AUTHENTICATION_METHOD);
      }
    }
  }

  SECTION("aborts with an error if a property is not allowed more than once") {
    SECTION("multiple user properties are always allowed") {
      mqtt_property_identifier properties[2] = {
        MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY,
        MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY //
      };

      set_allowed_properties(&codec, properties, 2);
      set_properties_callbacks(&settings, properties, 2);
      set_properties_length(&codec, properties, 2);
      behaves_like_properties_emitter(&codec, properties, 2, mqtt_properties_emit);
    }
    SECTION("multiple subscription identifiers are allowed in publish packets") {
      codec.decoder.packet.header.type = MQTT_PACKET_TYPE_PUBLISH;
      codec.decoder.allowed_properties = MQTT_PUBLISH_PROPERTIES;
      mqtt_property_identifier properties[2] = {
        MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER,
        MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER //
      };

      set_properties_callbacks(&settings, properties, 2);
      set_properties_length(&codec, properties, 2);
      behaves_like_properties_emitter(&codec, properties, 2, mqtt_properties_emit);
    }
    SECTION("all other scenarios are not allowed") {
      auto property = GENERATE(MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR,
          MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL,
          MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE,
          MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC,
          MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA,
          MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER,
          MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL,
          MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER,
          MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE,
          MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD,
          MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA,
          MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION,
          MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL,
          MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION,
          MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION,
          MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE,
          MQTT_PROPERTY_IDENTIFIER_REASON_STRING,
          MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM,
          MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM,
          MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS,
          MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS,
          MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE,
          MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE,
          MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE,
          MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE,
          MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE);

      mqtt_property_identifier properties[2] = { property, property };

      set_allowed_properties(&codec, properties, 2);
      set_properties_callbacks(&settings, properties, 2);
      set_properties_length(&codec, properties, 2);
      set_value_for_property(&codec, property);
      behaves_like_failure_if_repeated(&codec, mqtt_properties_emit, 2);
      fails_with(&codec, MQTT_REASON_CODE_PROTOCOL_ERROR, MQTT_REASON_PROPERTY_NOT_REPEATABLE);
    }
  }

  SECTION("aborts with an error if a property has an invalid value") {

    SECTION("Spec: some byte properties are booleans (only 0 or 1)") {
      auto property = GENERATE(MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION,
          MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION,
          MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR,
          MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS,
          MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE,
          MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE,
          MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE,
          MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE);

      mqtt_property_identifier properties[1] = { property };
      mqtt_byte byte_bytes[1] = { 0x2 };

      codec.decoder.properties_length = 1 + 1;
      codec.decoder.data = byte_bytes;
      codec.decoder.data_length = 1;

      set_allowed_properties(&codec, properties, 1);
      set_properties_callbacks(&settings, properties, 1);
      REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_CONTINUE);
      behaves_like_failure(&codec, mqtt_properties_emit);
      fails_with(&codec, MQTT_REASON_CODE_PROTOCOL_ERROR, MQTT_REASON_BAD_VALUE);
    }

    SECTION("Spec: Some int2s cannot be 0") {
      auto property = GENERATE(MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM, MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS);
      mqtt_property_identifier properties[1] = { property };
      mqtt_byte int2_bytes[2] = { 0, 0 };

      codec.decoder.properties_length = 1 + 2;
      codec.decoder.data = int2_bytes;
      codec.decoder.data_length = 2;

      set_allowed_properties(&codec, properties, 1);
      set_properties_callbacks(&settings, properties, 1);
      REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_CONTINUE);
      behaves_like_failure(&codec, mqtt_properties_emit);
      fails_with(&codec, MQTT_REASON_CODE_PROTOCOL_ERROR, MQTT_REASON_BAD_VALUE);
    }

    SECTION("Spec: Maximum Packet Size cannot be 0") {
      auto property = MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE;
      mqtt_property_identifier properties[1] = { property };
      mqtt_byte int4_bytes[4] = { 0, 0, 0, 0 };

      codec.decoder.properties_length = 1 + 4;
      codec.decoder.data = int4_bytes;
      codec.decoder.data_length = 4;

      set_allowed_properties(&codec, properties, 1);
      set_properties_callbacks(&settings, properties, 1);
      REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_CONTINUE);
      behaves_like_failure(&codec, mqtt_properties_emit);
      fails_with(&codec, MQTT_REASON_CODE_PROTOCOL_ERROR, MQTT_REASON_BAD_VALUE);
    }

    SECTION("Spec: Subscription Identifier cannot be 0") {
      auto property = MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER;
      mqtt_property_identifier properties[1] = { property };
      mqtt_byte intv_bytes[1] = { 0 };

      codec.decoder.properties_length = 1 + 1;
      codec.decoder.data = intv_bytes;
      codec.decoder.data_length = 1;

      set_allowed_properties(&codec, properties, 1);
      set_properties_callbacks(&settings, properties, 1);
      REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_CONTINUE);
      behaves_like_failure(&codec, mqtt_properties_emit);
      fails_with(&codec, MQTT_REASON_CODE_PROTOCOL_ERROR, MQTT_REASON_BAD_VALUE);
    }

    SECTION("Spec: Response Topic MUST NOT contain wildcard characters [MQTT-3.3.2-14]") {
      auto property = MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC;
      mqtt_property_identifier properties[1] = { property };
      mqtt_byte utf8_string_bytes[5] = { 0, 0x3, 'f', MQTT_TOPIC_SEPARATOR, MQTT_TOPIC_WILDCARD_SINGLE_LEVEL };

      codec.decoder.properties_length = 1 + 5;
      codec.decoder.data = utf8_string_bytes;
      codec.decoder.data_length = 5;

      set_allowed_properties(&codec, properties, 1);
      set_properties_callbacks(&settings, properties, 1);
      REQUIRE(mqtt_properties_emit(&codec, (mqtt_byte)property) == MQTT_RESULT_CONTINUE);
      behaves_like_failure(&codec, mqtt_properties_emit);
      fails_with(&codec, MQTT_REASON_CODE_PROTOCOL_ERROR, MQTT_REASON_BAD_VALUE);
    }
  }

  SECTION("aborts with an error if the reported property length is smaller than the actual properties") {
    auto property = MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE;
    mqtt_property_identifier properties[1] = { property };

    set_value_for_property(&codec, property);
    set_allowed_properties(&codec, properties, 1);
    set_properties_callbacks(&settings, properties, 1);
    set_properties_length(&codec, properties, 1);

    codec.decoder.properties_length--; // less

    behaves_like_failure(&codec, mqtt_properties_emit);
    fails_with(&codec, MQTT_REASON_CODE_MALFORMED_PACKET, MQTT_REASON_BAD_PROPERTIES_LENGTH);
  }

  SECTION("aborts with an error if any emitters return an error") {

    mqtt_property_identifier property = GENERATE( //
        MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR,
        MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE,
        MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC,
        MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA,
        MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER,
        MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER,
        MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE,
        MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD,
        MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA,
        MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL,
        MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION,
        MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE,
        MQTT_PROPERTY_IDENTIFIER_REASON_STRING,
        MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM,
        MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM,
        MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS,
        MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS,
        MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE,
        MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY,
        MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE,
        MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE,
        MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE,
        MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE //
    );

    mqtt_property_identifier properties[1] = { property };
    if (property == MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA) {
      codec.decoder.seen_properties |= (uint64_t)1u << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD;
    }
    set_properties_error_callbacks(&settings, properties, 1);
    set_allowed_properties(&codec, properties, 1);
    set_properties_length(&codec, properties, 1);
    set_value_for_property(&codec, property);
    behaves_like_failure(&codec, mqtt_properties_emit);
    fails_with(&codec, MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR, MQTT_REASON_CALLBACK_ERROR);
  }
}