#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

using Events = std::vector<std::string>;

namespace {

const Factory a_connected_server = [] { return connected_server(5); };

/* A server that sent a CONNACK with Shared Subscription Available 0. */
const Factory a_server_without_shared = [] {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x2A);
  properties.shared_subscription_available = 0;
  mqtt_connack_message connack = connack_message();
  connack.properties = &properties;
  return connected_server(connect_v5(), connack);
};

EndpointPtr client_without_shared() {
  return connected_client(connect_message(5), connack_v5(props(prop_byte(0x2A, 0))));
}

/* A SUBSCRIBE with Packet Identifier 1, no properties, and one Topic Filter with these options. */
Bytes subscribe_with(const std::string &filter, uint8_t options = 0x00) {
  return packet(0x82, u16(1) + props() + str(filter) + u8(options));
}

/* An UNSUBSCRIBE with Packet Identifier 1, no properties, and one Topic Filter. */
Bytes unsubscribe_with(const std::string &filter) {
  return packet(0xA2, u16(1) + props() + str(filter));
}

std::string options_event(int no_local) {
  return "subscription_options qos=0 no_local=" + std::to_string(no_local) +
         " retain_as_published=0 retain_handling=0";
}

mqtt_message subscribe_message(const std::string &filter, unsigned no_local, mqtt_subscription *storage) {
  *storage = mqtt_subscription{};
  storage->topic_filter = utf8(filter);
  storage->options.no_local = no_local & 1u;
  mqtt_subscribe_message m{};
  m.packet_identifier = 1;
  m.subscriptions = storage;
  m.subscriptions_count = 1;
  return message_of(m);
}

mqtt_message unsubscribe_message(const mqtt_utf8_string *filter) {
  mqtt_unsubscribe_message m{};
  m.packet_identifier = 1;
  m.topic_filters = filter;
  m.topic_filters_count = 1;
  return message_of(m);
}

/* Shared Subscription Topic Filters: "$share/", a ShareName, "/", then a valid Topic Filter. */
const std::vector<std::string> VALID_SHARED = { "$share/g/a",
  "$share/g/#",
  "$share/g/+",
  "$share/g/a/+",
  "$share/g//",
  "$share/consumer1/sport/tennis/+",
  "$share/consumer1//finance",
  "$share/g/$SYS/#",
  "$share/a$b/c",
  "$share/\xc3\xa9/x" };

/* Filters that start with "$share/" but break the Shared Subscription format. */
const std::vector<std::string> INVALID_SHARED = { "$share/",
  "$share/g",
  "$share/g/",
  "$share//a",
  "$share//",
  "$share/+",
  "$share/#",
  "$share/+/a",
  "$share/#/a",
  "$share/g+/a",
  "$share/g#/a",
  "$share/g/a#",
  "$share/g/#/a",
  "$share/g/+a" };

/* Filters that do not start with "$share/", so they are Non-shared Subscriptions. */
const std::vector<std::string> NOT_SHARED = { "$share", "$sharex/a", "$SHARE/g/a", "$Share/g/a", "$shar/g/a",
  "a/$share/g/b", "/$share/g/a" };

} // namespace

/**
 * DECODER
 */

TEST_CASE("v5 Shared Subscription: the server accepts a valid Shared Subscription in a SUBSCRIBE [MQTT-4.8.2-1] "
          "[MQTT-4.8.2-2]",
    "[v5][shared_subscriptions][decoder]") {
  std::string filter = GENERATE(from_range(VALID_SHARED));

  Decoded result = decode_checked(a_connected_server, subscribe_with(filter));

  INFO("topic filter " << quote(filter));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=0",
                               "topic_filter=" + quote(filter),
                               options_event(0),
                               "subscribe_end packet_identifier=1" });
}

TEST_CASE("v5 Shared Subscription: the server accepts a valid Shared Subscription in an UNSUBSCRIBE [MQTT-4.8.2-1] "
          "[MQTT-4.8.2-2]",
    "[v5][shared_subscriptions][decoder]") {
  std::string filter = GENERATE(from_range(VALID_SHARED));

  Decoded result = decode_checked(a_connected_server, unsubscribe_with(filter));

  INFO("topic filter " << quote(filter));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "unsubscribe_begin",
                               "unsubscribe_properties_begin length=0",
                               "topic_filter=" + quote(filter),
                               "unsubscribe_end packet_identifier=1" });
}

TEST_CASE("v5 Shared Subscription: the server rejects an invalid Shared Subscription in a SUBSCRIBE [MQTT-4.8.2-1] "
          "[MQTT-4.8.2-2]",
    "[v5][shared_subscriptions][decoder]") {
  std::string filter = GENERATE(from_range(INVALID_SHARED));

  Decoded result = decode_checked(a_connected_server, subscribe_with(filter));

  INFO("topic filter " << quote(filter));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "subscribe_begin", "subscribe_properties_begin length=0" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 Shared Subscription: the server rejects an invalid Shared Subscription in an UNSUBSCRIBE "
          "[MQTT-4.8.2-1] [MQTT-4.8.2-2]",
    "[v5][shared_subscriptions][decoder]") {
  std::string filter = GENERATE(from_range(INVALID_SHARED));

  Decoded result = decode_checked(a_connected_server, unsubscribe_with(filter));

  INFO("topic filter " << quote(filter));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "unsubscribe_begin", "unsubscribe_properties_begin length=0" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 Shared Subscription: the server rejects No Local on every Shared Subscription [MQTT-3.8.3-4]",
    "[v5][shared_subscriptions][decoder]") {
  std::string filter = GENERATE(from_range(VALID_SHARED));

  Decoded result = decode_checked(a_connected_server, subscribe_with(filter, 0x04));

  INFO("topic filter " << quote(filter));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 7 + filter.size());
  REQUIRE(result.events ==
          Events{ "subscribe_begin", "subscribe_properties_begin length=0", "topic_filter=" + quote(filter) });
}

TEST_CASE("v5 Shared Subscription: the server treats a filter that does not start with $share/ as Non-shared, so it "
          "accepts No Local and ignores Shared Subscription Available 0",
    "[v5][shared_subscriptions][decoder]") {
  std::string filter = GENERATE(from_range(NOT_SHARED));
  bool shared_available = GENERATE(true, false);

  Decoded result =
      decode_checked(shared_available ? a_connected_server : a_server_without_shared, subscribe_with(filter, 0x04));

  INFO("topic filter " << quote(filter) << " shared available " << shared_available);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=0",
                               "topic_filter=" + quote(filter),
                               options_event(1),
                               "subscribe_end packet_identifier=1" });
}

TEST_CASE("v5 Shared Subscription: a server that announced Shared Subscription Available 0 rejects every Shared "
          "Subscription",
    "[v5][shared_subscriptions][decoder]") {
  std::string filter = GENERATE(from_range(VALID_SHARED));

  Decoded result = decode_checked(a_server_without_shared, subscribe_with(filter));

  INFO("topic filter " << quote(filter));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_SHARED_SUBSCRIPTIONS_NOT_SUPPORTED);
  REQUIRE(result.events == Events{ "subscribe_begin", "subscribe_properties_begin length=0" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

/**
 * ENCODER
 */

TEST_CASE("v5 Shared Subscription: the client encodes a valid Shared Subscription in a SUBSCRIBE [MQTT-4.8.2-1] "
          "[MQTT-4.8.2-2]",
    "[v5][shared_subscriptions][encoder]") {
  std::string filter = GENERATE(from_range(VALID_SHARED));
  EndpointPtr client = connected_client(5);
  mqtt_subscription storage;

  Encoded encoded = encode(*client, subscribe_message(filter, 0, &storage));

  INFO("topic filter " << quote(filter));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == subscribe_with(filter));
}

TEST_CASE("v5 Shared Subscription: the client encodes a valid Shared Subscription in an UNSUBSCRIBE [MQTT-4.8.2-1] "
          "[MQTT-4.8.2-2]",
    "[v5][shared_subscriptions][encoder]") {
  std::string filter = GENERATE(from_range(VALID_SHARED));
  EndpointPtr client = connected_client(5);
  mqtt_utf8_string view = utf8(filter);

  Encoded encoded = encode(*client, unsubscribe_message(&view));

  INFO("topic filter " << quote(filter));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == unsubscribe_with(filter));
}

TEST_CASE("v5 Shared Subscription: the client cannot encode an invalid Shared Subscription in a SUBSCRIBE "
          "[MQTT-4.8.2-1] [MQTT-4.8.2-2]",
    "[v5][shared_subscriptions][encoder]") {
  std::string filter = GENERATE(from_range(INVALID_SHARED));
  EndpointPtr client = connected_client(5);
  mqtt_subscription storage;

  Encoded encoded = encode(*client, subscribe_message(filter, 0, &storage));

  INFO("topic filter " << quote(filter));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 Shared Subscription: the client cannot encode an invalid Shared Subscription in an UNSUBSCRIBE "
          "[MQTT-4.8.2-1] [MQTT-4.8.2-2]",
    "[v5][shared_subscriptions][encoder]") {
  std::string filter = GENERATE(from_range(INVALID_SHARED));
  EndpointPtr client = connected_client(5);
  mqtt_utf8_string view = utf8(filter);

  Encoded encoded = encode(*client, unsubscribe_message(&view));

  INFO("topic filter " << quote(filter));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 Shared Subscription: the client cannot encode No Local on a Shared Subscription [MQTT-3.8.3-4]",
    "[v5][shared_subscriptions][encoder]") {
  std::string filter = GENERATE(from_range(VALID_SHARED));
  EndpointPtr client = connected_client(5);
  mqtt_subscription storage;

  Encoded encoded = encode(*client, subscribe_message(filter, 1, &storage));

  INFO("topic filter " << quote(filter));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 Shared Subscription: the client encodes No Local on a filter that does not start with $share/, after "
          "the server announced Shared Subscription Available 0",
    "[v5][shared_subscriptions][encoder]") {
  std::string filter = GENERATE(from_range(NOT_SHARED));
  EndpointPtr client = client_without_shared();
  mqtt_subscription storage;

  Encoded encoded = encode(*client, subscribe_message(filter, 1, &storage));

  INFO("topic filter " << quote(filter));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == subscribe_with(filter, 0x04));
}

TEST_CASE("v5 Shared Subscription: the client cannot encode a Shared Subscription after the server announced Shared "
          "Subscription Available 0",
    "[v5][shared_subscriptions][encoder]") {
  std::string filter = GENERATE(from_range(VALID_SHARED));
  EndpointPtr client = client_without_shared();
  mqtt_subscription storage;

  Encoded encoded = encode(*client, subscribe_message(filter, 0, &storage));

  INFO("topic filter " << quote(filter));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_SHARED_SUBSCRIPTIONS_NOT_SUPPORTED);
}
