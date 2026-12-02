#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

using Events = std::vector<std::string>;

namespace {

const Factory a_connected_client = [] { return connected_client(5); };
const Factory a_connected_server = [] { return connected_server(5); };

/* Every Subscribe Reason Code in the specification. */
const std::vector<uint8_t> SUBSCRIBE_REASON_CODES = {
  0x00, 0x01, 0x02, 0x80, 0x83, 0x87, 0x8F, 0x91, 0x97, 0x9E, 0xA1, 0xA2
};

/* Values outside the Subscribe Reason Codes: other MQTT 5.0 Reason Codes and unassigned values. */
const std::vector<uint8_t> OTHER_REASON_CODES = {
  0x03, 0x04, 0x10, 0x11, 0x18, 0x19, 0x7F, 0x81, 0x82, 0x84, 0x85, 0x86, 0x88, 0x89, 0x8A, 0x8B, 0x8C, 0x8D,
  0x8E, 0x90, 0x92, 0x93, 0x94, 0x95, 0x96, 0x98, 0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9F, 0xA0, 0xA3, 0xFF
};

Bytes suback(uint16_t packet_identifier, const Bytes &properties, const Bytes &reason_codes) {
  return packet(0x90, u16(packet_identifier) + properties + reason_codes);
}

std::string end_event(uint16_t packet_identifier) {
  return "suback_end packet_identifier=" + std::to_string(packet_identifier);
}

std::string code_event(uint8_t code) {
  return "reason_code=" + reason_hex(code);
}

mqtt_suback_message suback_message(uint16_t packet_identifier,
    const mqtt_byte *codes,
    size_t count,
    const mqtt_properties *properties = nullptr) {
  mqtt_suback_message m{};
  m.packet_identifier = packet_identifier;
  m.properties = properties;
  m.reason_codes = codes;
  m.reason_codes_count = count;
  return m;
}

mqtt_message suback_of(const mqtt_suback_message &body) {
  return message_of(MQTT_PACKET_TYPE_SUBACK, body);
}

/* A client that sent a CONNECT with these properties and received the default CONNACK. */
EndpointPtr client_that_sent(const mqtt_properties &properties) {
  mqtt_connect_message connect = connect_message(5);
  connect.properties = &properties;
  return connected_client(connect, connack_v5());
}

EndpointPtr client_with_maximum_packet_size(mqtt_int4 size) {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x27);
  properties.maximum_packet_size = size;
  return client_that_sent(properties);
}

EndpointPtr client_without_problem_information() {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x17);
  properties.request_problem_information = 0;
  return client_that_sent(properties);
}

} // namespace

/**
 * DECODER
 */

TEST_CASE("v5 SUBACK: the client decodes the Reason Codes after a Property Length of 0", "[v5][suback][decoder]") {
  Decoded result = decode_checked(a_connected_client, hex("90 04 00 01 00 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 6);
  REQUIRE(result.events == Events{ "suback_begin", "suback_properties_begin length=0", "reason_code=0x00",
                               end_event(1) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 SUBACK: the client decodes the Reason Codes in wire order [MQTT-3.9.3-1]", "[v5][suback][decoder]") {
  Decoded result = decode_checked(a_connected_client, hex("90 07 00 0a 00 02 00 80 01"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 9);
  REQUIRE(result.events == Events{ "suback_begin",
                               "suback_properties_begin length=0",
                               "reason_code=0x02",
                               "reason_code=0x00",
                               "reason_code=0x80",
                               "reason_code=0x01",
                               end_event(10) });
}

TEST_CASE("v5 SUBACK: the client accepts every Subscribe Reason Code [MQTT-3.9.3-2] [MQTT-3.8.4-7]",
    "[v5][suback][decoder]") {
  uint8_t code = GENERATE(from_range(SUBSCRIBE_REASON_CODES));

  Decoded result = decode_checked(a_connected_client, suback(1, props(), u8(code)));

  INFO("reason code " << reason_hex(code));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "suback_begin", "suback_properties_begin length=0", code_event(code),
                               end_event(1) });
}

TEST_CASE("v5 SUBACK: the client rejects a Reason Code that is not a Subscribe Reason Code [MQTT-3.9.3-2] "
          "[MQTT-3.8.4-7]",
    "[v5][suback][decoder]") {
  uint8_t code = GENERATE(from_range(OTHER_REASON_CODES));

  Decoded result = decode_checked(a_connected_client, suback(1, props(), u8(0x00) + u8(code) + u8(0x01)));

  INFO("reason code " << reason_hex(code));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 6);
  REQUIRE(result.events == Events{ "suback_begin", "suback_properties_begin length=0", "reason_code=0x00" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 SUBACK: the client rejects a SUBACK with no Reason Codes", "[v5][suback][decoder]") {
  Decoded result = decode_checked(a_connected_client, suback(1, props(), {}));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "suback_begin", "suback_properties_begin length=0" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 SUBACK: the client rejects a SUBACK with no Property Length", "[v5][suback][decoder]") {
  Decoded result = decode_checked(a_connected_client, packet(0x90, u16(1)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "suback_begin" });
}

TEST_CASE("v5 SUBACK: the client accepts Packet Identifiers 1 and 65535", "[v5][suback][decoder]") {
  uint16_t packet_identifier = GENERATE(1, 65535);

  Decoded result = decode_checked(a_connected_client, suback(packet_identifier, props(), u8(0x01)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == end_event(packet_identifier));
}

TEST_CASE("v5 SUBACK: the client rejects a Packet Identifier of 0", "[v5][suback][decoder]") {
  Decoded result = decode_checked(a_connected_client, suback(0, props(), u8(0x00)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "suback_begin" });
}

TEST_CASE("v5 SUBACK: the client rejects fixed header flags other than 0000 [MQTT-2.1.3-1]",
    "[v5][suback][decoder]") {
  uint8_t first_byte = GENERATE(0x91, 0x92, 0x94, 0x98, 0x9F);
  Bytes bytes = suback(1, props(), u8(0x00));
  bytes[0] = first_byte;

  Decoded result = decode_checked(a_connected_client, bytes);

  INFO("first byte " << to_hex(u8(first_byte)));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 SUBACK: the client decodes a Reason String and User Properties in order", "[v5][suback][decoder]") {
  Bytes properties = prop_user("a", "1") + prop_str(0x1F, "why") + prop_user("a", "2");

  Decoded result = decode_checked(a_connected_client, suback(3, props(properties), hex("00 87")));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "suback_begin",
                               "suback_properties_begin length=" + std::to_string(properties.size()),
                               "property user_property=\"a\"=\"1\"",
                               "property reason_string=\"why\"",
                               "property user_property=\"a\"=\"2\"",
                               "reason_code=0x00",
                               "reason_code=0x87",
                               end_event(3) });
}

TEST_CASE("v5 SUBACK: the client rejects a Reason String that appears twice", "[v5][suback][decoder]") {
  Bytes properties = prop_str(0x1F, "a") + prop_str(0x1F, "b");

  Decoded result = decode_checked(a_connected_client, suback(1, props(properties), u8(0x00)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "suback_begin",
                               "suback_properties_begin length=" + std::to_string(properties.size()),
                               "property reason_string=\"a\"" });
}

TEST_CASE("v5 SUBACK: the client rejects a property that SUBACK does not allow", "[v5][suback][decoder]") {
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
      prop_u16(0x21, 1),
      prop_u16(0x22, 1),
      prop_u16(0x23, 1),
      prop_byte(0x24, 1),
      prop_byte(0x25, 1),
      prop_u32(0x27, 100),
      prop_byte(0x28, 1),
      prop_byte(0x29, 1),
      prop_byte(0x2A, 1));

  Decoded result = decode_checked(a_connected_client, suback(1, props(property), u8(0x00)));

  INFO("property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 5);
  REQUIRE(result.events ==
          Events{ "suback_begin", "suback_properties_begin length=" + std::to_string(property.size()) });
}

TEST_CASE("v5 SUBACK: a client that sent Request Problem Information 0 rejects a Reason String or User Property "
          "[MQTT-3.1.2-29]",
    "[v5][suback][decoder]") {
  Factory no_problem_information = [] { return client_without_problem_information(); };
  Bytes property = GENERATE(prop_str(0x1F, "why"), prop_user("k", "v"));

  Decoded result = decode_checked(no_problem_information, suback(1, props(property), u8(0x00)));

  INFO("property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events ==
          Events{ "suback_begin", "suback_properties_begin length=" + std::to_string(property.size()) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 SUBACK: a client that sent Request Problem Information 0 accepts a SUBACK without properties",
    "[v5][suback][decoder]") {
  Factory no_problem_information = [] { return client_without_problem_information(); };

  Decoded result = decode_checked(no_problem_information, suback(1, props(), u8(0x00)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "suback_begin", "suback_properties_begin length=0", "reason_code=0x00",
                               end_event(1) });
}

TEST_CASE("v5 SUBACK: the client rejects a SUBACK larger than the Maximum Packet Size it announced "
          "[MQTT-3.1.2-24]",
    "[v5][suback][decoder]") {
  Factory small = [] { return client_with_maximum_packet_size(12); };
  Bytes bytes = suback(1, props(prop_str(0x1F, "abcd")), u8(0x00));
  REQUIRE(bytes.size() == 13);

  Decoded result = decode_checked(small, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(result.consumed == 1);
  REQUIRE(result.events.empty());
}

TEST_CASE("v5 SUBACK: the client accepts a SUBACK equal to the Maximum Packet Size it announced",
    "[v5][suback][decoder]") {
  Factory small = [] { return client_with_maximum_packet_size(12); };
  Bytes bytes = suback(1, props(prop_str(0x1F, "abc")), u8(0x00));
  REQUIRE(bytes.size() == 12);

  Decoded result = decode_checked(small, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == end_event(1));
}

TEST_CASE("v5 SUBACK: the server rejects a SUBACK from the client", "[v5][suback][decoder]") {
  Decoded result = decode_checked(a_connected_server, suback(1, props(), u8(0x00)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 SUBACK: the client rejects a SUBACK before CONNACK", "[v5][suback][decoder]") {
  Factory connecting = [] { return client_after(connect_message(5)); };

  Decoded result = decode_checked(connecting, suback(1, props(), u8(0x00)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
}

/**
 * ENCODER
 */

TEST_CASE("v5 SUBACK: the server encodes a SUBACK with one Reason Code and a Property Length of 0 [MQTT-2.2.2-1]",
    "[v5][suback][encoder]") {
  EndpointPtr server = connected_server(5);
  const mqtt_byte codes[] = { 0x00 };

  Encoded encoded = encode(*server, suback_of(suback_message(1, codes, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("90 04 00 01 00 00"));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 SUBACK: the server encodes an empty properties struct as a Property Length of 0 [MQTT-2.2.2-1]",
    "[v5][suback][encoder]") {
  EndpointPtr server = connected_server(5);
  const mqtt_byte codes[] = { 0x01 };
  mqtt_properties properties{};

  Encoded encoded = encode(*server, suback_of(suback_message(1, codes, 1, &properties)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("90 04 00 01 00 01"));
}

TEST_CASE("v5 SUBACK: the server encodes the Reason Codes in array order [MQTT-3.9.3-1]", "[v5][suback][encoder]") {
  EndpointPtr server = connected_server(5);
  const mqtt_byte codes[] = { 0x02, 0x00, 0x80, 0x01 };

  Encoded encoded = encode(*server, suback_of(suback_message(10, codes, 4)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("90 07 00 0a 00 02 00 80 01"));
}

TEST_CASE("v5 SUBACK: the server encodes every Subscribe Reason Code [MQTT-3.9.3-2] [MQTT-3.8.4-7]",
    "[v5][suback][encoder]") {
  uint8_t code = GENERATE(from_range(SUBSCRIBE_REASON_CODES));
  EndpointPtr server = connected_server(5);
  const mqtt_byte codes[] = { code };

  Encoded encoded = encode(*server, suback_of(suback_message(1, codes, 1)));

  INFO("reason code " << reason_hex(code));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("90 04 00 01 00") + u8(code));
}

TEST_CASE("v5 SUBACK: the server cannot encode a Reason Code that is not a Subscribe Reason Code [MQTT-3.9.3-2] "
          "[MQTT-3.8.4-7]",
    "[v5][suback][encoder]") {
  uint8_t code = GENERATE(from_range(OTHER_REASON_CODES));
  EndpointPtr server = connected_server(5);
  const mqtt_byte codes[] = { 0x00, code };

  Encoded encoded = encode(*server, suback_of(suback_message(1, codes, 2)));

  INFO("reason code " << reason_hex(code));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 SUBACK: the server cannot encode a SUBACK with no Reason Codes", "[v5][suback][encoder]") {
  EndpointPtr server = connected_server(5);

  Encoded encoded = encode(*server, suback_of(suback_message(1, nullptr, 0)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 SUBACK: the server cannot encode a Packet Identifier of 0", "[v5][suback][encoder]") {
  EndpointPtr server = connected_server(5);
  const mqtt_byte codes[] = { 0x00 };

  Encoded encoded = encode(*server, suback_of(suback_message(0, codes, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 SUBACK: the server encodes a Reason String and User Properties", "[v5][suback][encoder]") {
  EndpointPtr server = connected_server(5);
  const mqtt_user_property users[] = { { utf8("a"), utf8("1") }, { utf8("a"), utf8("2") } };
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("why");
  properties.user_properties = users;
  properties.user_properties_count = 2;
  const mqtt_byte codes[] = { 0x00, 0x87 };

  Encoded encoded = encode(*server, suback_of(suback_message(3, codes, 2, &properties)));

  Bytes expected_properties = prop_str(0x1F, "why") + prop_user("a", "1") + prop_user("a", "2");
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == suback(3, props(expected_properties), hex("00 87")));
}

TEST_CASE("v5 SUBACK: a client decodes what a server encodes", "[v5][suback][encoder][decoder]") {
  Pair pair_of = connected_pair(5);
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("ok");
  const mqtt_byte codes[] = { 0x01, 0xA2, 0x02 };

  Decoded result = send(*pair_of.server, *pair_of.client, suback_of(suback_message(65535, codes, 3, &properties)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "suback_begin",
                               "suback_properties_begin length=5",
                               "property reason_string=\"ok\"",
                               "reason_code=0x01",
                               "reason_code=0xa2",
                               "reason_code=0x02",
                               end_event(65535) });
}

TEST_CASE("v5 SUBACK: the server cannot encode a property that SUBACK does not allow", "[v5][suback][encoder]") {
  uint64_t present = GENERATE(MQTT_PROPERTY(0x01), MQTT_PROPERTY(0x11), MQTT_PROPERTY(0x15), MQTT_PROPERTY(0x23),
      MQTT_PROPERTY(0x27), MQTT_PROPERTY(0x28));
  mqtt_properties properties{};
  properties.present = present;
  properties.maximum_packet_size = 100;
  properties.topic_alias = 1;
  properties.authentication_method = utf8("m");
  EndpointPtr server = connected_server(5);
  const mqtt_byte codes[] = { 0x00 };

  Encoded encoded = encode(*server, suback_of(suback_message(1, codes, 1, &properties)));

  INFO("present " << present);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 SUBACK: the server cannot encode a SUBACK with a Subscription Identifier", "[v5][suback][encoder]") {
  const mqtt_intv identifiers[] = { 1 };
  mqtt_properties properties{};
  properties.subscription_identifiers = identifiers;
  properties.subscription_identifiers_count = 1;
  EndpointPtr server = connected_server(5);
  const mqtt_byte codes[] = { 0x00 };

  Encoded encoded = encode(*server, suback_of(suback_message(1, codes, 1, &properties)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 SUBACK: the server cannot encode a Reason String or User Property that makes the SUBACK larger than "
          "the client's Maximum Packet Size [MQTT-3.9.2-1] [MQTT-3.9.2-2] [MQTT-3.1.2-24]",
    "[v5][suback][encoder]") {
  static const mqtt_user_property users[] = { { utf8("k"), utf8("v") } };
  bool reason_string = GENERATE(true, false);
  mqtt_properties properties{};
  properties.present = reason_string ? MQTT_PROPERTY(0x1F) : 0;
  properties.reason_string = utf8("abcd");
  properties.user_properties = reason_string ? nullptr : users;
  properties.user_properties_count = reason_string ? 0 : 1;
  EndpointPtr server = connected_server(connect_v5(props(prop_u32(0x27, 12))), connack_message());
  const mqtt_byte codes[] = { 0x00 };

  Encoded encoded = encode(*server, suback_of(suback_message(1, codes, 1, &properties)));

  INFO("reason string " << reason_string);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 SUBACK: the server encodes a Reason String that makes the SUBACK equal to the client's Maximum Packet "
          "Size [MQTT-3.9.2-1]",
    "[v5][suback][encoder]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("abc");
  EndpointPtr server = connected_server(connect_v5(props(prop_u32(0x27, 12))), connack_message());
  const mqtt_byte codes[] = { 0x00 };

  Encoded encoded = encode(*server, suback_of(suback_message(1, codes, 1, &properties)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("90 0a 00 01 06 1f 00 03 61 62 63 00"));
}

TEST_CASE("v5 SUBACK: a server that received Request Problem Information 0 cannot encode a Reason String or User "
          "Property [MQTT-3.1.2-29]",
    "[v5][suback][encoder]") {
  static const mqtt_user_property users[] = { { utf8("k"), utf8("v") } };
  bool reason_string = GENERATE(true, false);
  mqtt_properties properties{};
  properties.present = reason_string ? MQTT_PROPERTY(0x1F) : 0;
  properties.reason_string = utf8("why");
  properties.user_properties = reason_string ? nullptr : users;
  properties.user_properties_count = reason_string ? 0 : 1;
  EndpointPtr server = connected_server(connect_v5(props(prop_byte(0x17, 0))), connack_message());
  const mqtt_byte codes[] = { 0x00 };

  Encoded encoded = encode(*server, suback_of(suback_message(1, codes, 1, &properties)));

  INFO("reason string " << reason_string);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 SUBACK: a server that received Request Problem Information 0 encodes a SUBACK without properties",
    "[v5][suback][encoder]") {
  EndpointPtr server = connected_server(connect_v5(props(prop_byte(0x17, 0))), connack_message());
  const mqtt_byte codes[] = { 0x80 };

  Encoded encoded = encode(*server, suback_of(suback_message(1, codes, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("90 04 00 01 00 80"));
}

TEST_CASE("v5 SUBACK: the client cannot encode a SUBACK", "[v5][suback][encoder]") {
  EndpointPtr client = connected_client(5);
  const mqtt_byte codes[] = { 0x00 };

  Encoded encoded = encode(*client, suback_of(suback_message(1, codes, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 SUBACK: the server cannot encode a SUBACK before CONNACK", "[v5][suback][encoder]") {
  EndpointPtr server = server_after(connect_v5());
  const mqtt_byte codes[] = { 0x00 };

  Encoded encoded = encode(*server, suback_of(suback_message(1, codes, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}
