#include "../../_support/harness.h"

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <tuple>

using Events = std::vector<std::string>;

namespace {

/* One of the four acknowledgement packets, with a valid Reason Code other than 0x00 that both sides can send. */
struct Ack {
  mqtt_packet_type type;
  uint8_t first_byte;
  const char *name;
  uint8_t error_code;
};

const Ack PUBACK{ MQTT_PACKET_TYPE_PUBACK, 0x40, "puback", 0x80 };
const Ack PUBREC{ MQTT_PACKET_TYPE_PUBREC, 0x50, "pubrec", 0x80 };
const Ack PUBREL{ MQTT_PACKET_TYPE_PUBREL, 0x62, "pubrel", 0x92 };
const Ack PUBCOMP{ MQTT_PACKET_TYPE_PUBCOMP, 0x70, "pubcomp", 0x92 };

const Factory a_connected_server = [] {
  return connected_server(5);
};
const Factory a_connected_client = [] {
  return connected_client(5);
};

/* The receiver in a decoder test: a server receives client packets, and a client receives server ones. */
Factory receiver(mqtt_codec_mode mode) {
  return mode == MQTT_CODEC_MODE_SERVER ? a_connected_server : a_connected_client;
}

EndpointPtr sender(mqtt_codec_mode mode) {
  return mode == MQTT_CODEC_MODE_SERVER ? connected_server(5) : connected_client(5);
}

const char *role(mqtt_codec_mode mode) {
  return mode == MQTT_CODEC_MODE_SERVER ? "server" : "client";
}

std::string begin_event(const Ack &ack) {
  return std::string(ack.name) + "_begin";
}

std::string properties_event(const Ack &ack, size_t length) {
  return std::string(ack.name) + "_properties_begin length=" + std::to_string(length);
}

std::string end_event(const Ack &ack, int packet_identifier, int reason_code) {
  return std::string(ack.name) + "_end packet_identifier=" + std::to_string(packet_identifier) +
         " reason_code=" + reason_hex(reason_code);
}

std::vector<int> codes_except(std::initializer_list<int> valid) {
  std::vector<int> codes;
  for (int code = 0; code < 256; code++) {
    if (std::find(valid.begin(), valid.end(), code) == valid.end()) {
      codes.push_back(code);
    }
  }
  return codes;
}

/* Table 3-4 (PUBACK) and Table 3-5 (PUBREC). 0x10 is for the server only. */
const std::vector<int> PUBACK_PUBREC_INVALID_CODES = codes_except({ 0x00, 0x10, 0x80, 0x83, 0x87, 0x90, 0x91, 0x97, 0x99 });

/* Table 3-6 (PUBREL) and Table 3-7 (PUBCOMP). */
const std::vector<int> PUBREL_PUBCOMP_INVALID_CODES = codes_except({ 0x00, 0x92 });

mqtt_ack_message ack_message(
    mqtt_int2 packet_identifier, mqtt_byte reason_code = 0, const mqtt_properties *properties = nullptr) {
  mqtt_ack_message message{};
  message.packet_identifier = packet_identifier;
  message.reason_code = reason_code;
  message.properties = properties;
  return message;
}

/* A client that sent Request Problem Information 0 in its CONNECT. */
EndpointPtr client_without_problem_information() {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x17);
  properties.request_problem_information = 0;
  mqtt_connect_message connect = connect_message(5);
  connect.properties = &properties;
  return connected_client(connect, connack_v5());
}

/* A server that received Request Problem Information 0 in the CONNECT. */
EndpointPtr server_without_problem_information() {
  return connected_server(connect_v5(props(prop_byte(0x17, 0))), connack_message());
}

/* An endpoint that sent Maximum Packet Size 11. */
EndpointPtr announcing_small(mqtt_codec_mode mode) {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x27);
  properties.maximum_packet_size = 11;
  if (mode == MQTT_CODEC_MODE_SERVER) {
    mqtt_connack_message connack = connack_message();
    connack.properties = &properties;
    return connected_server(connect_v5(), connack);
  }
  mqtt_connect_message connect = connect_message(5);
  connect.properties = &properties;
  return connected_client(connect, connack_v5());
}

/* An endpoint whose peer announced Maximum Packet Size 12. */
EndpointPtr told_small(mqtt_codec_mode mode) {
  Bytes properties = props(prop_u32(0x27, 12));
  return mode == MQTT_CODEC_MODE_SERVER ? connected_server(connect_v5(properties), connack_message())
                                        : connected_client(connect_message(5), connack_v5(properties));
}

} // namespace

/**
 * DECODER
 */

TEST_CASE(
    "v5 PUBACK to PUBCOMP: the receiver reads Remaining Length 2 as Reason Code 0x00 with no properties", "[v5][acks][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  Bytes bytes = u8(ack.first_byte) + hex("02 00 01");

  Decoded result = decode_checked(receiver(mode), bytes);

  INFO("receiver " << role(mode) << ", packet " << ack.name);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 4);
  REQUIRE(result.events == Events{ begin_event(ack), end_event(ack, 1, 0x00) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 PUBACK to PUBCOMP: the receiver reads Remaining Length 3 as a Reason Code with no Property Length",
    "[v5][acks][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  int reason_code = GENERATE(0, 1);
  uint8_t code = reason_code == 0 ? 0x00 : ack.error_code;

  Decoded result = decode_checked(receiver(mode), packet(ack.first_byte, u16(0x1234) + u8(code)));

  INFO("receiver " << role(mode) << ", packet " << ack.name << ", reason code " << int(code));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 5);
  REQUIRE(result.events == Events{ begin_event(ack), end_event(ack, 0x1234, code) });
}

TEST_CASE(
    "v5 PUBACK to PUBCOMP: the receiver reads a Property Length when the Remaining Length is 4 or more", "[v5][acks][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);

  Decoded result = decode_checked(receiver(mode), packet(ack.first_byte, u16(0xFFFF) + u8(0x00) + props()));

  INFO("receiver " << role(mode) << ", packet " << ack.name);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 6);
  REQUIRE(result.events == Events{ begin_event(ack), properties_event(ack, 0), end_event(ack, 65535, 0x00) });
}

TEST_CASE("v5 PUBACK to PUBCOMP: the receiver decodes a Reason String and repeated User Properties", "[v5][acks][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  Bytes properties = prop_str(0x1F, "why") + prop_user("a", "1") + prop_user("a", "2");

  Decoded result = decode_checked(receiver(mode), packet(ack.first_byte, u16(9) + u8(ack.error_code) + props(properties)));

  INFO("receiver " << role(mode) << ", packet " << ack.name);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ begin_event(ack),
                               properties_event(ack, properties.size()),
                               "property reason_string=\"why\"",
                               "property user_property=\"a\"=\"1\"",
                               "property user_property=\"a\"=\"2\"",
                               end_event(ack, 9, ack.error_code) });
}

TEST_CASE("v5 PUBACK and PUBREC: the receiver accepts every Reason Code that both sides can send [MQTT-3.4.2-1] "
          "[MQTT-3.5.2-1]",
    "[v5][acks][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC);
  int code = GENERATE(0x00, 0x80, 0x83, 0x87, 0x90, 0x91, 0x97, 0x99);

  Decoded result = decode_checked(receiver(mode), packet(ack.first_byte, u16(1) + u8(static_cast<uint8_t>(code))));

  INFO("receiver " << role(mode) << ", packet " << ack.name << ", reason code " << code);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ begin_event(ack), end_event(ack, 1, code) });
}

TEST_CASE("v5 PUBACK and PUBREC: the client accepts No matching subscribers (0x10) from the server [MQTT-3.4.2-1] "
          "[MQTT-3.5.2-1]",
    "[v5][acks][decoder]") {
  Ack ack = GENERATE(PUBACK, PUBREC);

  Decoded result = decode_checked(a_connected_client, packet(ack.first_byte, u16(1) + u8(0x10)));

  INFO("packet " << ack.name);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ begin_event(ack), end_event(ack, 1, 0x10) });
}

TEST_CASE("v5 PUBACK and PUBREC: the server rejects No matching subscribers (0x10) from a client [MQTT-3.4.2-1] "
          "[MQTT-3.5.2-1]",
    "[v5][acks][decoder]") {
  Ack ack = GENERATE(PUBACK, PUBREC);

  Decoded result = decode_checked(a_connected_server, packet(ack.first_byte, u16(1) + u8(0x10)));

  INFO("packet " << ack.name);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 4);
  REQUIRE(result.events == Events{ begin_event(ack) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 PUBACK and PUBREC: the receiver rejects a Reason Code that the packet does not list [MQTT-3.4.2-1] "
          "[MQTT-3.5.2-1]",
    "[v5][acks][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC);
  int code = GENERATE(from_range(PUBACK_PUBREC_INVALID_CODES));

  Decoded result = decode_checked(receiver(mode), packet(ack.first_byte, u16(1) + u8(static_cast<uint8_t>(code))));

  INFO("receiver " << role(mode) << ", packet " << ack.name << ", reason code " << code);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 4);
  REQUIRE(result.events == Events{ begin_event(ack) });
}

TEST_CASE("v5 PUBREL and PUBCOMP: the receiver accepts every Reason Code that the packet lists [MQTT-3.6.2-1] "
          "[MQTT-3.7.2-1]",
    "[v5][acks][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBREL, PUBCOMP);
  int code = GENERATE(0x00, 0x92);

  Decoded result = decode_checked(receiver(mode), packet(ack.first_byte, u16(1) + u8(static_cast<uint8_t>(code))));

  INFO("receiver " << role(mode) << ", packet " << ack.name << ", reason code " << code);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ begin_event(ack), end_event(ack, 1, code) });
}

TEST_CASE("v5 PUBREL and PUBCOMP: the receiver rejects a Reason Code that the packet does not list [MQTT-3.6.2-1] "
          "[MQTT-3.7.2-1]",
    "[v5][acks][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBREL, PUBCOMP);
  int code = GENERATE(from_range(PUBREL_PUBCOMP_INVALID_CODES));

  Decoded result = decode_checked(receiver(mode), packet(ack.first_byte, u16(1) + u8(static_cast<uint8_t>(code))));

  INFO("receiver " << role(mode) << ", packet " << ack.name << ", reason code " << code);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 4);
  REQUIRE(result.events == Events{ begin_event(ack) });
}

TEST_CASE("v5 PUBREL: the receiver rejects fixed header flags other than 0010 as a Malformed Packet [MQTT-3.6.1-1]",
    "[v5][acks][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  uint8_t first_byte = GENERATE(0x60, 0x61, 0x63, 0x64, 0x66, 0x68, 0x6A, 0x6F);

  Decoded result = decode_checked(receiver(mode), packet(first_byte, u16(1)));

  INFO("receiver " << role(mode) << ", first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "v5 PUBACK, PUBREC, and PUBCOMP: the receiver rejects set fixed header flags as a Malformed Packet", "[v5][acks][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBCOMP);
  uint8_t flags = GENERATE(0x01, 0x02, 0x04, 0x08, 0x0F);

  Decoded result = decode_checked(receiver(mode), packet(static_cast<uint8_t>(ack.first_byte | flags), u16(1)));

  INFO("receiver " << role(mode) << ", packet " << ack.name << ", flags " << int(flags));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
}

TEST_CASE("v5 PUBACK to PUBCOMP: the receiver rejects a Remaining Length of 0 or 1", "[v5][acks][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  Bytes rest = GENERATE(Bytes{}, hex("00"));

  Decoded result = decode_checked(receiver(mode), packet(ack.first_byte, rest));

  INFO("receiver " << role(mode) << ", packet " << ack.name << ", remaining length " << rest.size());
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 PUBACK to PUBCOMP: the receiver rejects Packet Identifier 0", "[v5][acks][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  Bytes rest = GENERATE(u16(0), u16(0) + u8(0), u16(0) + u8(0) + props());

  Decoded result = decode_checked(receiver(mode), packet(ack.first_byte, rest));

  INFO("receiver " << role(mode) << ", packet " << ack.name << ", remaining length " << rest.size());
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ begin_event(ack) });
}

TEST_CASE("v5 PUBACK to PUBCOMP: the receiver rejects lengths that do not match the content", "[v5][acks][decoder]") {
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  Bytes rest = GENERATE(u16(1) + u8(0) + vbi(5) + prop_str(0x1F, ""),
      u16(1) + u8(0) + vbi(2) + prop_str(0x1F, "ab"),
      u16(1) + u8(0) + props() + u8(0),
      u16(1) + u8(0) + props(prop_str(0x1F, "a")) + u8(0));

  Decoded result = decode_checked(a_connected_server, packet(ack.first_byte, rest));

  INFO("packet " << ack.name << ", rest " << to_hex(rest));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 PUBACK to PUBCOMP: the receiver rejects a property that the packet does not allow", "[v5][acks][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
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

  Decoded result = decode_checked(receiver(mode), packet(ack.first_byte, u16(1) + u8(0) + props(property)));

  INFO("receiver " << role(mode) << ", packet " << ack.name << ", property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ begin_event(ack), properties_event(ack, property.size()) });
}

TEST_CASE("v5 PUBACK to PUBCOMP: the receiver rejects a Reason String repeated", "[v5][acks][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  Bytes properties = prop_str(0x1F, "a") + prop_str(0x1F, "b");

  Decoded result = decode_checked(receiver(mode), packet(ack.first_byte, u16(1) + u8(0) + props(properties)));

  INFO("receiver " << role(mode) << ", packet " << ack.name);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ begin_event(ack), properties_event(ack, properties.size()), "property reason_string=\"a\"" });
}

TEST_CASE("v5 PUBACK to PUBCOMP: the receiver rejects a Reason String that is not valid UTF-8", "[v5][acks][decoder]") {
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  Bytes properties = u8(0x1F) + hex("00 02 c0 80");

  Decoded result = decode_checked(a_connected_client, packet(ack.first_byte, u16(1) + u8(0) + props(properties)));

  INFO("packet " << ack.name);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ begin_event(ack), properties_event(ack, properties.size()) });
}

TEST_CASE("v5 PUBACK to PUBCOMP: a client that sent Request Problem Information 0 rejects a Reason String or User "
          "Property",
    "[v5][acks][decoder]") {
  Factory no_problems = [] {
    return client_without_problem_information();
  };
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  Bytes property = GENERATE(prop_str(0x1F, "why"), prop_user("k", "v"));

  Decoded result = decode_checked(no_problems, packet(ack.first_byte, u16(1) + u8(ack.error_code) + props(property)));

  INFO("packet " << ack.name << ", property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ begin_event(ack), properties_event(ack, property.size()) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 PUBACK to PUBCOMP: a client that sent Request Problem Information 0 accepts acknowledgements without "
          "a Reason String or User Property",
    "[v5][acks][decoder]") {
  Factory no_problems = [] {
    return client_without_problem_information();
  };
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  Bytes bytes = packet(ack.first_byte, u16(1) + u8(ack.error_code) + props());

  Decoded result = decode_checked(no_problems, bytes);

  INFO("packet " << ack.name);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ begin_event(ack), properties_event(ack, 0), end_event(ack, 1, ack.error_code) });
}

TEST_CASE("v5 PUBACK to PUBCOMP: a server that received Request Problem Information 0 accepts a Reason String from "
          "the client",
    "[v5][acks][decoder]") {
  Factory no_problems = [] {
    return server_without_problem_information();
  };
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  Bytes properties = prop_str(0x1F, "why") + prop_user("k", "v");

  Decoded result = decode_checked(no_problems, packet(ack.first_byte, u16(1) + u8(ack.error_code) + props(properties)));

  INFO("packet " << ack.name);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ begin_event(ack),
                               properties_event(ack, properties.size()),
                               "property reason_string=\"why\"",
                               "property user_property=\"k\"=\"v\"",
                               end_event(ack, 1, ack.error_code) });
}

TEST_CASE("v5 PUBACK to PUBCOMP: the receiver rejects an acknowledgement larger than the Maximum Packet Size it sent",
    "[v5][acks][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Factory small = mode == MQTT_CODEC_MODE_SERVER ? Factory([] {
    return announcing_small(MQTT_CODEC_MODE_SERVER);
  })
                                                 : Factory([] {
                                                     return announcing_small(MQTT_CODEC_MODE_CLIENT);
                                                   });
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  std::string reason;
  mqtt_result expected;
  std::tie(reason, expected) =
      GENERATE(table<std::string, mqtt_result>({ { "ab", MQTT_RESULT_DONE }, { "abc", MQTT_RESULT_ERROR } }));
  Bytes bytes = packet(ack.first_byte, u16(1) + u8(ack.error_code) + props(prop_str(0x1F, reason)));

  Decoded result = decode_checked(small, bytes);

  INFO("receiver " << role(mode) << ", packet " << ack.name << ", size " << bytes.size());
  REQUIRE(result.result == expected);
  REQUIRE(result.reason_code == (expected == MQTT_RESULT_DONE ? 0 : MQTT_REASON_CODE_PACKET_TOO_LARGE));
  REQUIRE(result.consumed == (expected == MQTT_RESULT_DONE ? bytes.size() : 1));
}

TEST_CASE("v5 PUBACK to PUBCOMP: the client rejects an acknowledgement before the CONNACK", "[v5][acks][decoder]") {
  Factory connecting = [] {
    return client_after(connect_message(5));
  };
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);

  Decoded result = decode_checked(connecting, packet(ack.first_byte, u16(1)));

  INFO("packet " << ack.name);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
}

/**
 * ENCODER
 */

TEST_CASE(
    "v5 PUBACK to PUBCOMP: the sender writes Remaining Length 2 for Reason Code 0x00 with no properties", "[v5][acks][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  static const mqtt_properties empty{};
  const mqtt_properties *properties = GENERATE(static_cast<const mqtt_properties *>(nullptr), &empty);
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(ack.type, ack_message(0x0102, 0x00, properties)));

  INFO("sender " << role(mode) << ", packet " << ack.name << ", properties " << (properties ? "empty" : "NULL"));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == u8(ack.first_byte) + hex("02 01 02"));
}

TEST_CASE("v5 PUBACK to PUBCOMP: the sender writes Remaining Length 3 for another Reason Code with no properties",
    "[v5][acks][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  static const mqtt_properties empty{};
  const mqtt_properties *properties = GENERATE(static_cast<const mqtt_properties *>(nullptr), &empty);
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(ack.type, ack_message(1, ack.error_code, properties)));

  INFO("sender " << role(mode) << ", packet " << ack.name);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(ack.first_byte, u16(1) + u8(ack.error_code)));
}

TEST_CASE(
    "v5 PUBACK to PUBCOMP: the sender writes the Reason Code and properties when there are properties", "[v5][acks][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  int reason_code = GENERATE(0, 1);
  uint8_t code = reason_code == 0 ? 0x00 : ack.error_code;
  const mqtt_user_property users[] = { { utf8("a"), utf8("1") }, { utf8("a"), utf8("2") } };
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("why");
  properties.user_properties = users;
  properties.user_properties_count = 2;
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(ack.type, ack_message(9, code, &properties)));

  INFO("sender " << role(mode) << ", packet " << ack.name << ", reason code " << int(code));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes ==
          packet(ack.first_byte, u16(9) + u8(code) + props(prop_str(0x1F, "why") + prop_user("a", "1") + prop_user("a", "2"))));
}

TEST_CASE("v5 PUBREL: the sender writes fixed header flags 0010 [MQTT-3.6.1-1]", "[v5][acks][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(MQTT_PACKET_TYPE_PUBREL, ack_message(5)));

  INFO("sender " << role(mode));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("62 02 00 05"));
}

TEST_CASE("v5 PUBACK and PUBREC: the sender encodes every Reason Code that both sides can send [MQTT-3.4.2-1] "
          "[MQTT-3.5.2-1]",
    "[v5][acks][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC);
  int code = GENERATE(0x80, 0x83, 0x87, 0x90, 0x91, 0x97, 0x99);
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(ack.type, ack_message(1, static_cast<mqtt_byte>(code))));

  INFO("sender " << role(mode) << ", packet " << ack.name << ", reason code " << code);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(ack.first_byte, u16(1) + u8(static_cast<uint8_t>(code))));
}

TEST_CASE("v5 PUBACK and PUBREC: the server encodes No matching subscribers (0x10) [MQTT-3.4.2-1] [MQTT-3.5.2-1]",
    "[v5][acks][encoder]") {
  Ack ack = GENERATE(PUBACK, PUBREC);
  EndpointPtr server = connected_server(5);

  Encoded encoded = encode(*server, message_of(ack.type, ack_message(1, 0x10)));

  INFO("packet " << ack.name);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(ack.first_byte, u16(1) + u8(0x10)));
}

TEST_CASE("v5 PUBACK and PUBREC: the client cannot encode No matching subscribers (0x10) [MQTT-3.4.2-1] "
          "[MQTT-3.5.2-1]",
    "[v5][acks][encoder]") {
  Ack ack = GENERATE(PUBACK, PUBREC);
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(ack.type, ack_message(1, 0x10)));

  INFO("packet " << ack.name);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 PUBACK and PUBREC: the sender cannot encode a Reason Code that the packet does not list "
          "[MQTT-3.4.2-1] [MQTT-3.5.2-1]",
    "[v5][acks][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC);
  int code = GENERATE(from_range(PUBACK_PUBREC_INVALID_CODES));
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(ack.type, ack_message(1, static_cast<mqtt_byte>(code))));

  INFO("sender " << role(mode) << ", packet " << ack.name << ", reason code " << code);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 PUBREL and PUBCOMP: the sender encodes Packet Identifier not found (0x92) [MQTT-3.6.2-1] "
          "[MQTT-3.7.2-1]",
    "[v5][acks][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBREL, PUBCOMP);
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(ack.type, ack_message(0xFFFF, 0x92)));

  INFO("sender " << role(mode) << ", packet " << ack.name);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(ack.first_byte, u16(0xFFFF) + u8(0x92)));
}

TEST_CASE("v5 PUBREL and PUBCOMP: the sender cannot encode a Reason Code that the packet does not list "
          "[MQTT-3.6.2-1] [MQTT-3.7.2-1]",
    "[v5][acks][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBREL, PUBCOMP);
  int code = GENERATE(from_range(PUBREL_PUBCOMP_INVALID_CODES));
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(ack.type, ack_message(1, static_cast<mqtt_byte>(code))));

  INFO("sender " << role(mode) << ", packet " << ack.name << ", reason code " << code);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 PUBACK to PUBCOMP: the sender cannot encode Packet Identifier 0", "[v5][acks][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(ack.type, ack_message(0)));

  INFO("sender " << role(mode) << ", packet " << ack.name);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 PUBACK to PUBCOMP: the sender cannot encode a property that the packet does not allow", "[v5][acks][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  /* clang-format off */
  int identifier = GENERATE(0x01, 0x02, 0x03, 0x08, 0x09, 0x11, 0x12, 0x13, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1C,
      0x21, 0x22, 0x23, 0x24, 0x25, 0x27, 0x28, 0x29, 0x2A);
  /* clang-format on */
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(identifier);
  properties.payload_format_indicator = 1;
  properties.message_expiry_interval = 1;
  properties.content_type = utf8("t");
  properties.response_topic = utf8("t");
  properties.correlation_data = binary("c");
  properties.session_expiry_interval = 1;
  properties.assigned_client_identifier = utf8("id");
  properties.server_keep_alive = 1;
  properties.authentication_method = utf8("m");
  properties.authentication_data = binary("d");
  properties.request_problem_information = 1;
  properties.will_delay_interval = 1;
  properties.request_response_information = 1;
  properties.response_information = utf8("r");
  properties.server_reference = utf8("s");
  properties.receive_maximum = 1;
  properties.topic_alias_maximum = 1;
  properties.topic_alias = 1;
  properties.maximum_qos = 1;
  properties.retain_available = 1;
  properties.maximum_packet_size = 100;
  properties.wildcard_subscription_available = 1;
  properties.subscription_identifier_available = 1;
  properties.shared_subscription_available = 1;
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(ack.type, ack_message(1, 0, &properties)));

  INFO("sender " << role(mode) << ", packet " << ack.name << ", property " << identifier);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 PUBACK to PUBCOMP: the sender cannot encode a Subscription Identifier", "[v5][acks][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  const mqtt_intv identifiers[] = { 1 };
  mqtt_properties properties{};
  properties.subscription_identifiers = identifiers;
  properties.subscription_identifiers_count = 1;
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(ack.type, ack_message(1, 0, &properties)));

  INFO("sender " << role(mode) << ", packet " << ack.name);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 PUBACK to PUBCOMP: the sender cannot encode a Reason String that makes the packet larger than the peer "
          "Maximum Packet Size [MQTT-3.4.2-2] [MQTT-3.5.2-2] [MQTT-3.6.2-2] [MQTT-3.7.2-2]",
    "[v5][acks][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("abcd");
  EndpointPtr endpoint = told_small(mode);

  Encoded refused = encode(*endpoint, message_of(ack.type, ack_message(1, ack.error_code, &properties)));

  INFO("sender " << role(mode) << ", packet " << ack.name);
  REQUIRE(refused.result == MQTT_RESULT_ERROR);
  REQUIRE(refused.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);

  Encoded sent = encode(*endpoint, message_of(ack.type, ack_message(1, ack.error_code)));

  REQUIRE(sent.result == MQTT_RESULT_DONE);
  REQUIRE(sent.bytes == packet(ack.first_byte, u16(1) + u8(ack.error_code)));
}

TEST_CASE("v5 PUBACK to PUBCOMP: the sender cannot encode a User Property that makes the packet larger than the peer "
          "Maximum Packet Size [MQTT-3.4.2-3] [MQTT-3.5.2-3] [MQTT-3.6.2-3] [MQTT-3.7.2-3]",
    "[v5][acks][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  const mqtt_user_property users[] = { { utf8("k"), utf8("v") } };
  mqtt_properties properties{};
  properties.user_properties = users;
  properties.user_properties_count = 1;
  EndpointPtr endpoint = told_small(mode);

  Encoded refused = encode(*endpoint, message_of(ack.type, ack_message(1, ack.error_code, &properties)));

  INFO("sender " << role(mode) << ", packet " << ack.name);
  REQUIRE(refused.result == MQTT_RESULT_ERROR);
  REQUIRE(refused.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);

  Encoded sent = encode(*endpoint, message_of(ack.type, ack_message(1, ack.error_code)));

  REQUIRE(sent.result == MQTT_RESULT_DONE);
  REQUIRE(sent.bytes == packet(ack.first_byte, u16(1) + u8(ack.error_code)));
}

TEST_CASE("v5 PUBACK to PUBCOMP: the sender encodes properties that make the packet equal to the peer Maximum Packet "
          "Size [MQTT-3.4.2-2] [MQTT-3.4.2-3]",
    "[v5][acks][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  int identifier = GENERATE(0x1F, 0x26);
  const mqtt_user_property users[] = { { utf8("k"), utf8("") } };
  mqtt_properties properties{};
  properties.present = identifier == 0x1F ? MQTT_PROPERTY(0x1F) : 0;
  properties.reason_string = utf8("abc");
  properties.user_properties = users;
  properties.user_properties_count = identifier == 0x26 ? 1 : 0;
  Bytes property = identifier == 0x1F ? prop_str(0x1F, "abc") : prop_user("k", "");
  EndpointPtr endpoint = told_small(mode);

  Encoded encoded = encode(*endpoint, message_of(ack.type, ack_message(1, ack.error_code, &properties)));

  INFO("sender " << role(mode) << ", packet " << ack.name << ", property " << identifier);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(ack.first_byte, u16(1) + u8(ack.error_code) + props(property)));
  REQUIRE(encoded.bytes.size() == 12);
}

TEST_CASE("v5 PUBACK to PUBCOMP: the server cannot encode a Reason String or User Property after the client sent "
          "Request Problem Information 0",
    "[v5][acks][encoder]") {
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  int identifier = GENERATE(0x1F, 0x26);
  const mqtt_user_property users[] = { { utf8("k"), utf8("v") } };
  mqtt_properties properties{};
  properties.present = identifier == 0x1F ? MQTT_PROPERTY(0x1F) : 0;
  properties.reason_string = utf8("why");
  properties.user_properties = users;
  properties.user_properties_count = identifier == 0x26 ? 1 : 0;
  EndpointPtr server = server_without_problem_information();

  Encoded refused = encode(*server, message_of(ack.type, ack_message(1, ack.error_code, &properties)));

  INFO("packet " << ack.name << ", property " << identifier);
  REQUIRE(refused.result == MQTT_RESULT_ERROR);
  REQUIRE(refused.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);

  Encoded sent = encode(*server, message_of(ack.type, ack_message(1, ack.error_code)));

  REQUIRE(sent.result == MQTT_RESULT_DONE);
  REQUIRE(sent.bytes == packet(ack.first_byte, u16(1) + u8(ack.error_code)));
}

TEST_CASE("v5 PUBACK to PUBCOMP: a client that sent Request Problem Information 0 can still encode a Reason String",
    "[v5][acks][encoder]") {
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("why");
  EndpointPtr client = client_without_problem_information();

  Encoded encoded = encode(*client, message_of(ack.type, ack_message(1, ack.error_code, &properties)));

  INFO("packet " << ack.name);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(ack.first_byte, u16(1) + u8(ack.error_code) + props(prop_str(0x1F, "why"))));
}

TEST_CASE(
    "v5 PUBACK to PUBCOMP: the server cannot encode an acknowledgement before it sends the CONNACK", "[v5][acks][encoder]") {
  Ack ack = GENERATE(PUBACK, PUBREC, PUBREL, PUBCOMP);
  EndpointPtr server = server_after(connect_v5());

  Encoded encoded = encode(*server, message_of(ack.type, ack_message(1)));

  INFO("packet " << ack.name);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}
