#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

using Events = std::vector<std::string>;

namespace {

const Factory a_connected_server = [] { return connected_server(5); };
const Factory a_connected_client = [] { return connected_client(5); };

/* A SUBSCRIBE with the given Packet Identifier, properties, and payload. */
Bytes subscribe(uint16_t packet_identifier, const Bytes &properties, const Bytes &payload) {
  return packet(0x82, u16(packet_identifier) + properties + payload);
}

/* One Topic Filter and Subscription Options pair. */
Bytes pair(const std::string &filter, uint8_t options) {
  return str(filter) + u8(options);
}

std::string options_event(int qos, int no_local, int retain_as_published, int retain_handling) {
  return "subscription_options qos=" + std::to_string(qos) + " no_local=" + std::to_string(no_local) +
         " retain_as_published=" + std::to_string(retain_as_published) +
         " retain_handling=" + std::to_string(retain_handling);
}

std::string end_event(uint16_t packet_identifier) {
  return "subscribe_end packet_identifier=" + std::to_string(packet_identifier);
}

/* A server that sent a CONNACK with these properties. Each capability property defaults to 0 here. */
EndpointPtr server_announcing(uint64_t present) {
  mqtt_properties properties{};
  properties.present = present;
  mqtt_connack_message connack = connack_message();
  connack.properties = &properties;
  return connected_server(connect_v5(), connack);
}

/* A client that received a CONNACK with these properties. */
EndpointPtr client_told(const Bytes &connack_properties) {
  return connected_client(connect_message(5), connack_v5(props(connack_properties)));
}

mqtt_subscription subscription(const char *filter,
    unsigned qos = 0,
    unsigned no_local = 0,
    unsigned retain_as_published = 0,
    unsigned retain_handling = 0) {
  mqtt_subscription s{};
  s.topic_filter = utf8(filter);
  s.options.qos = qos & 3u;
  s.options.no_local = no_local & 1u;
  s.options.retain_as_published = retain_as_published & 1u;
  s.options.retain_handling = retain_handling & 3u;
  return s;
}

mqtt_subscribe_message subscribe_message(uint16_t packet_identifier,
    const mqtt_subscription *subscriptions,
    size_t count,
    const mqtt_properties *properties = nullptr) {
  mqtt_subscribe_message m{};
  m.packet_identifier = packet_identifier;
  m.properties = properties;
  m.subscriptions = subscriptions;
  m.subscriptions_count = count;
  return m;
}

} // namespace

/**
 * DECODER
 */

TEST_CASE("v5 SUBSCRIBE: the server decodes a SUBSCRIBE with one Topic Filter [MQTT-3.8.1-1] [MQTT-3.8.3-1] "
          "[MQTT-3.8.3-2]",
    "[v5][subscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("82 07 00 01 00 00 01 61 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 9);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=0",
                               "topic_filter=\"a\"",
                               options_event(0, 0, 0, 0),
                               end_event(1) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 SUBSCRIBE: the server decodes each pair in order, a Topic Filter then its Subscription Options "
          "[MQTT-3.8.3-2]",
    "[v5][subscribe][decoder]") {
  /* The example in the specification: Packet Identifier 10, "a/b" with QoS 1, and "c/d" with QoS 2. */
  Bytes bytes = hex("82 0f 00 0a 00 00 03 61 2f 62 01 00 03 63 2f 64 02");

  Decoded result = decode_checked(a_connected_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 17);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=0",
                               "topic_filter=\"a/b\"",
                               options_event(1, 0, 0, 0),
                               "topic_filter=\"c/d\"",
                               options_event(2, 0, 0, 0),
                               end_event(10) });
}

TEST_CASE("v5 SUBSCRIBE: the server decodes many pairs", "[v5][subscribe][decoder]") {
  Bytes payload = pair("a", 0x00) + pair("b/c", 0x01) + pair("d/+", 0x02) + pair("#", 0x2E);

  Decoded result = decode_checked(a_connected_server, subscribe(7, props(), payload));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=0",
                               "topic_filter=\"a\"",
                               options_event(0, 0, 0, 0),
                               "topic_filter=\"b/c\"",
                               options_event(1, 0, 0, 0),
                               "topic_filter=\"d/+\"",
                               options_event(2, 0, 0, 0),
                               "topic_filter=\"#\"",
                               options_event(2, 1, 1, 2),
                               end_event(7) });
}

TEST_CASE("v5 SUBSCRIBE: the server accepts Packet Identifiers 1 and 65535", "[v5][subscribe][decoder]") {
  uint16_t packet_identifier = GENERATE(1, 65535);

  Decoded result = decode_checked(a_connected_server, subscribe(packet_identifier, props(), pair("a", 0)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == end_event(packet_identifier));
}

TEST_CASE("v5 SUBSCRIBE: the server rejects a Packet Identifier of 0 [MQTT-2.2.1-3]", "[v5][subscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, subscribe(0, props(), pair("a", 0)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "subscribe_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 SUBSCRIBE: the server rejects fixed header flags other than 0010 and closes the connection "
          "[MQTT-3.8.1-1] [MQTT-2.1.3-1]",
    "[v5][subscribe][decoder]") {
  uint8_t first_byte = GENERATE(0x80, 0x81, 0x83, 0x86, 0x8A, 0x8F);
  Bytes bytes = subscribe(1, props(), pair("a", 0));
  bytes[0] = first_byte;

  Decoded result = decode_checked(a_connected_server, bytes);

  INFO("first byte " << to_hex(u8(first_byte)));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

namespace {
struct OptionsRow {
  uint8_t byte;
  std::string event;
};
const std::vector<OptionsRow> VALID_OPTIONS = {
  { 0x00, options_event(0, 0, 0, 0) },
  { 0x01, options_event(1, 0, 0, 0) },
  { 0x02, options_event(2, 0, 0, 0) },
  { 0x04, options_event(0, 1, 0, 0) },
  { 0x08, options_event(0, 0, 1, 0) },
  { 0x10, options_event(0, 0, 0, 1) },
  { 0x20, options_event(0, 0, 0, 2) },
  { 0x1E, options_event(2, 1, 1, 1) },
  { 0x2D, options_event(1, 1, 1, 2) },
};
} // namespace

TEST_CASE("v5 SUBSCRIBE: the server decodes every valid Subscription Options value", "[v5][subscribe][decoder]") {
  OptionsRow row = GENERATE(from_range(VALID_OPTIONS));

  Decoded result = decode_checked(a_connected_server, subscribe(1, props(), pair("a", row.byte)));

  INFO("options " << to_hex(u8(row.byte)));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events ==
          Events{ "subscribe_begin", "subscribe_properties_begin length=0", "topic_filter=\"a\"", row.event,
              end_event(1) });
}

TEST_CASE("v5 SUBSCRIBE: the server rejects a Maximum QoS of 3", "[v5][subscribe][decoder]") {
  uint8_t options = GENERATE(0x03, 0x07, 0x2F);

  Decoded result = decode_checked(a_connected_server, subscribe(1, props(), pair("a", options)));

  INFO("options " << to_hex(u8(options)));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 8);
  REQUIRE(result.events == Events{ "subscribe_begin", "subscribe_properties_begin length=0", "topic_filter=\"a\"" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 SUBSCRIBE: the server rejects a Retain Handling of 3", "[v5][subscribe][decoder]") {
  uint8_t options = GENERATE(0x30, 0x3E);

  Decoded result = decode_checked(a_connected_server, subscribe(1, props(), pair("a", options)));

  INFO("options " << to_hex(u8(options)));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 8);
  REQUIRE(result.events == Events{ "subscribe_begin", "subscribe_properties_begin length=0", "topic_filter=\"a\"" });
}

TEST_CASE("v5 SUBSCRIBE: the server rejects set reserved bits in the Subscription Options [MQTT-3.8.3-5]",
    "[v5][subscribe][decoder]") {
  uint8_t options = GENERATE(0x40, 0x80, 0xC0, 0x41, 0x6E);

  Decoded result = decode_checked(a_connected_server, subscribe(1, props(), pair("a", options)));

  INFO("options " << to_hex(u8(options)));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 8);
  REQUIRE(result.events == Events{ "subscribe_begin", "subscribe_properties_begin length=0", "topic_filter=\"a\"" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 SUBSCRIBE: the server rejects set reserved bits in a later pair [MQTT-3.8.3-5]",
    "[v5][subscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, subscribe(1, props(), pair("a", 0x01) + pair("b", 0x80)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 12);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=0",
                               "topic_filter=\"a\"",
                               options_event(1, 0, 0, 0),
                               "topic_filter=\"b\"" });
}

TEST_CASE("v5 SUBSCRIBE: the server rejects No Local on a Shared Subscription [MQTT-3.8.3-4]",
    "[v5][subscribe][decoder]") {
  uint8_t options = GENERATE(0x04, 0x06, 0x2C);

  Decoded result = decode_checked(a_connected_server, subscribe(1, props(), pair("$share/g/a", options)));

  INFO("options " << to_hex(u8(options)));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 17);
  REQUIRE(result.events ==
          Events{ "subscribe_begin", "subscribe_properties_begin length=0", "topic_filter=\"$share/g/a\"" });
}

TEST_CASE("v5 SUBSCRIBE: the server accepts No Local on a Non-shared Subscription", "[v5][subscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, subscribe(1, props(), pair("a", 0x04)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events[3] == options_event(0, 1, 0, 0));
}

TEST_CASE("v5 SUBSCRIBE: the server rejects a SUBSCRIBE with no payload [MQTT-3.8.3-2]", "[v5][subscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, subscribe(1, props(), {}));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "subscribe_begin", "subscribe_properties_begin length=0" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 SUBSCRIBE: the server rejects a SUBSCRIBE with no payload and User Properties [MQTT-3.8.3-2]",
    "[v5][subscribe][decoder]") {
  Bytes properties = prop_user("k", "v");

  Decoded result = decode_checked(a_connected_server, subscribe(1, props(properties), {}));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=" + std::to_string(properties.size()),
                               "property user_property=\"k\"=\"v\"" });
}

TEST_CASE("v5 SUBSCRIBE: the server rejects a SUBSCRIBE with no Property Length", "[v5][subscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, packet(0x82, u16(1)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "subscribe_begin" });
}

TEST_CASE("v5 SUBSCRIBE: the server rejects a Topic Filter with no Subscription Options", "[v5][subscribe][decoder]") {
  Bytes payload = GENERATE(str("a"), pair("a", 0) + str("b"));

  Decoded result = decode_checked(a_connected_server, subscribe(1, props(), payload));

  INFO("payload " << to_hex(payload));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 SUBSCRIBE: the server rejects a Topic Filter longer than the packet", "[v5][subscribe][decoder]") {
  Bytes payload = GENERATE(u16(5) + raw("a"), hex("00"), pair("a", 0) + hex("00"));

  Decoded result = decode_checked(a_connected_server, subscribe(1, props(), payload));

  INFO("payload " << to_hex(payload));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 SUBSCRIBE: the server rejects a Topic Filter that is not valid UTF-8 [MQTT-3.8.3-1] [MQTT-1.5.4-1] "
          "[MQTT-1.5.4-2]",
    "[v5][subscribe][decoder]") {
  Bytes filter = GENERATE(hex("00 01 ff"), hex("00 02 c3 28"), hex("00 03 ed a0 80"), hex("00 02 c0 80"),
      hex("00 01 00"), hex("00 01 c3"));

  Decoded result = decode_checked(a_connected_server, subscribe(1, props(), filter + u8(0)));

  INFO("topic filter " << to_hex(filter));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "subscribe_begin", "subscribe_properties_begin length=0" });
}

TEST_CASE("v5 SUBSCRIBE: the server rejects an invalid Topic Filter [MQTT-4.7.1-1] [MQTT-4.7.1-2] [MQTT-4.7.3-1]",
    "[v5][subscribe][decoder]") {
  std::string filter = GENERATE("a/#/b", "sport+", "");

  Decoded result = decode_checked(a_connected_server, subscribe(1, props(), pair(filter, 0)));

  INFO("topic filter \"" << filter << "\"");
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "subscribe_begin", "subscribe_properties_begin length=0" });
}

TEST_CASE("v5 SUBSCRIBE: the server decodes a Subscription Identifier from 1 to 268435455",
    "[v5][subscribe][decoder]") {
  uint32_t identifier = GENERATE(1u, 127u, 128u, 16383u, 16384u, 268435455u);
  Bytes properties = prop_vbi(0x0B, identifier);

  Decoded result = decode_checked(a_connected_server, subscribe(1, props(properties), pair("a", 1)));

  INFO("subscription identifier " << identifier);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=" + std::to_string(properties.size()),
                               "property subscription_identifier=" + std::to_string(identifier),
                               "topic_filter=\"a\"",
                               options_event(1, 0, 0, 0),
                               end_event(1) });
}

TEST_CASE("v5 SUBSCRIBE: the server rejects a Subscription Identifier of 0", "[v5][subscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, subscribe(1, props(prop_vbi(0x0B, 0)), pair("a", 0)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "subscribe_begin", "subscribe_properties_begin length=2" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 SUBSCRIBE: the server rejects a Subscription Identifier that appears twice", "[v5][subscribe][decoder]") {
  Bytes second = GENERATE(prop_vbi(0x0B, 1), prop_vbi(0x0B, 2));
  Bytes properties = prop_vbi(0x0B, 1) + second;

  Decoded result = decode_checked(a_connected_server, subscribe(1, props(properties), pair("a", 0)));

  INFO("second property " << to_hex(second));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=4",
                               "property subscription_identifier=1" });
}

TEST_CASE("v5 SUBSCRIBE: the server decodes User Properties in order, with a Subscription Identifier",
    "[v5][subscribe][decoder]") {
  Bytes properties = prop_user("a", "1") + prop_vbi(0x0B, 300) + prop_user("a", "2") + prop_user("", "");

  Decoded result = decode_checked(a_connected_server, subscribe(9, props(properties), pair("x/y", 2)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=" + std::to_string(properties.size()),
                               "property user_property=\"a\"=\"1\"",
                               "property subscription_identifier=300",
                               "property user_property=\"a\"=\"2\"",
                               "property user_property=\"\"=\"\"",
                               "topic_filter=\"x/y\"",
                               options_event(2, 0, 0, 0),
                               end_event(9) });
}

TEST_CASE("v5 SUBSCRIBE: the server rejects a property that SUBSCRIBE does not allow", "[v5][subscribe][decoder]") {
  Bytes property = GENERATE(prop_byte(0x01, 0),
      prop_u32(0x02, 1),
      prop_str(0x03, "t"),
      prop_str(0x08, "t"),
      prop_bin(0x09, raw("c")),
      prop_u32(0x11, 1),
      prop_str(0x12, "id"),
      prop_u16(0x13, 1),
      prop_str(0x15, "m"),
      prop_bin(0x16, raw("d")),
      prop_byte(0x17, 1),
      prop_u32(0x18, 1),
      prop_byte(0x19, 1),
      prop_str(0x1A, "r"),
      prop_str(0x1C, "s"),
      prop_str(0x1F, "r"),
      prop_u16(0x21, 1),
      prop_u16(0x22, 1),
      prop_u16(0x23, 1),
      prop_byte(0x24, 1),
      prop_byte(0x25, 1),
      prop_u32(0x27, 100),
      prop_byte(0x28, 1),
      prop_byte(0x29, 1),
      prop_byte(0x2A, 1));

  Decoded result = decode_checked(a_connected_server, subscribe(1, props(property), pair("a", 0)));

  INFO("property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 5);
  REQUIRE(result.events ==
          Events{ "subscribe_begin", "subscribe_properties_begin length=" + std::to_string(property.size()) });
}

TEST_CASE("v5 SUBSCRIBE: the client rejects a SUBSCRIBE from the server", "[v5][subscribe][decoder]") {
  Decoded result = decode_checked(a_connected_client, subscribe(1, props(), pair("a", 0)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 SUBSCRIBE: the server rejects a SUBSCRIBE before CONNECT [MQTT-3.1.0-1]", "[v5][subscribe][decoder]") {
  Factory a_new_server = [] { return new_server(); };

  Decoded result = decode_checked(a_new_server, subscribe(1, props(), pair("a", 0)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
}

TEST_CASE("v5 SUBSCRIBE: the server accepts a SUBSCRIBE before it sends CONNACK", "[v5][subscribe][decoder]") {
  Factory connecting = [] { return server_after(connect_v5()); };

  Decoded result = decode_checked(connecting, subscribe(1, props(), pair("a", 0)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == end_event(1));
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 SUBSCRIBE: the server rejects a SUBSCRIBE during enhanced authentication [MQTT-3.1.2-30]",
    "[v5][subscribe][decoder]") {
  Factory enhanced = [] { return server_after(connect_v5(props(prop_str(0x15, "SCRAM")))); };

  Decoded result = decode_checked(enhanced, subscribe(1, props(), pair("a", 0)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
}

TEST_CASE("v5 SUBSCRIBE: a server that announced Wildcard Subscription Available 0 rejects a wildcard Topic Filter",
    "[v5][subscribe][decoder]") {
  Factory no_wildcards = [] { return server_announcing(MQTT_PROPERTY(0x28)); };
  std::string filter = GENERATE("+", "#", "a/+", "a/#", "$share/g/a/+");

  Decoded result = decode_checked(no_wildcards, subscribe(1, props(), pair(filter, 0)));

  INFO("topic filter " << filter);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_WILDCARD_SUBSCRIPTIONS_NOT_SUPPORTED);
  REQUIRE(result.consumed == 6 + filter.size());
  REQUIRE(result.events == Events{ "subscribe_begin", "subscribe_properties_begin length=0" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 SUBSCRIBE: a server that announced Wildcard Subscription Available 0 accepts a Topic Filter with no "
          "wildcard",
    "[v5][subscribe][decoder]") {
  Factory no_wildcards = [] { return server_announcing(MQTT_PROPERTY(0x28)); };

  Decoded result = decode_checked(no_wildcards, subscribe(1, props(), pair("a/b", 0) + pair("$share/g/c", 1)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=0",
                               "topic_filter=\"a/b\"",
                               options_event(0, 0, 0, 0),
                               "topic_filter=\"$share/g/c\"",
                               options_event(1, 0, 0, 0),
                               end_event(1) });
}

TEST_CASE("v5 SUBSCRIBE: a server that announced Wildcard Subscription Available 0 rejects a wildcard in a later "
          "pair",
    "[v5][subscribe][decoder]") {
  Factory no_wildcards = [] { return server_announcing(MQTT_PROPERTY(0x28)); };

  Decoded result = decode_checked(no_wildcards, subscribe(1, props(), pair("a", 0) + pair("b/#", 0)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_WILDCARD_SUBSCRIPTIONS_NOT_SUPPORTED);
  REQUIRE(result.consumed == 13);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=0",
                               "topic_filter=\"a\"",
                               options_event(0, 0, 0, 0) });
}

TEST_CASE("v5 SUBSCRIBE: a server that announced Subscription Identifier Available 0 rejects a Subscription "
          "Identifier",
    "[v5][subscribe][decoder]") {
  Factory no_identifiers = [] { return server_announcing(MQTT_PROPERTY(0x29)); };

  Decoded result = decode_checked(no_identifiers, subscribe(1, props(prop_vbi(0x0B, 1)), pair("a", 0)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_SUBSCRIPTION_IDENTIFIERS_NOT_SUPPORTED);
  REQUIRE(result.events == Events{ "subscribe_begin", "subscribe_properties_begin length=2" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 SUBSCRIBE: a server that announced Subscription Identifier Available 0 accepts a SUBSCRIBE without "
          "one",
    "[v5][subscribe][decoder]") {
  Factory no_identifiers = [] { return server_announcing(MQTT_PROPERTY(0x29)); };

  Decoded result = decode_checked(no_identifiers, subscribe(1, props(prop_user("k", "v")), pair("a", 0)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == end_event(1));
}

TEST_CASE("v5 SUBSCRIBE: a server that announced Shared Subscription Available 0 rejects a Shared Subscription",
    "[v5][subscribe][decoder]") {
  Factory no_shared = [] { return server_announcing(MQTT_PROPERTY(0x2A)); };

  Decoded result = decode_checked(no_shared, subscribe(1, props(), pair("a", 0) + pair("$share/g/a/b", 0)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_SHARED_SUBSCRIPTIONS_NOT_SUPPORTED);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=0",
                               "topic_filter=\"a\"",
                               options_event(0, 0, 0, 0) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 SUBSCRIBE: a server that announced all capabilities as 1 accepts each kind of subscription",
    "[v5][subscribe][decoder]") {
  Factory all_available = [] {
    mqtt_properties properties{};
    properties.present = MQTT_PROPERTY(0x28) | MQTT_PROPERTY(0x29) | MQTT_PROPERTY(0x2A);
    properties.wildcard_subscription_available = 1;
    properties.subscription_identifier_available = 1;
    properties.shared_subscription_available = 1;
    mqtt_connack_message connack = connack_message();
    connack.properties = &properties;
    return connected_server(connect_v5(), connack);
  };

  Decoded result =
      decode_checked(all_available, subscribe(1, props(prop_vbi(0x0B, 4)), pair("a/+", 0) + pair("$share/g/#", 0)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=2",
                               "property subscription_identifier=4",
                               "topic_filter=\"a/+\"",
                               options_event(0, 0, 0, 0),
                               "topic_filter=\"$share/g/#\"",
                               options_event(0, 0, 0, 0),
                               end_event(1) });
}

TEST_CASE("v5 SUBSCRIBE: the server rejects a SUBSCRIBE larger than the Maximum Packet Size it announced",
    "[v5][subscribe][decoder]") {
  Factory small = [] {
    mqtt_properties properties{};
    properties.present = MQTT_PROPERTY(0x27);
    properties.maximum_packet_size = 8;
    mqtt_connack_message connack = connack_message();
    connack.properties = &properties;
    return connected_server(connect_v5(), connack);
  };

  Decoded result = decode_checked(small, hex("82 07 00 01 00 00 01 61 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(result.consumed == 1);
  REQUIRE(result.events.empty());
}

/**
 * ENCODER
 */

TEST_CASE("v5 SUBSCRIBE: the client encodes a SUBSCRIBE with one Topic Filter [MQTT-3.8.1-1] [MQTT-2.2.2-1]",
    "[v5][subscribe][encoder]") {
  EndpointPtr client = connected_client(5);
  mqtt_subscription subscriptions[] = { subscription("a") };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("82 07 00 01 00 00 01 61 00"));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 SUBSCRIBE: the client encodes pairs in array order [MQTT-3.8.3-1] [MQTT-3.8.3-2]",
    "[v5][subscribe][encoder]") {
  EndpointPtr client = connected_client(5);
  mqtt_subscription subscriptions[] = { subscription("a/b", 1), subscription("c/d", 2) };

  Encoded encoded = encode(*client, message_of(subscribe_message(10, subscriptions, 2)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("82 0f 00 0a 00 00 03 61 2f 62 01 00 03 63 2f 64 02"));
}

TEST_CASE("v5 SUBSCRIBE: the client encodes an empty properties struct as a Property Length of 0 [MQTT-2.2.2-1]",
    "[v5][subscribe][encoder]") {
  EndpointPtr client = connected_client(5);
  mqtt_properties properties{};
  mqtt_subscription subscriptions[] = { subscription("a") };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 1, &properties)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("82 07 00 01 00 00 01 61 00"));
}

namespace {
struct EncodeOptionsRow {
  unsigned qos;
  unsigned no_local;
  unsigned retain_as_published;
  unsigned retain_handling;
  uint8_t byte;
};
const std::vector<EncodeOptionsRow> ENCODE_OPTIONS = {
  { 0, 0, 0, 0, 0x00 },
  { 1, 0, 0, 0, 0x01 },
  { 2, 0, 0, 0, 0x02 },
  { 0, 1, 0, 0, 0x04 },
  { 0, 0, 1, 0, 0x08 },
  { 0, 0, 0, 1, 0x10 },
  { 0, 0, 0, 2, 0x20 },
  { 2, 1, 1, 1, 0x1E },
  { 1, 1, 1, 2, 0x2D },
};
} // namespace

TEST_CASE("v5 SUBSCRIBE: the client encodes every valid Subscription Options value with the reserved bits 0 "
          "[MQTT-3.8.3-5]",
    "[v5][subscribe][encoder]") {
  EncodeOptionsRow row = GENERATE(from_range(ENCODE_OPTIONS));
  EndpointPtr client = connected_client(5);
  mqtt_subscription subscriptions[] = { subscription(
      "a", row.qos, row.no_local, row.retain_as_published, row.retain_handling) };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 1)));

  INFO("expected options " << to_hex(u8(row.byte)));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("82 07 00 01 00 00 01 61") + u8(row.byte));
}

TEST_CASE("v5 SUBSCRIBE: the client encodes a Subscription Identifier and User Properties in order",
    "[v5][subscribe][encoder]") {
  uint32_t identifier = GENERATE(1u, 268435455u);
  const mqtt_intv identifiers[] = { identifier };
  const mqtt_user_property users[] = { { utf8("a"), utf8("1") }, { utf8("a"), utf8("2") } };
  mqtt_properties properties{};
  properties.subscription_identifiers = identifiers;
  properties.subscription_identifiers_count = 1;
  properties.user_properties = users;
  properties.user_properties_count = 2;
  EndpointPtr client = connected_client(5);
  mqtt_subscription subscriptions[] = { subscription("x/y", 2) };

  Encoded encoded = encode(*client, message_of(subscribe_message(9, subscriptions, 1, &properties)));

  Bytes expected_properties = prop_vbi(0x0B, identifier) + prop_user("a", "1") + prop_user("a", "2");
  INFO("subscription identifier " << identifier);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == subscribe(9, props(expected_properties), pair("x/y", 2)));
}

TEST_CASE("v5 SUBSCRIBE: a server decodes what a client encodes", "[v5][subscribe][encoder][decoder]") {
  Pair pair_of = connected_pair(5);
  const mqtt_intv identifiers[] = { 77 };
  mqtt_properties properties{};
  properties.subscription_identifiers = identifiers;
  properties.subscription_identifiers_count = 1;
  mqtt_subscription subscriptions[] = { subscription("a/+", 1, 1, 0, 2), subscription("$share/g/b", 2, 0, 1, 1) };

  Decoded result = send(*pair_of.client, *pair_of.server, message_of(subscribe_message(500, subscriptions, 2,
                                                                           &properties)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=2",
                               "property subscription_identifier=77",
                               "topic_filter=\"a/+\"",
                               options_event(1, 1, 0, 2),
                               "topic_filter=\"$share/g/b\"",
                               options_event(2, 0, 1, 1),
                               end_event(500) });
}

TEST_CASE("v5 SUBSCRIBE: the client cannot encode a Packet Identifier of 0 [MQTT-2.2.1-3]",
    "[v5][subscribe][encoder]") {
  EndpointPtr client = connected_client(5);
  mqtt_subscription subscriptions[] = { subscription("a") };

  Encoded encoded = encode(*client, message_of(subscribe_message(0, subscriptions, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 SUBSCRIBE: the client cannot encode a SUBSCRIBE with no Topic Filters [MQTT-3.8.3-2]",
    "[v5][subscribe][encoder]") {
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(subscribe_message(1, nullptr, 0)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 SUBSCRIBE: the client cannot encode a Maximum QoS of 3 or a Retain Handling of 3",
    "[v5][subscribe][encoder]") {
  EndpointPtr client = connected_client(5);
  mqtt_subscription bad = GENERATE(subscription("a", 3), subscription("a", 0, 0, 0, 3));
  mqtt_subscription subscriptions[] = { subscription("b"), bad };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 2)));

  INFO("qos " << bad.options.qos << " retain handling " << bad.options.retain_handling);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 SUBSCRIBE: the client cannot encode No Local on a Shared Subscription [MQTT-3.8.3-4]",
    "[v5][subscribe][encoder]") {
  EndpointPtr client = connected_client(5);
  mqtt_subscription subscriptions[] = { subscription("$share/g/a", 1, 1) };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 SUBSCRIBE: the client cannot encode a Topic Filter that is not valid UTF-8 [MQTT-3.8.3-1] "
          "[MQTT-1.5.4-1] [MQTT-1.5.4-2]",
    "[v5][subscribe][encoder]") {
  static const Bytes ill_formed = hex("61 ff");
  static const Bytes surrogate = hex("ed a0 80");
  static const Bytes null_character = hex("61 00 62");
  const Bytes &text = GENERATE(std::cref(ill_formed), std::cref(surrogate), std::cref(null_character));
  EndpointPtr client = connected_client(5);
  mqtt_subscription s = subscription("");
  s.topic_filter = mqtt_utf8_string{ static_cast<mqtt_int2>(text.size()), text.data() };
  mqtt_subscription subscriptions[] = { s };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 1)));

  INFO("topic filter " << to_hex(text));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 SUBSCRIBE: the client cannot encode an invalid Topic Filter [MQTT-4.7.1-1] [MQTT-4.7.1-2] "
          "[MQTT-4.7.3-1]",
    "[v5][subscribe][encoder]") {
  const char *filter = GENERATE("a/#/b", "sport+", "");
  EndpointPtr client = connected_client(5);
  mqtt_subscription subscriptions[] = { subscription(filter) };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 1)));

  INFO("topic filter \"" << filter << "\"");
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 SUBSCRIBE: the client cannot encode a Subscription Identifier of 0 or two Subscription Identifiers",
    "[v5][subscribe][encoder]") {
  static const mqtt_intv zero[] = { 0 };
  static const mqtt_intv two[] = { 1, 2 };
  size_t which = GENERATE(0u, 1u);
  mqtt_properties properties{};
  properties.subscription_identifiers = which == 0 ? zero : two;
  properties.subscription_identifiers_count = which == 0 ? 1 : 2;
  EndpointPtr client = connected_client(5);
  mqtt_subscription subscriptions[] = { subscription("a") };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 1, &properties)));

  INFO("subscription identifiers " << properties.subscription_identifiers_count);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 SUBSCRIBE: the client cannot encode a Subscription Identifier above 268435455",
    "[v5][subscribe][encoder]") {
  const mqtt_intv identifiers[] = { 268435456u };
  mqtt_properties properties{};
  properties.subscription_identifiers = identifiers;
  properties.subscription_identifiers_count = 1;
  EndpointPtr client = connected_client(5);
  mqtt_subscription subscriptions[] = { subscription("a") };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 1, &properties)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 SUBSCRIBE: the client cannot encode a property that SUBSCRIBE does not allow",
    "[v5][subscribe][encoder]") {
  uint64_t present = GENERATE(MQTT_PROPERTY(0x01), MQTT_PROPERTY(0x11), MQTT_PROPERTY(0x1F), MQTT_PROPERTY(0x23),
      MQTT_PROPERTY(0x27), MQTT_PROPERTY(0x2A));
  mqtt_properties properties{};
  properties.present = present;
  properties.maximum_packet_size = 100;
  properties.topic_alias = 1;
  properties.reason_string = utf8("r");
  EndpointPtr client = connected_client(5);
  mqtt_subscription subscriptions[] = { subscription("a") };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 1, &properties)));

  INFO("present " << present);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 SUBSCRIBE: the server cannot encode a SUBSCRIBE", "[v5][subscribe][encoder]") {
  EndpointPtr server = connected_server(5);
  mqtt_subscription subscriptions[] = { subscription("a") };

  Encoded encoded = encode(*server, message_of(subscribe_message(1, subscriptions, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 SUBSCRIBE: the client cannot encode a SUBSCRIBE before CONNECT [MQTT-3.1.0-1]",
    "[v5][subscribe][encoder]") {
  EndpointPtr client = new_client();
  mqtt_subscription subscriptions[] = { subscription("a") };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
}

TEST_CASE("v5 SUBSCRIBE: the client can encode a SUBSCRIBE before CONNACK", "[v5][subscribe][encoder]") {
  EndpointPtr client = client_after(connect_message(5));
  mqtt_subscription subscriptions[] = { subscription("a") };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("82 07 00 01 00 00 01 61 00"));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 SUBSCRIBE: the client cannot encode a SUBSCRIBE after a CONNACK that refused the connection",
    "[v5][subscribe][encoder]") {
  EndpointPtr client = client_after(connect_message(5));
  Decoded refused = decode(*client, connack_v5(props(), 0, 0x87));
  REQUIRE(refused.result == MQTT_RESULT_CLOSE_CONNECTION);
  mqtt_subscription subscriptions[] = { subscription("a") };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 SUBSCRIBE: the client cannot encode a wildcard Topic Filter after the server announced Wildcard "
          "Subscription Available 0",
    "[v5][subscribe][encoder]") {
  const char *filter = GENERATE("+", "#", "a/+", "a/#", "$share/g/a/+");
  EndpointPtr client = client_told(prop_byte(0x28, 0));
  mqtt_subscription subscriptions[] = { subscription("b"), subscription(filter) };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 2)));

  INFO("topic filter " << filter);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_WILDCARD_SUBSCRIPTIONS_NOT_SUPPORTED);
}

TEST_CASE("v5 SUBSCRIBE: the client encodes a Topic Filter with no wildcard after the server announced Wildcard "
          "Subscription Available 0",
    "[v5][subscribe][encoder]") {
  EndpointPtr client = client_told(prop_byte(0x28, 0));
  mqtt_subscription subscriptions[] = { subscription("a/b") };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == subscribe(1, props(), pair("a/b", 0)));
}

TEST_CASE("v5 SUBSCRIBE: the client cannot encode a Subscription Identifier after the server announced "
          "Subscription Identifier Available 0",
    "[v5][subscribe][encoder]") {
  const mqtt_intv identifiers[] = { 1 };
  mqtt_properties properties{};
  properties.subscription_identifiers = identifiers;
  properties.subscription_identifiers_count = 1;
  EndpointPtr client = client_told(prop_byte(0x29, 0));
  mqtt_subscription subscriptions[] = { subscription("a") };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 1, &properties)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_SUBSCRIPTION_IDENTIFIERS_NOT_SUPPORTED);
}

TEST_CASE("v5 SUBSCRIBE: the client cannot encode a Shared Subscription after the server announced Shared "
          "Subscription Available 0",
    "[v5][subscribe][encoder]") {
  EndpointPtr client = client_told(prop_byte(0x2A, 0));
  mqtt_subscription subscriptions[] = { subscription("a"), subscription("$share/g/a") };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 2)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_SHARED_SUBSCRIPTIONS_NOT_SUPPORTED);
}

TEST_CASE("v5 SUBSCRIBE: the client cannot encode a SUBSCRIBE larger than the server's Maximum Packet Size "
          "[MQTT-3.2.2-15]",
    "[v5][subscribe][encoder]") {
  EndpointPtr client = client_told(prop_u32(0x27, 8));
  mqtt_subscription subscriptions[] = { subscription("a") };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
}

TEST_CASE("v5 SUBSCRIBE: the client encodes a SUBSCRIBE equal to the server's Maximum Packet Size [MQTT-3.2.2-15]",
    "[v5][subscribe][encoder]") {
  EndpointPtr client = client_told(prop_u32(0x27, 9));
  mqtt_subscription subscriptions[] = { subscription("a") };

  Encoded encoded = encode(*client, message_of(subscribe_message(1, subscriptions, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("82 07 00 01 00 00 01 61 00"));
}
