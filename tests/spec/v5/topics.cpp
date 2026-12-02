#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

using Events = std::vector<std::string>;

namespace {

const Factory a_connected_server = [] { return connected_server(5); };
const Factory a_connected_client = [] { return connected_client(5); };

const std::string PUBLISH_END = "publish_end dup=0 qos=0 retain=0 packet_identifier=0";

/* A SUBSCRIBE with Packet Identifier 1, no properties, and one Topic Filter with options 0x00. */
Bytes subscribe_with(const Bytes &filter_bytes) {
  return packet(0x82, u16(1) + props() + filter_bytes + u8(0x00));
}

/* An UNSUBSCRIBE with Packet Identifier 1, no properties, and one Topic Filter. */
Bytes unsubscribe_with(const Bytes &filter_bytes) {
  return packet(0xA2, u16(1) + props() + filter_bytes);
}

/* A QoS 0 PUBLISH with no properties and the payload "x". */
Bytes publish_with(const Bytes &name_bytes) {
  return packet(0x30, name_bytes + props() + raw("x"));
}

Events subscribe_events(const std::string &filter) {
  return Events{ "subscribe_begin",
    "subscribe_properties_begin length=0",
    "topic_filter=" + quote(filter),
    "subscription_options qos=0 no_local=0 retain_as_published=0 retain_handling=0",
    "subscribe_end packet_identifier=1" };
}

Events unsubscribe_events(const std::string &filter) {
  return Events{ "unsubscribe_begin",
    "unsubscribe_properties_begin length=0",
    "topic_filter=" + quote(filter),
    "unsubscribe_end packet_identifier=1" };
}

Events publish_events(const std::string &name) {
  return Events{ "publish_begin", "topic_name=" + quote(name), "publish_properties_begin length=0", "payload=\"x\"",
    PUBLISH_END };
}

mqtt_message subscribe_message(const mqtt_utf8_string &filter, mqtt_subscription *storage) {
  *storage = mqtt_subscription{};
  storage->topic_filter = filter;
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

mqtt_message publish_message(const mqtt_utf8_string &name) {
  mqtt_publish_message m{};
  m.topic_name = name;
  m.payload = payload_of("x");
  return message_of(m);
}

mqtt_utf8_string view(const Bytes &bytes) {
  return mqtt_utf8_string{ static_cast<mqtt_int2>(bytes.size()), bytes.data() };
}

/* Valid Topic Filters, including the examples in the specification and filters that start with "$". */
const std::vector<std::string> VALID_FILTERS = { "#",
  "+",
  "/",
  "//",
  "a",
  "a/#",
  "+/+",
  "/+",
  "+/",
  "/#",
  "a//b",
  "sport/+/player1",
  "+/tennis/#",
  "sport/tennis/#",
  "sport/tennis/player1/#",
  "a/+/#",
  "+/+/+",
  "$SYS/#",
  "$SYS/monitor/+",
  "$",
  "Accounts payable",
  "ACCOUNTS",
  " ",
  "\xc3\xa9/+/\xe2\x82\xac" };

struct InvalidFilter {
  std::string filter;
  size_t consumed; /* The offset of the byte that makes the filter invalid, in subscribe_with and unsubscribe_with. */
};

/* Invalid Topic Filters. The Topic Filter starts at offset 7 in both packets. */
const std::vector<InvalidFilter> INVALID_FILTERS = {
  { "sport+", 7 + 5 },
  { "sport/tennis#", 7 + 12 },
  { "sport/tennis/#/ranking", 7 + 14 },
  { "#/a", 7 + 1 },
  { "a/#/b", 7 + 3 },
  { "a#", 7 + 1 },
  { "+a", 7 + 1 },
  { "a/b+", 7 + 3 },
  { "a/+b", 7 + 3 },
  { "##", 7 + 1 },
  { "++", 7 + 1 },
  { "a/++", 7 + 3 },
  { "#+", 7 + 1 },
  { "+#", 7 + 1 },
  { "", 6 },
};

/* Valid Topic Names, including names that start with "$". */
const std::vector<std::string> VALID_NAMES = { "a",
  "/",
  "//",
  "a//b",
  "/finance",
  "finance/",
  "sport/tennis/player1",
  "$SYS/monitor/Clients",
  "$",
  "$share/g/a",
  "Accounts payable",
  "ACCOUNTS",
  " ",
  "\xc3\xa9/\xe2\x82\xac" };

struct InvalidName {
  std::string name;
  size_t consumed; /* The offset of the wildcard in publish_with. The Topic Name starts at offset 4. */
};

/* Topic Names with a wildcard character in each position. */
const std::vector<InvalidName> INVALID_NAMES = {
  { "+", 4 },
  { "#", 4 },
  { "+/a", 4 },
  { "#/a", 4 },
  { "a/+", 6 },
  { "a/#", 6 },
  { "a+b", 5 },
  { "a#b", 5 },
  { "a/+/b", 6 },
  { "sport/tennis#", 16 },
  { "a/b+", 7 },
};

} // namespace

/**
 * TOPIC FILTERS
 */

TEST_CASE("v5 Topic Filter: the server accepts valid Topic Filters in a SUBSCRIBE, including filters that start "
          "with $ [MQTT-4.7.1-1] [MQTT-4.7.1-2] [MQTT-4.7.3-1]",
    "[v5][topics][decoder]") {
  std::string filter = GENERATE(from_range(VALID_FILTERS));

  Decoded result = decode_checked(a_connected_server, subscribe_with(str(filter)));

  INFO("topic filter " << quote(filter));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == subscribe_events(filter));
}

TEST_CASE("v5 Topic Filter: the server accepts valid Topic Filters in an UNSUBSCRIBE [MQTT-4.7.1-1] [MQTT-4.7.1-2] "
          "[MQTT-4.7.3-1]",
    "[v5][topics][decoder]") {
  std::string filter = GENERATE(from_range(VALID_FILTERS));

  Decoded result = decode_checked(a_connected_server, unsubscribe_with(str(filter)));

  INFO("topic filter " << quote(filter));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == unsubscribe_events(filter));
}

TEST_CASE("v5 Topic Filter: the server rejects an invalid Topic Filter in a SUBSCRIBE [MQTT-4.7.1-1] "
          "[MQTT-4.7.1-2] [MQTT-4.7.3-1]",
    "[v5][topics][decoder]") {
  InvalidFilter row = GENERATE(from_range(INVALID_FILTERS));

  Decoded result = decode_checked(a_connected_server, subscribe_with(str(row.filter)));

  INFO("topic filter " << quote(row.filter));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == row.consumed);
  REQUIRE(result.events == Events{ "subscribe_begin", "subscribe_properties_begin length=0" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 Topic Filter: the server rejects an invalid Topic Filter in an UNSUBSCRIBE [MQTT-4.7.1-1] "
          "[MQTT-4.7.1-2] [MQTT-4.7.3-1]",
    "[v5][topics][decoder]") {
  InvalidFilter row = GENERATE(from_range(INVALID_FILTERS));

  Decoded result = decode_checked(a_connected_server, unsubscribe_with(str(row.filter)));

  INFO("topic filter " << quote(row.filter));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == row.consumed);
  REQUIRE(result.events == Events{ "unsubscribe_begin", "unsubscribe_properties_begin length=0" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 Topic Filter: the client encodes valid Topic Filters in a SUBSCRIBE [MQTT-4.7.1-1] [MQTT-4.7.1-2]",
    "[v5][topics][encoder]") {
  std::string filter = GENERATE(from_range(VALID_FILTERS));
  EndpointPtr client = connected_client(5);
  mqtt_subscription storage;

  Encoded encoded = encode(*client, subscribe_message(utf8(filter), &storage));

  INFO("topic filter " << quote(filter));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == subscribe_with(str(filter)));
}

TEST_CASE("v5 Topic Filter: the client encodes valid Topic Filters in an UNSUBSCRIBE [MQTT-4.7.1-1] [MQTT-4.7.1-2]",
    "[v5][topics][encoder]") {
  std::string filter = GENERATE(from_range(VALID_FILTERS));
  EndpointPtr client = connected_client(5);
  mqtt_utf8_string view_of_filter = utf8(filter);

  Encoded encoded = encode(*client, unsubscribe_message(&view_of_filter));

  INFO("topic filter " << quote(filter));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == unsubscribe_with(str(filter)));
}

TEST_CASE("v5 Topic Filter: the client cannot encode an invalid Topic Filter in a SUBSCRIBE [MQTT-4.7.1-1] "
          "[MQTT-4.7.1-2] [MQTT-4.7.3-1]",
    "[v5][topics][encoder]") {
  InvalidFilter row = GENERATE(from_range(INVALID_FILTERS));
  EndpointPtr client = connected_client(5);
  mqtt_subscription storage;

  Encoded encoded = encode(*client, subscribe_message(utf8(row.filter), &storage));

  INFO("topic filter " << quote(row.filter));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 Topic Filter: the client cannot encode an invalid Topic Filter in an UNSUBSCRIBE [MQTT-4.7.1-1] "
          "[MQTT-4.7.1-2] [MQTT-4.7.3-1]",
    "[v5][topics][encoder]") {
  InvalidFilter row = GENERATE(from_range(INVALID_FILTERS));
  EndpointPtr client = connected_client(5);
  mqtt_utf8_string view_of_filter = utf8(row.filter);

  Encoded encoded = encode(*client, unsubscribe_message(&view_of_filter));

  INFO("topic filter " << quote(row.filter));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 Topic Filter: the server rejects a null character in a Topic Filter [MQTT-4.7.3-2] [MQTT-1.5.4-2]",
    "[v5][topics][decoder]") {
  Bytes filter = u16(3) + hex("61 00 62");
  bool unsubscribe = GENERATE(false, true);

  Decoded result = decode_checked(a_connected_server, unsubscribe ? unsubscribe_with(filter) : subscribe_with(filter));

  Events expected = unsubscribe ? Events{ "unsubscribe_begin", "unsubscribe_properties_begin length=0" }
                                : Events{ "subscribe_begin", "subscribe_properties_begin length=0" };
  INFO("unsubscribe " << unsubscribe);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 8);
  REQUIRE(result.events == expected);
}

TEST_CASE("v5 Topic Filter: the client cannot encode a null character in a Topic Filter [MQTT-4.7.3-2] "
          "[MQTT-1.5.4-2]",
    "[v5][topics][encoder]") {
  static const Bytes filter = hex("61 00 62");
  EndpointPtr client = connected_client(5);
  mqtt_subscription storage;

  Encoded encoded = encode(*client, subscribe_message(view(filter), &storage));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 Topic Filter: the server accepts a Topic Filter of 65535 bytes in a SUBSCRIBE [MQTT-4.7.3-3]",
    "[v5][topics][decoder]") {
  std::string filter = std::string(65533, 'a') + "/#";

  Decoded result = decode_checked(a_connected_server, subscribe_with(str(filter)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 1 + 3 + 2 + 1 + 2 + 65535 + 1);
  REQUIRE(result.events == subscribe_events(filter));
}

TEST_CASE("v5 Topic Filter: the server accepts a Topic Filter of 65535 bytes in an UNSUBSCRIBE [MQTT-4.7.3-3]",
    "[v5][topics][decoder]") {
  std::string filter = std::string(65535, 'b');

  Decoded result = decode_checked(a_connected_server, unsubscribe_with(str(filter)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == unsubscribe_events(filter));
}

TEST_CASE("v5 Topic Filter: the client encodes a Topic Filter of 65535 bytes [MQTT-4.7.3-3]",
    "[v5][topics][encoder]") {
  std::string filter = "+/" + std::string(65533, 'c');
  EndpointPtr client = connected_client(5);
  mqtt_subscription storage;

  Encoded encoded = encode(*client, subscribe_message(utf8(filter), &storage));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("82 85 80 04 00 01 00 ff ff") + raw(filter) + u8(0x00));
}

TEST_CASE("v5 Topic Filter: the server reports a Topic Filter byte for byte, with no normalization [MQTT-4.7.3-4]",
    "[v5][topics][decoder]") {
  /* "Caf" + U+00E9, "e" + U+0301 (not normalized), U+0378 (unassigned), a byte order mark, and mixed case. */
  std::string filter = "Caf\xc3\xa9/e\xcc\x81/\xcd\xb8/\xef\xbb\xbf/A b/a";

  Decoded result = decode_checked(a_connected_server, subscribe_with(str(filter)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events[2] == "topic_filter=\"Caf\\xc3\\xa9/e\\xcc\\x81/\\xcd\\xb8/\\xef\\xbb\\xbf/A b/a\"");
}

TEST_CASE("v5 Topic Filter: the client writes a Topic Filter byte for byte, with no normalization [MQTT-4.7.3-4]",
    "[v5][topics][encoder]") {
  std::string filter = "Caf\xc3\xa9/e\xcc\x81/\xcd\xb8/\xef\xbb\xbf/A b/a";
  EndpointPtr client = connected_client(5);
  mqtt_subscription storage;

  Encoded encoded = encode(*client, subscribe_message(utf8(filter), &storage));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("82 1c 00 01 00 00 16 43 61 66 c3 a9 2f 65 cc 81 2f cd b8 2f ef bb bf 2f 41 20 62 2f "
                               "61 00"));
}

/**
 * TOPIC NAMES
 */

TEST_CASE("v5 Topic Name: both sides accept valid Topic Names in a PUBLISH, including names that start with $ "
          "[MQTT-4.7.0-1]",
    "[v5][topics][decoder]") {
  std::string name = GENERATE(from_range(VALID_NAMES));
  bool server = GENERATE(true, false);

  Decoded result = decode_checked(server ? a_connected_server : a_connected_client, publish_with(str(name)));

  INFO("topic name " << quote(name) << " server " << server);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == publish_events(name));
}

TEST_CASE("v5 Topic Name: both sides reject a wildcard character in any position of a Topic Name [MQTT-4.7.0-1] "
          "[MQTT-3.3.2-2]",
    "[v5][topics][decoder]") {
  InvalidName row = GENERATE(from_range(INVALID_NAMES));
  bool server = GENERATE(true, false);

  Decoded result = decode_checked(server ? a_connected_server : a_connected_client, publish_with(str(row.name)));

  INFO("topic name " << quote(row.name) << " server " << server);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == row.consumed);
  REQUIRE(result.events == Events{ "publish_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 Topic Name: both sides encode valid Topic Names in a PUBLISH, including names that start with $ "
          "[MQTT-4.7.0-1]",
    "[v5][topics][encoder]") {
  std::string name = GENERATE(from_range(VALID_NAMES));
  bool server = GENERATE(true, false);
  EndpointPtr endpoint = server ? connected_server(5) : connected_client(5);

  Encoded encoded = encode(*endpoint, publish_message(utf8(name)));

  INFO("topic name " << quote(name) << " server " << server);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == publish_with(str(name)));
}

TEST_CASE("v5 Topic Name: neither side can encode a wildcard character in a Topic Name [MQTT-4.7.0-1] "
          "[MQTT-3.3.2-2]",
    "[v5][topics][encoder]") {
  InvalidName row = GENERATE(from_range(INVALID_NAMES));
  bool server = GENERATE(true, false);
  EndpointPtr endpoint = server ? connected_server(5) : connected_client(5);

  Encoded encoded = encode(*endpoint, publish_message(utf8(row.name)));

  INFO("topic name " << quote(row.name) << " server " << server);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 Topic Name: the server rejects an empty Topic Name without a Topic Alias [MQTT-4.7.3-1]",
    "[v5][topics][decoder]") {
  Decoded result = decode_checked(a_connected_server, publish_with(str("")));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 Topic Name: the client cannot encode an empty Topic Name without a Topic Alias [MQTT-4.7.3-1]",
    "[v5][topics][encoder]") {
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, publish_message(utf8("")));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 Topic Name: both sides reject a null character in a Topic Name [MQTT-4.7.3-2] [MQTT-1.5.4-2]",
    "[v5][topics][decoder]") {
  bool server = GENERATE(true, false);

  Decoded result =
      decode_checked(server ? a_connected_server : a_connected_client, publish_with(u16(3) + hex("61 00 62")));

  INFO("server " << server);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 5);
  REQUIRE(result.events == Events{ "publish_begin" });
}

TEST_CASE("v5 Topic Name: the client cannot encode a null character in a Topic Name [MQTT-4.7.3-2] [MQTT-1.5.4-2]",
    "[v5][topics][encoder]") {
  static const Bytes name = hex("61 00 62");
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, publish_message(view(name)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 Topic Name: the server accepts a Topic Name of 65535 bytes [MQTT-4.7.3-3]", "[v5][topics][decoder]") {
  std::string name = std::string(65534, 'n') + "/";

  Decoded result = decode_checked(a_connected_server, publish_with(str(name)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 1 + 3 + 2 + 65535 + 1 + 1);
  REQUIRE(result.events == publish_events(name));
}

TEST_CASE("v5 Topic Name: the client encodes a Topic Name of 65535 bytes [MQTT-4.7.3-3]", "[v5][topics][encoder]") {
  std::string name = std::string(65535, 'n');
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, publish_message(utf8(name)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("30 83 80 04 ff ff") + raw(name) + hex("00 78"));
}

TEST_CASE("v5 Topic Name: the server reports a Topic Name byte for byte, with no normalization [MQTT-4.7.3-4]",
    "[v5][topics][decoder]") {
  std::string name = "Caf\xc3\xa9/e\xcc\x81/\xcd\xb8/\xef\xbb\xbf/A b";

  Decoded result = decode_checked(a_connected_server, publish_with(str(name)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events[1] == "topic_name=\"Caf\\xc3\\xa9/e\\xcc\\x81/\\xcd\\xb8/\\xef\\xbb\\xbf/A b\"");
}
