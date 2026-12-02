#include "../../_support/harness.h"

#include <catch_amalgamated.hpp>

using Events = std::vector<std::string>;

namespace {

const Factory a_connected_server = [] {
  return connected_server(4);
};
const Factory a_connected_client = [] {
  return connected_client(4);
};

const std::string QOS0_END = "publish_end dup=0 qos=0 retain=0 packet_identifier=0";

const char *const VALID_FILTERS[] = { "#",
  "+",
  "/",
  "a/#",
  "a/+",
  "+/+",
  "/+",
  "+/",
  "/#",
  "+/+/+",
  "+/tennis/#",
  "sport/+/player1",
  "sport/tennis/player1/#",
  "$SYS/#",
  "$SYS/monitor/+",
  "a//b",
  "a b/ c",
  "$share/g/a",
  "$share//a" };

/* Invalid Topic Filters and the position of the first character that makes each one invalid. */
auto invalid_filters() {
  return Catch::Generators::table<std::string, size_t>({ { "a#", 1 },
      { "a/b#", 3 },
      { "#/", 1 },
      { "##", 1 },
      { "#a", 1 },
      { "a/#/b", 3 },
      { "/#/", 2 },
      { "sport/tennis#", 12 },
      { "sport/tennis/#/ranking", 14 },
      { "sport+", 5 },
      { "+a", 1 },
      { "++", 1 },
      { "a/+b", 3 },
      { "a/b+/c", 3 } });
}

Bytes subscribe_with(const std::string &filter) {
  return packet(0x82, u16(1) + str(filter) + u8(0));
}

Bytes unsubscribe_with(const std::string &filter) {
  return packet(0xA2, u16(1) + str(filter));
}

} // namespace

/**
 * TOPIC NAMES
 */

TEST_CASE("v3.1.1 topics: the decoder accepts Topic Names of one or more characters, with spaces, empty levels, "
          "and a leading $ [MQTT-4.7.3-1]",
    "[v311][topics][decoder]") {
  int side = GENERATE(0, 1);
  std::string topic = GENERATE("/",
      "a",
      " ",
      "a b",
      "/finance",
      "sport/",
      "a//b",
      "sport/tennis/player1",
      "$SYS/broker",
      "ACCOUNTS/Accounts",
      "caf\xc3\xa9");
  const Factory &receiver = side == 0 ? a_connected_server : a_connected_client;

  Decoded result = decode_checked(receiver, packet(0x30, str(topic)));

  INFO((side == 0 ? "server" : "client") << " topic " << topic);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=" + quote(topic), "payload=\"\"", QOS0_END });
}

TEST_CASE("v3.1.1 topics: the decoder accepts a Topic Name of 65,535 bytes [MQTT-4.7.3-3]", "[v311][topics][decoder]") {
  std::string topic(65535, 'a');
  Bytes bytes = packet(0x30, str(topic) + raw("p"));

  Decoded result = decode_checked(a_connected_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"" + topic + "\"", "payload=\"p\"", QOS0_END });
}

TEST_CASE("v3.1.1 topics: the encoder writes a Topic Name of 65,535 bytes [MQTT-4.7.3-3]", "[v311][topics][encoder]") {
  static const std::string topic(65535, 'a');
  mqtt_publish_message publish{};
  publish.topic_name = utf8(topic);
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(publish));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("30 81 80 04 ff ff") + raw(topic));
}

TEST_CASE("v3.1.1 topics: the decoder rejects a wildcard anywhere in a Topic Name [MQTT-4.7.1-1]", "[v311][topics][decoder]") {
  int side = GENERATE(0, 1);
  auto row = GENERATE(table<std::string, size_t>(
      { { "sport/tennis/#", 13 }, { "sport/+/player1", 6 }, { "sport+", 5 }, { "a#", 1 }, { "#", 0 } }));
  const Factory &receiver = side == 0 ? a_connected_server : a_connected_client;

  Decoded result = decode_checked(receiver, packet(0x30, str(std::get<0>(row))));

  INFO((side == 0 ? "server" : "client") << " topic " << std::get<0>(row));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 4 + std::get<1>(row));
  REQUIRE(result.events == Events{ "publish_begin" });
}

/**
 * TOPIC FILTERS
 */

TEST_CASE("v3.1.1 topics: the server accepts valid Topic Filters in a SUBSCRIBE [MQTT-4.7.1-2] [MQTT-4.7.1-3]",
    "[v311][topics][decoder]") {
  std::string filter = GENERATE(from_range(std::begin(VALID_FILTERS), std::end(VALID_FILTERS)));

  Decoded result = decode_checked(a_connected_server, subscribe_with(filter));

  INFO("topic filter " << filter);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "topic_filter=" + quote(filter),
                               "subscription_options qos=0 no_local=0 retain_as_published=0 retain_handling=0",
                               "subscribe_end packet_identifier=1" });
}

TEST_CASE("v3.1.1 topics: the server accepts valid Topic Filters in an UNSUBSCRIBE [MQTT-4.7.1-2] [MQTT-4.7.1-3]",
    "[v311][topics][decoder]") {
  std::string filter = GENERATE(from_range(std::begin(VALID_FILTERS), std::end(VALID_FILTERS)));

  Decoded result = decode_checked(a_connected_server, unsubscribe_with(filter));

  INFO("topic filter " << filter);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "unsubscribe_begin", "topic_filter=" + quote(filter), "unsubscribe_end packet_identifier=1" });
}

TEST_CASE("v3.1.1 topics: the server rejects a misplaced wildcard in a SUBSCRIBE [MQTT-4.7.1-2] [MQTT-4.7.1-3]",
    "[v311][topics][decoder]") {
  auto row = GENERATE(invalid_filters());

  Decoded result = decode_checked(a_connected_server, subscribe_with(std::get<0>(row)));

  INFO("topic filter " << std::get<0>(row));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 6 + std::get<1>(row));
  REQUIRE(result.events == Events{ "subscribe_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 topics: the server rejects a misplaced wildcard in an UNSUBSCRIBE [MQTT-4.7.1-2] [MQTT-4.7.1-3]",
    "[v311][topics][decoder]") {
  auto row = GENERATE(invalid_filters());

  Decoded result = decode_checked(a_connected_server, unsubscribe_with(std::get<0>(row)));

  INFO("topic filter " << std::get<0>(row));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 6 + std::get<1>(row));
  REQUIRE(result.events == Events{ "unsubscribe_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 topics: the server rejects U+0000 in a Topic Filter [MQTT-4.7.3-2]", "[v311][topics][decoder]") {
  int packet_type = GENERATE(0, 1);
  std::string filter("a/\0", 3);
  Bytes bytes = packet_type == 0 ? subscribe_with(filter) : unsubscribe_with(filter);

  Decoded result = decode_checked(a_connected_server, bytes);

  INFO((packet_type == 0 ? "SUBSCRIBE" : "UNSUBSCRIBE"));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 8);
  REQUIRE(result.events == Events{ packet_type == 0 ? "subscribe_begin" : "unsubscribe_begin" });
}

TEST_CASE("v3.1.1 topics: the client encodes valid Topic Filters [MQTT-4.7.1-2] [MQTT-4.7.1-3]", "[v311][topics][encoder]") {
  std::string filter = GENERATE(from_range(std::begin(VALID_FILTERS), std::end(VALID_FILTERS)));
  mqtt_subscription subscriptions[] = { mqtt_subscription{} };
  subscriptions[0].topic_filter = utf8(filter);
  mqtt_subscribe_message subscribe{};
  subscribe.packet_identifier = 1;
  subscribe.subscriptions = subscriptions;
  subscribe.subscriptions_count = 1;
  const mqtt_utf8_string filters[] = { utf8(filter) };
  mqtt_unsubscribe_message unsubscribe{};
  unsubscribe.packet_identifier = 1;
  unsubscribe.topic_filters = filters;
  unsubscribe.topic_filters_count = 1;
  EndpointPtr client = connected_client(4);

  Encoded subscribed = encode(*client, message_of(subscribe));
  Encoded unsubscribed = encode(*client, message_of(unsubscribe));

  INFO("topic filter " << filter);
  REQUIRE(subscribed.result == MQTT_RESULT_DONE);
  REQUIRE(subscribed.bytes == subscribe_with(filter));
  REQUIRE(unsubscribed.result == MQTT_RESULT_DONE);
  REQUIRE(unsubscribed.bytes == unsubscribe_with(filter));
}

TEST_CASE(
    "v3.1.1 topics: the client cannot encode a misplaced wildcard [MQTT-4.7.1-2] [MQTT-4.7.1-3]", "[v311][topics][encoder]") {
  auto row = GENERATE(invalid_filters());
  const std::string &filter = std::get<0>(row);
  mqtt_subscription subscriptions[] = { mqtt_subscription{} };
  subscriptions[0].topic_filter = utf8(filter);
  mqtt_subscribe_message subscribe{};
  subscribe.packet_identifier = 1;
  subscribe.subscriptions = subscriptions;
  subscribe.subscriptions_count = 1;
  const mqtt_utf8_string filters[] = { utf8(filter) };
  mqtt_unsubscribe_message unsubscribe{};
  unsubscribe.packet_identifier = 1;
  unsubscribe.topic_filters = filters;
  unsubscribe.topic_filters_count = 1;
  EndpointPtr client = connected_client(4);

  Encoded subscribed = encode(*client, message_of(subscribe));
  Encoded unsubscribed = encode(*client, message_of(unsubscribe));

  INFO("topic filter " << filter);
  REQUIRE(subscribed.result == MQTT_RESULT_ERROR);
  REQUIRE(subscribed.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(unsubscribed.result == MQTT_RESULT_ERROR);
  REQUIRE(unsubscribed.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}
