#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

using Events = std::vector<std::string>;

namespace {

const Factory a_connected_server = [] { return connected_server(5); };
const Factory a_connected_client = [] { return connected_client(5); };

Bytes unsubscribe(uint16_t packet_identifier, const Bytes &properties, const Bytes &payload) {
  return packet(0xA2, u16(packet_identifier) + properties + payload);
}

std::string end_event(uint16_t packet_identifier) {
  return "unsubscribe_end packet_identifier=" + std::to_string(packet_identifier);
}

mqtt_unsubscribe_message unsubscribe_message(uint16_t packet_identifier,
    const mqtt_utf8_string *filters,
    size_t count,
    const mqtt_properties *properties = nullptr) {
  mqtt_unsubscribe_message m{};
  m.packet_identifier = packet_identifier;
  m.properties = properties;
  m.topic_filters = filters;
  m.topic_filters_count = count;
  return m;
}

/* A server that sent a CONNACK that announced these capabilities as 0. */
EndpointPtr server_announcing(uint64_t present) {
  mqtt_properties properties{};
  properties.present = present;
  mqtt_connack_message connack = connack_message();
  connack.properties = &properties;
  return connected_server(connect_v5(), connack);
}

} // namespace

/**
 * DECODER
 */

TEST_CASE("v5 UNSUBSCRIBE: the server decodes an UNSUBSCRIBE with one Topic Filter [MQTT-3.10.1-1] [MQTT-3.10.3-1] "
          "[MQTT-3.10.3-2]",
    "[v5][unsubscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("a2 06 00 01 00 00 01 61"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 8);
  REQUIRE(result.events ==
          Events{ "unsubscribe_begin", "unsubscribe_properties_begin length=0", "topic_filter=\"a\"", end_event(1) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 UNSUBSCRIBE: the server decodes the Topic Filters in wire order [MQTT-3.10.3-2]",
    "[v5][unsubscribe][decoder]") {
  /* The example in the specification: "a/b" and "c/d", with Packet Identifier 10. */
  Bytes bytes = hex("a2 0d 00 0a 00 00 03 61 2f 62 00 03 63 2f 64");

  Decoded result = decode_checked(a_connected_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 15);
  REQUIRE(result.events == Events{ "unsubscribe_begin",
                               "unsubscribe_properties_begin length=0",
                               "topic_filter=\"a/b\"",
                               "topic_filter=\"c/d\"",
                               end_event(10) });
}

TEST_CASE("v5 UNSUBSCRIBE: the server decodes wildcard and shared Topic Filters", "[v5][unsubscribe][decoder]") {
  Bytes payload = str("#") + str("a/+") + str("$share/g/b") + str("/");

  Decoded result = decode_checked(a_connected_server, unsubscribe(2, props(), payload));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "unsubscribe_begin",
                               "unsubscribe_properties_begin length=0",
                               "topic_filter=\"#\"",
                               "topic_filter=\"a/+\"",
                               "topic_filter=\"$share/g/b\"",
                               "topic_filter=\"/\"",
                               end_event(2) });
}

TEST_CASE("v5 UNSUBSCRIBE: the server accepts Packet Identifiers 1 and 65535", "[v5][unsubscribe][decoder]") {
  uint16_t packet_identifier = GENERATE(1, 65535);

  Decoded result = decode_checked(a_connected_server, unsubscribe(packet_identifier, props(), str("a")));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == end_event(packet_identifier));
}

TEST_CASE("v5 UNSUBSCRIBE: the server rejects a Packet Identifier of 0 [MQTT-2.2.1-3]",
    "[v5][unsubscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, unsubscribe(0, props(), str("a")));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "unsubscribe_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 UNSUBSCRIBE: the server rejects fixed header flags other than 0010 and closes the connection "
          "[MQTT-3.10.1-1] [MQTT-2.1.3-1]",
    "[v5][unsubscribe][decoder]") {
  uint8_t first_byte = GENERATE(0xA0, 0xA1, 0xA3, 0xA6, 0xAA, 0xAF);
  Bytes bytes = unsubscribe(1, props(), str("a"));
  bytes[0] = first_byte;

  Decoded result = decode_checked(a_connected_server, bytes);

  INFO("first byte " << to_hex(u8(first_byte)));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 UNSUBSCRIBE: the server rejects an UNSUBSCRIBE with no Topic Filters [MQTT-3.10.3-2]",
    "[v5][unsubscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, unsubscribe(1, props(), {}));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "unsubscribe_begin", "unsubscribe_properties_begin length=0" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 UNSUBSCRIBE: the server rejects an UNSUBSCRIBE with User Properties and no Topic Filters "
          "[MQTT-3.10.3-2]",
    "[v5][unsubscribe][decoder]") {
  Bytes properties = prop_user("k", "v");

  Decoded result = decode_checked(a_connected_server, unsubscribe(1, props(properties), {}));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "unsubscribe_begin",
                               "unsubscribe_properties_begin length=" + std::to_string(properties.size()),
                               "property user_property=\"k\"=\"v\"" });
}

TEST_CASE("v5 UNSUBSCRIBE: the server rejects an UNSUBSCRIBE with no Property Length", "[v5][unsubscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, packet(0xA2, u16(1)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "unsubscribe_begin" });
}

TEST_CASE("v5 UNSUBSCRIBE: the server rejects a Topic Filter followed by Subscription Options",
    "[v5][unsubscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, unsubscribe(1, props(), str("a") + u8(0x01)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 UNSUBSCRIBE: the server rejects a Topic Filter longer than the packet", "[v5][unsubscribe][decoder]") {
  Bytes payload = GENERATE(u16(5) + raw("a"), str("a") + u16(2) + raw("b"));

  Decoded result = decode_checked(a_connected_server, unsubscribe(1, props(), payload));

  INFO("payload " << to_hex(payload));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 UNSUBSCRIBE: the server rejects a Topic Filter that is not valid UTF-8 [MQTT-3.10.3-1] "
          "[MQTT-1.5.4-1] [MQTT-1.5.4-2]",
    "[v5][unsubscribe][decoder]") {
  Bytes filter = GENERATE(hex("00 01 ff"), hex("00 02 c3 28"), hex("00 03 ed a0 80"), hex("00 02 c0 80"),
      hex("00 01 00"), hex("00 01 c3"));

  Decoded result = decode_checked(a_connected_server, unsubscribe(1, props(), filter));

  INFO("topic filter " << to_hex(filter));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "unsubscribe_begin", "unsubscribe_properties_begin length=0" });
}

TEST_CASE("v5 UNSUBSCRIBE: the server rejects an invalid Topic Filter in a later position [MQTT-4.7.1-1] "
          "[MQTT-4.7.1-2] [MQTT-4.7.3-1]",
    "[v5][unsubscribe][decoder]") {
  std::string filter = GENERATE("a/#/b", "sport+", "");

  Decoded result = decode_checked(a_connected_server, unsubscribe(1, props(), str("ok") + str(filter)));

  INFO("topic filter \"" << filter << "\"");
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events ==
          Events{ "unsubscribe_begin", "unsubscribe_properties_begin length=0", "topic_filter=\"ok\"" });
}

TEST_CASE("v5 UNSUBSCRIBE: the server decodes User Properties in order", "[v5][unsubscribe][decoder]") {
  Bytes properties = prop_user("a", "1") + prop_user("a", "2");

  Decoded result = decode_checked(a_connected_server, unsubscribe(4, props(properties), str("x")));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "unsubscribe_begin",
                               "unsubscribe_properties_begin length=" + std::to_string(properties.size()),
                               "property user_property=\"a\"=\"1\"",
                               "property user_property=\"a\"=\"2\"",
                               "topic_filter=\"x\"",
                               end_event(4) });
}

TEST_CASE("v5 UNSUBSCRIBE: the server rejects a property that UNSUBSCRIBE does not allow",
    "[v5][unsubscribe][decoder]") {
  Bytes property = GENERATE(prop_byte(0x01, 0),
      prop_u32(0x02, 1),
      prop_str(0x03, "t"),
      prop_str(0x08, "t"),
      prop_bin(0x09, raw("c")),
      prop_vbi(0x0B, 1),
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

  Decoded result = decode_checked(a_connected_server, unsubscribe(1, props(property), str("a")));

  INFO("property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 5);
  REQUIRE(result.events ==
          Events{ "unsubscribe_begin", "unsubscribe_properties_begin length=" + std::to_string(property.size()) });
}

TEST_CASE("v5 UNSUBSCRIBE: a server that announced no wildcard or Shared Subscriptions still accepts them in "
          "UNSUBSCRIBE",
    "[v5][unsubscribe][decoder]") {
  Factory limited = [] { return server_announcing(MQTT_PROPERTY(0x28) | MQTT_PROPERTY(0x2A)); };

  Decoded result = decode_checked(limited, unsubscribe(1, props(), str("a/#") + str("$share/g/b")));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "unsubscribe_begin",
                               "unsubscribe_properties_begin length=0",
                               "topic_filter=\"a/#\"",
                               "topic_filter=\"$share/g/b\"",
                               end_event(1) });
}

TEST_CASE("v5 UNSUBSCRIBE: the client rejects an UNSUBSCRIBE from the server", "[v5][unsubscribe][decoder]") {
  Decoded result = decode_checked(a_connected_client, unsubscribe(1, props(), str("a")));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 UNSUBSCRIBE: the server rejects an UNSUBSCRIBE before CONNECT [MQTT-3.1.0-1]",
    "[v5][unsubscribe][decoder]") {
  Factory a_new_server = [] { return new_server(); };

  Decoded result = decode_checked(a_new_server, unsubscribe(1, props(), str("a")));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
}

TEST_CASE("v5 UNSUBSCRIBE: the server accepts an UNSUBSCRIBE before it sends CONNACK", "[v5][unsubscribe][decoder]") {
  Factory connecting = [] { return server_after(connect_v5()); };

  Decoded result = decode_checked(connecting, unsubscribe(1, props(), str("a")));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == end_event(1));
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 UNSUBSCRIBE: the server rejects an UNSUBSCRIBE during enhanced authentication [MQTT-3.1.2-30]",
    "[v5][unsubscribe][decoder]") {
  Factory enhanced = [] { return server_after(connect_v5(props(prop_str(0x15, "SCRAM")))); };

  Decoded result = decode_checked(enhanced, unsubscribe(1, props(), str("a")));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
}

/**
 * ENCODER
 */

TEST_CASE("v5 UNSUBSCRIBE: the client encodes an UNSUBSCRIBE with one Topic Filter [MQTT-3.10.1-1] [MQTT-2.2.2-1]",
    "[v5][unsubscribe][encoder]") {
  EndpointPtr client = connected_client(5);
  const mqtt_utf8_string filters[] = { utf8("a") };

  Encoded encoded = encode(*client, message_of(unsubscribe_message(1, filters, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("a2 06 00 01 00 00 01 61"));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 UNSUBSCRIBE: the client encodes the Topic Filters in array order [MQTT-3.10.3-1] [MQTT-3.10.3-2]",
    "[v5][unsubscribe][encoder]") {
  EndpointPtr client = connected_client(5);
  const mqtt_utf8_string filters[] = { utf8("a/b"), utf8("c/d") };

  Encoded encoded = encode(*client, message_of(unsubscribe_message(10, filters, 2)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("a2 0d 00 0a 00 00 03 61 2f 62 00 03 63 2f 64"));
}

TEST_CASE("v5 UNSUBSCRIBE: the client encodes an empty properties struct as a Property Length of 0 [MQTT-2.2.2-1]",
    "[v5][unsubscribe][encoder]") {
  EndpointPtr client = connected_client(5);
  mqtt_properties properties{};
  const mqtt_utf8_string filters[] = { utf8("a") };

  Encoded encoded = encode(*client, message_of(unsubscribe_message(1, filters, 1, &properties)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("a2 06 00 01 00 00 01 61"));
}

TEST_CASE("v5 UNSUBSCRIBE: the client encodes User Properties in order", "[v5][unsubscribe][encoder]") {
  EndpointPtr client = connected_client(5);
  const mqtt_user_property users[] = { { utf8("a"), utf8("1") }, { utf8("a"), utf8("2") } };
  mqtt_properties properties{};
  properties.user_properties = users;
  properties.user_properties_count = 2;
  const mqtt_utf8_string filters[] = { utf8("x") };

  Encoded encoded = encode(*client, message_of(unsubscribe_message(4, filters, 1, &properties)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == unsubscribe(4, props(prop_user("a", "1") + prop_user("a", "2")), str("x")));
}

TEST_CASE("v5 UNSUBSCRIBE: a server decodes what a client encodes", "[v5][unsubscribe][encoder][decoder]") {
  Pair pair_of = connected_pair(5);
  const mqtt_utf8_string filters[] = { utf8("a/+"), utf8("$share/g/#"), utf8("b") };

  Decoded result = send(*pair_of.client, *pair_of.server, message_of(unsubscribe_message(65535, filters, 3)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "unsubscribe_begin",
                               "unsubscribe_properties_begin length=0",
                               "topic_filter=\"a/+\"",
                               "topic_filter=\"$share/g/#\"",
                               "topic_filter=\"b\"",
                               end_event(65535) });
}

TEST_CASE("v5 UNSUBSCRIBE: the client cannot encode a Packet Identifier of 0 [MQTT-2.2.1-3]",
    "[v5][unsubscribe][encoder]") {
  EndpointPtr client = connected_client(5);
  const mqtt_utf8_string filters[] = { utf8("a") };

  Encoded encoded = encode(*client, message_of(unsubscribe_message(0, filters, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 UNSUBSCRIBE: the client cannot encode an UNSUBSCRIBE with no Topic Filters [MQTT-3.10.3-2]",
    "[v5][unsubscribe][encoder]") {
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(unsubscribe_message(1, nullptr, 0)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 UNSUBSCRIBE: the client cannot encode a Topic Filter that is not valid UTF-8 [MQTT-3.10.3-1] "
          "[MQTT-1.5.4-1] [MQTT-1.5.4-2]",
    "[v5][unsubscribe][encoder]") {
  static const Bytes ill_formed = hex("61 ff");
  static const Bytes surrogate = hex("ed a0 80");
  static const Bytes null_character = hex("61 00 62");
  const Bytes &text = GENERATE(std::cref(ill_formed), std::cref(surrogate), std::cref(null_character));
  EndpointPtr client = connected_client(5);
  const mqtt_utf8_string filters[] = { utf8("ok"), mqtt_utf8_string{ static_cast<mqtt_int2>(text.size()), text.data() } };

  Encoded encoded = encode(*client, message_of(unsubscribe_message(1, filters, 2)));

  INFO("topic filter " << to_hex(text));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 UNSUBSCRIBE: the client cannot encode an invalid Topic Filter [MQTT-4.7.1-1] [MQTT-4.7.1-2] "
          "[MQTT-4.7.3-1]",
    "[v5][unsubscribe][encoder]") {
  const char *filter = GENERATE("a/#/b", "sport+", "");
  EndpointPtr client = connected_client(5);
  const mqtt_utf8_string filters[] = { utf8(filter) };

  Encoded encoded = encode(*client, message_of(unsubscribe_message(1, filters, 1)));

  INFO("topic filter \"" << filter << "\"");
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 UNSUBSCRIBE: the client cannot encode a property that UNSUBSCRIBE does not allow",
    "[v5][unsubscribe][encoder]") {
  uint64_t present = GENERATE(MQTT_PROPERTY(0x01), MQTT_PROPERTY(0x11), MQTT_PROPERTY(0x1F), MQTT_PROPERTY(0x23),
      MQTT_PROPERTY(0x27));
  mqtt_properties properties{};
  properties.present = present;
  properties.maximum_packet_size = 100;
  properties.topic_alias = 1;
  properties.reason_string = utf8("r");
  EndpointPtr client = connected_client(5);
  const mqtt_utf8_string filters[] = { utf8("a") };

  Encoded encoded = encode(*client, message_of(unsubscribe_message(1, filters, 1, &properties)));

  INFO("present " << present);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 UNSUBSCRIBE: the client cannot encode a Subscription Identifier in an UNSUBSCRIBE",
    "[v5][unsubscribe][encoder]") {
  const mqtt_intv identifiers[] = { 1 };
  mqtt_properties properties{};
  properties.subscription_identifiers = identifiers;
  properties.subscription_identifiers_count = 1;
  EndpointPtr client = connected_client(5);
  const mqtt_utf8_string filters[] = { utf8("a") };

  Encoded encoded = encode(*client, message_of(unsubscribe_message(1, filters, 1, &properties)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 UNSUBSCRIBE: the client encodes wildcard and shared Topic Filters after the server announced no "
          "support for them",
    "[v5][unsubscribe][encoder]") {
  EndpointPtr client =
      connected_client(connect_message(5), connack_v5(props(prop_byte(0x28, 0) + prop_byte(0x2A, 0))));
  const mqtt_utf8_string filters[] = { utf8("a/#"), utf8("$share/g/b") };

  Encoded encoded = encode(*client, message_of(unsubscribe_message(1, filters, 2)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == unsubscribe(1, props(), str("a/#") + str("$share/g/b")));
}

TEST_CASE("v5 UNSUBSCRIBE: the server cannot encode an UNSUBSCRIBE", "[v5][unsubscribe][encoder]") {
  EndpointPtr server = connected_server(5);
  const mqtt_utf8_string filters[] = { utf8("a") };

  Encoded encoded = encode(*server, message_of(unsubscribe_message(1, filters, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 UNSUBSCRIBE: the client cannot encode an UNSUBSCRIBE before CONNECT [MQTT-3.1.0-1]",
    "[v5][unsubscribe][encoder]") {
  EndpointPtr client = new_client();
  const mqtt_utf8_string filters[] = { utf8("a") };

  Encoded encoded = encode(*client, message_of(unsubscribe_message(1, filters, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
}

TEST_CASE("v5 UNSUBSCRIBE: the client cannot encode an UNSUBSCRIBE larger than the server's Maximum Packet Size "
          "[MQTT-3.2.2-15]",
    "[v5][unsubscribe][encoder]") {
  EndpointPtr client = connected_client(connect_message(5), connack_v5(props(prop_u32(0x27, 7))));
  const mqtt_utf8_string filters[] = { utf8("a") };

  Encoded encoded = encode(*client, message_of(unsubscribe_message(1, filters, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
}
