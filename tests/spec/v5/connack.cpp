#include "../../_support/harness.h"

#include <catch_amalgamated.hpp>

using Events = std::vector<std::string>;

namespace {

const std::string SUCCESS_END = "connack_end session_present=0 reason_code=0x00";

std::string connack_end(int session_present, int reason_code) {
  return "connack_end session_present=" + std::to_string(session_present) + " reason_code=" + reason_hex(reason_code);
}

/* Every Connect Reason Code that refuses the connection, from the Connect Reason Code table. */
/* clang-format off */
const std::vector<int> REFUSING_CODES = { 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x8C,
  0x90, 0x95, 0x97, 0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9F };

/* Values that the Connect Reason Code table does not list. */
const std::vector<int> INVALID_CODES = { 0x01, 0x02, 0x04, 0x05, 0x10, 0x18, 0x19, 0x7F, 0x8B, 0x8D, 0x8E, 0x8F,
  0x91, 0x92, 0x93, 0x94, 0x96, 0x98, 0x9E, 0xA0, 0xA1, 0xA2, 0xFF };
/* clang-format on */

/* Every CONNACK property, in increasing order of identifier. */
const Bytes ALL_CONNACK_PROPERTIES = prop_u32(0x11, 30) + prop_str(0x12, "id-1") + prop_u16(0x13, 20) + prop_str(0x15, "SCRAM") +
                                     prop_bin(0x16, raw("xyz")) + prop_str(0x1A, "resp/") + prop_str(0x1C, "other") +
                                     prop_str(0x1F, "ok") + prop_u16(0x21, 10) + prop_u16(0x22, 5) + prop_byte(0x24, 1) +
                                     prop_byte(0x25, 0) + prop_user("k", "v") + prop_u32(0x27, 1024) + prop_byte(0x28, 0) +
                                     prop_byte(0x29, 0) + prop_byte(0x2A, 0);

const Events ALL_CONNACK_PROPERTY_EVENTS = { "property session_expiry_interval=30",
  "property assigned_client_identifier=\"id-1\"",
  "property server_keep_alive=20",
  "property authentication_method=\"SCRAM\"",
  "property authentication_data=\"xyz\"",
  "property response_information=\"resp/\"",
  "property server_reference=\"other\"",
  "property reason_string=\"ok\"",
  "property receive_maximum=10",
  "property topic_alias_maximum=5",
  "property maximum_qos=1",
  "property retain_available=0",
  "property user_property=\"k\"=\"v\"",
  "property maximum_packet_size=1024",
  "property wildcard_subscription_available=0",
  "property subscription_identifier_available=0",
  "property shared_subscription_available=0" };

const mqtt_user_property CONNACK_USER[] = { { utf8("k"), utf8("v") } };

/* The mqtt_properties form of ALL_CONNACK_PROPERTIES. */
mqtt_properties all_connack_properties() {
  mqtt_properties p{};
  p.present = MQTT_PROPERTY(0x11) | MQTT_PROPERTY(0x12) | MQTT_PROPERTY(0x13) | MQTT_PROPERTY(0x15) | MQTT_PROPERTY(0x16) |
              MQTT_PROPERTY(0x1A) | MQTT_PROPERTY(0x1C) | MQTT_PROPERTY(0x1F) | MQTT_PROPERTY(0x21) | MQTT_PROPERTY(0x22) |
              MQTT_PROPERTY(0x24) | MQTT_PROPERTY(0x25) | MQTT_PROPERTY(0x27) | MQTT_PROPERTY(0x28) | MQTT_PROPERTY(0x29) |
              MQTT_PROPERTY(0x2A);
  p.session_expiry_interval = 30;
  p.assigned_client_identifier = utf8("id-1");
  p.server_keep_alive = 20;
  p.authentication_method = utf8("SCRAM");
  p.authentication_data = binary("xyz");
  p.response_information = utf8("resp/");
  p.server_reference = utf8("other");
  p.reason_string = utf8("ok");
  p.receive_maximum = 10;
  p.topic_alias_maximum = 5;
  p.maximum_qos = 1;
  p.retain_available = 0;
  p.user_properties = CONNACK_USER;
  p.user_properties_count = 1;
  p.maximum_packet_size = 1024;
  p.wildcard_subscription_available = 0;
  p.subscription_identifier_available = 0;
  p.shared_subscription_available = 0;
  return p;
}

/* A client that sent a CONNECT with these properties and this Clean Start, and waits for the CONNACK. */
EndpointPtr client_with(const mqtt_properties *properties, unsigned clean_start = 1) {
  mqtt_connect_message connect = connect_message(5);
  connect.properties = properties;
  connect.clean_start = clean_start;
  return client_after(connect);
}

const Factory a_new_client = [] {
  return new_client();
};
const Factory a_connecting_client = [] {
  return client_after(connect_message(5));
};
const Factory a_connected_client = [] {
  return connected_client(5);
};

/* A client that sent Clean Start 0, so Session Present 1 is valid. */
const Factory a_resuming_client = [] {
  return client_with(nullptr, 0);
};

/* A client that sent an Authentication Method and Request Response Information 1, so every CONNACK property is
 * valid. */
const Factory a_client_for_every_property = [] {
  mqtt_properties p{};
  p.present = MQTT_PROPERTY(0x15) | MQTT_PROPERTY(0x19);
  p.authentication_method = utf8("SCRAM");
  p.request_response_information = 1;
  return client_with(&p);
};

/* The server-side CONNECT that matches a_client_for_every_property. */
const Bytes CONNECT_FOR_EVERY_PROPERTY = connect_v5(props(prop_str(0x15, "SCRAM") + prop_byte(0x19, 1)));

/* A client that sent Request Problem Information 0. */
EndpointPtr client_without_problem_information() {
  mqtt_properties p{};
  p.present = MQTT_PROPERTY(0x17);
  p.request_problem_information = 0;
  mqtt_connect_message connect = connect_message(5);
  connect.properties = &p;
  return connected_client(connect, connack_v5());
}

const Bytes CONNECT_WITHOUT_PROBLEM_INFORMATION = connect_v5(props(prop_byte(0x17, 0)));

mqtt_connack_message connack_with(const mqtt_properties *properties, uint8_t reason_code = 0) {
  mqtt_connack_message connack = connack_message();
  connack.reason_code = reason_code;
  connack.properties = properties;
  return connack;
}

/* Server to client packets other than CONNACK and AUTH, written by hand. */
std::vector<Bytes> server_packets_other_than_connack() {
  return { packet(0x30, str("t") + props() + raw("x")),
    packet(0x40, u16(1)),
    packet(0x50, u16(1)),
    packet(0x62, u16(1)),
    packet(0x70, u16(1)),
    packet(0x90, u16(1) + props() + u8(0x00)),
    packet(0xB0, u16(1) + props() + u8(0x00)),
    hex("d0 00"),
    hex("e0 00") };
}

const mqtt_byte GRANTED_QOS_0[] = { 0x00 };

/* A server message other than CONNACK and AUTH. */
mqtt_message server_message(int which) {
  switch (which) {
    case 0: {
      mqtt_publish_message publish{};
      publish.topic_name = utf8("t");
      publish.payload = payload_of("x");
      return message_of(publish);
    }
    case 1:
      return message_of(MQTT_PACKET_TYPE_PUBACK, mqtt_ack_message{ 1, 0x00, nullptr });
    case 2:
      return message_of(MQTT_PACKET_TYPE_SUBACK, mqtt_suback_message{ 1, nullptr, GRANTED_QOS_0, 1 });
    case 3:
      return message_of(MQTT_PACKET_TYPE_UNSUBACK, mqtt_suback_message{ 1, nullptr, GRANTED_QOS_0, 1 });
    case 4:
      return message_of(MQTT_PACKET_TYPE_PINGRESP);
    default:
      return message_of(MQTT_PACKET_TYPE_DISCONNECT, mqtt_reason_message{ 0x00, nullptr });
  }
}

} // namespace

/**
 * DECODER
 */

TEST_CASE("v5 CONNACK: the client decodes a minimal CONNACK and the connection is up", "[v5][connack][decoder]") {
  Decoded result = decode_checked(a_connecting_client, hex("20 03 00 00 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 5);
  REQUIRE(result.events == Events{ "connack_begin", "connack_properties_begin length=0", SUCCESS_END });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 CONNACK: the client reports the CONNACK end only after the last byte", "[v5][connack][decoder]") {
  EndpointPtr client = client_after(connect_message(5));

  Decoded head = decode(*client, hex("20 03 00 00"));
  Decoded tail = decode(*client, hex("00"));

  REQUIRE(head.result == MQTT_RESULT_DONE);
  REQUIRE(head.events == Events{ "connack_begin" });
  REQUIRE(head.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
  REQUIRE(tail.result == MQTT_RESULT_DONE);
  REQUIRE(tail.events == Events{ "connack_properties_begin length=0", SUCCESS_END });
  REQUIRE(tail.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 CONNACK: the client decodes Session Present 1 after Clean Start 0", "[v5][connack][decoder]") {
  Decoded result = decode_checked(a_resuming_client, hex("20 03 01 00 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connack_begin", "connack_properties_begin length=0", connack_end(1, 0x00) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 CONNACK: the client rejects Session Present 1 after Clean Start 1 [MQTT-3.2.2-4]", "[v5][connack][decoder]") {
  Decoded result = decode_checked(a_connecting_client, hex("20 03 01 00 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "connack_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the client rejects set reserved Connect Acknowledge Flags [MQTT-3.2.2-1]", "[v5][connack][decoder]") {
  uint8_t flags = GENERATE(0x02, 0x03, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0xFE, 0xFF);

  Decoded result = decode_checked(a_resuming_client, packet(0x20, u8(flags) + u8(0x00) + props()));

  INFO("flags " << int(flags));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "connack_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the client rejects set fixed header flags", "[v5][connack][decoder]") {
  uint8_t first_byte = GENERATE(0x21, 0x22, 0x24, 0x28, 0x2F);

  Decoded result = decode_checked(a_connecting_client, packet(first_byte, hex("00 00 00")));

  INFO("first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
}

TEST_CASE("v5 CONNACK: the client closes the connection after a refusing Reason Code [MQTT-3.2.2-7] "
          "[MQTT-3.2.2-8]",
    "[v5][connack][decoder]") {
  int code = GENERATE(from_range(REFUSING_CODES));

  Decoded result = decode_checked(a_connecting_client, packet(0x20, u8(0x00) + u8(code) + props()));

  INFO("reason code " << reason_hex(code));
  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 5);
  REQUIRE(result.events == Events{ "connack_begin", "connack_properties_begin length=0", connack_end(0, code) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the client ignores the bytes after a refusing CONNACK [MQTT-3.2.2-7]", "[v5][connack][decoder]") {
  Decoded result = decode_checked(a_connecting_client, hex("20 03 00 87 00 d0 00 20 03 00 00 00"));

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 5);
  REQUIRE(result.events == Events{ "connack_begin", "connack_properties_begin length=0", connack_end(0, 0x87) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the client stays closed after a refusing CONNACK [MQTT-3.2.2-7]", "[v5][connack][decoder]") {
  EndpointPtr client = client_after(connect_message(5));
  Bytes connack = hex("20 03 00 80 00");
  Bytes pingresp = hex("d0 00");
  REQUIRE(decode(*client, connack).result == MQTT_RESULT_CLOSE_CONNECTION);

  mqtt_result again = mqtt_codec_decode(&client->codec, pingresp.data(), pingresp.size());

  REQUIRE(again == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(client->codec.decoder.data_parsed == 0);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(client->recorder.events == Events{ "connack_begin", "connack_properties_begin length=0", connack_end(0, 0x80) });
}

TEST_CASE("v5 CONNACK: the client cannot send after a refusing CONNACK [MQTT-3.2.2-7]", "[v5][connack][encoder]") {
  EndpointPtr client = client_after(connect_message(5));
  REQUIRE(decode(*client, hex("20 03 00 87 00")).result == MQTT_RESULT_CLOSE_CONNECTION);

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_PINGREQ));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the client decodes the properties of a refusing CONNACK", "[v5][connack][decoder]") {
  uint8_t code = GENERATE(0x9C, 0x9D);
  Bytes properties = prop_str(0x1C, "other:1883") + prop_str(0x1F, "moved") + prop_user("a", "b");

  Decoded result = decode_checked(a_connecting_client, packet(0x20, u8(0x00) + u8(code) + props(properties)));

  INFO("reason code " << int(code));
  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == properties.size() + 5);
  REQUIRE(result.events == Events{ "connack_begin",
                               "connack_properties_begin length=" + std::to_string(properties.size()),
                               "property server_reference=\"other:1883\"",
                               "property reason_string=\"moved\"",
                               "property user_property=\"a\"=\"b\"",
                               connack_end(0, code) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the client rejects a Reason Code that CONNACK does not allow [MQTT-3.2.2-8]", "[v5][connack][decoder]") {
  int code = GENERATE(from_range(INVALID_CODES));

  Decoded result = decode_checked(a_connecting_client, packet(0x20, u8(0x00) + u8(code) + props()));

  INFO("reason code " << reason_hex(code));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "connack_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "v5 CONNACK: the client rejects Session Present 1 with a non-zero Reason Code [MQTT-3.2.2-6]", "[v5][connack][decoder]") {
  int code = GENERATE(0x80, 0x87, 0x88, 0x9F);

  Decoded result = decode_checked(a_resuming_client, packet(0x20, u8(0x01) + u8(code) + props()));

  INFO("reason code " << reason_hex(code));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "connack_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the client decodes every property in order", "[v5][connack][decoder]") {
  Decoded result = decode_checked(a_client_for_every_property, connack_v5(props(ALL_CONNACK_PROPERTIES)));

  Events expected = { "connack_begin", "connack_properties_begin length=" + std::to_string(ALL_CONNACK_PROPERTIES.size()) };
  expected.insert(expected.end(), ALL_CONNACK_PROPERTY_EVENTS.begin(), ALL_CONNACK_PROPERTY_EVENTS.end());
  expected.push_back(SUCCESS_END);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == ALL_CONNACK_PROPERTIES.size() + 5);
  REQUIRE(result.events == expected);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 CONNACK: the client accepts the boundary values of each property", "[v5][connack][decoder]") {
  Bytes property;
  std::string event;
  std::tie(property, event) = GENERATE(table<Bytes, std::string>({ { prop_u32(0x11, 0), "property session_expiry_interval=0" },
      { prop_u32(0x11, 0xFFFFFFFF), "property session_expiry_interval=4294967295" },
      { prop_u16(0x13, 0), "property server_keep_alive=0" },
      { prop_u16(0x13, 65535), "property server_keep_alive=65535" },
      { prop_str(0x1C, ""), "property server_reference=\"\"" },
      { prop_str(0x1F, ""), "property reason_string=\"\"" },
      { prop_u16(0x21, 1), "property receive_maximum=1" },
      { prop_u16(0x21, 65535), "property receive_maximum=65535" },
      { prop_u16(0x22, 0), "property topic_alias_maximum=0" },
      { prop_u16(0x22, 65535), "property topic_alias_maximum=65535" },
      { prop_byte(0x24, 0), "property maximum_qos=0" },
      { prop_byte(0x24, 1), "property maximum_qos=1" },
      { prop_byte(0x25, 0), "property retain_available=0" },
      { prop_byte(0x25, 1), "property retain_available=1" },
      { prop_user("", ""), "property user_property=\"\"=\"\"" },
      { prop_u32(0x27, 1), "property maximum_packet_size=1" },
      { prop_u32(0x27, 0xFFFFFFFF), "property maximum_packet_size=4294967295" },
      { prop_byte(0x28, 0), "property wildcard_subscription_available=0" },
      { prop_byte(0x28, 1), "property wildcard_subscription_available=1" },
      { prop_byte(0x29, 0), "property subscription_identifier_available=0" },
      { prop_byte(0x29, 1), "property subscription_identifier_available=1" },
      { prop_byte(0x2A, 0), "property shared_subscription_available=0" },
      { prop_byte(0x2A, 1), "property shared_subscription_available=1" } }));

  Decoded result = decode_checked(a_connecting_client, connack_v5(props(property)));

  INFO("property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events ==
          Events{ "connack_begin", "connack_properties_begin length=" + std::to_string(property.size()), event, SUCCESS_END });
}

TEST_CASE("v5 CONNACK: the client rejects a property value out of range", "[v5][connack][decoder]") {
  Bytes property = GENERATE(prop_u16(0x21, 0),
      prop_byte(0x24, 2),
      prop_byte(0x24, 0xFF),
      prop_byte(0x25, 2),
      prop_byte(0x25, 0xFF),
      prop_u32(0x27, 0),
      prop_byte(0x28, 2),
      prop_byte(0x29, 2),
      prop_byte(0x2A, 2),
      prop_byte(0x2A, 0x80));

  Decoded result = decode_checked(a_connecting_client, connack_v5(props(property)));

  INFO("property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "connack_begin", "connack_properties_begin length=" + std::to_string(property.size()) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the client rejects a CONNACK property repeated", "[v5][connack][decoder]") {
  std::string first_event;
  Bytes property;
  std::tie(property, first_event) =
      GENERATE(table<Bytes, std::string>({ { prop_u32(0x11, 1), "property session_expiry_interval=1" },
          { prop_str(0x12, "id"), "property assigned_client_identifier=\"id\"" },
          { prop_u16(0x13, 1), "property server_keep_alive=1" },
          { prop_str(0x1A, "r"), "property response_information=\"r\"" },
          { prop_str(0x1C, "s"), "property server_reference=\"s\"" },
          { prop_str(0x1F, "r"), "property reason_string=\"r\"" },
          { prop_u16(0x21, 1), "property receive_maximum=1" },
          { prop_u16(0x22, 1), "property topic_alias_maximum=1" },
          { prop_byte(0x24, 1), "property maximum_qos=1" },
          { prop_byte(0x25, 1), "property retain_available=1" },
          { prop_u32(0x27, 100), "property maximum_packet_size=100" },
          { prop_byte(0x28, 1), "property wildcard_subscription_available=1" },
          { prop_byte(0x29, 1), "property subscription_identifier_available=1" },
          { prop_byte(0x2A, 1), "property shared_subscription_available=1" } }));
  Bytes properties = prop_str(0x15, "SCRAM") + property + property;

  Decoded result = decode_checked(a_client_for_every_property, connack_v5(props(properties)));

  INFO("property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "connack_begin",
                               "connack_properties_begin length=" + std::to_string(properties.size()),
                               "property authentication_method=\"SCRAM\"",
                               first_event });
}

TEST_CASE("v5 CONNACK: the client rejects the Authentication Method or Authentication Data repeated", "[v5][connack][decoder]") {
  Bytes properties = GENERATE(prop_str(0x15, "SCRAM") + prop_str(0x15, "SCRAM"),
      prop_str(0x15, "SCRAM") + prop_bin(0x16, raw("a")) + prop_bin(0x16, raw("b")));

  Decoded result = decode_checked(a_client_for_every_property, connack_v5(props(properties)));

  INFO("properties " << to_hex(properties));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNACK: the client accepts User Properties repeated, in order", "[v5][connack][decoder]") {
  Bytes properties = prop_user("a", "1") + prop_user("a", "2") + prop_user("b", "3");

  Decoded result = decode_checked(a_connecting_client, connack_v5(props(properties)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connack_begin",
                               "connack_properties_begin length=" + std::to_string(properties.size()),
                               "property user_property=\"a\"=\"1\"",
                               "property user_property=\"a\"=\"2\"",
                               "property user_property=\"b\"=\"3\"",
                               SUCCESS_END });
}

TEST_CASE("v5 CONNACK: the client rejects a property that CONNACK does not allow", "[v5][connack][decoder]") {
  Bytes property = GENERATE(prop_byte(0x01, 0),
      prop_u32(0x02, 1),
      prop_str(0x03, "t"),
      prop_str(0x08, "t"),
      prop_bin(0x09, raw("c")),
      prop_vbi(0x0B, 1),
      prop_byte(0x17, 1),
      prop_u32(0x18, 1),
      prop_byte(0x19, 1),
      prop_u16(0x23, 1));

  Decoded result = decode_checked(a_client_for_every_property, connack_v5(props(property)));

  INFO("property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connack_begin", "connack_properties_begin length=" + std::to_string(property.size()) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the client rejects Authentication Data without an Authentication Method", "[v5][connack][decoder]") {
  Decoded result = decode_checked(a_client_for_every_property, connack_v5(props(prop_bin(0x16, raw("x")))));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNACK: the client rejects a CONNACK without a Property Length", "[v5][connack][decoder]") {
  Decoded result = decode_checked(a_connecting_client, hex("20 02 00 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connack_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the client rejects a Remaining Length that does not match the fields", "[v5][connack][decoder]") {
  Bytes bytes = GENERATE(hex("20 00"),
      hex("20 01 00"),
      hex("20 04 00 00 00 00"),
      hex("20 03 00 00 05 1f 00 02 61 62"),
      hex("20 08 00 00 03 21 00 0a 21 00"));

  Decoded result = decode_checked(a_connecting_client, bytes);

  INFO("bytes " << to_hex(bytes));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the client records the limits that the server announces", "[v5][connack][decoder]") {
  Bytes properties = prop_u16(0x21, 10) + prop_u16(0x22, 5) + prop_byte(0x24, 1) + prop_byte(0x25, 0) + prop_u32(0x27, 1024) +
                     prop_byte(0x28, 0) + prop_byte(0x29, 0) + prop_byte(0x2A, 0);

  EndpointPtr client = connected_client(connect_message(5), connack_v5(props(properties)));

  const mqtt_codec_limits &limits = client->codec.peer_limits;
  REQUIRE(limits.receive_maximum == 10);
  REQUIRE(limits.topic_alias_maximum == 5);
  REQUIRE(limits.maximum_qos == 1);
  REQUIRE(limits.retain_available == 0);
  REQUIRE(limits.maximum_packet_size == 1024);
  REQUIRE(limits.wildcard_subscription_available == 0);
  REQUIRE(limits.subscription_identifiers_available == 0);
  REQUIRE(limits.shared_subscription_available == 0);
  REQUIRE(client->codec.send_quota == 10);
}

TEST_CASE("v5 CONNACK: the client uses the default limits when the server announces none", "[v5][connack][decoder]") {
  EndpointPtr client = connected_client(connect_message(5), connack_v5());

  const mqtt_codec_limits &limits = client->codec.peer_limits;
  REQUIRE(limits.receive_maximum == 65535);
  REQUIRE(limits.topic_alias_maximum == 0);
  REQUIRE(limits.maximum_qos == 2);
  REQUIRE(limits.retain_available == 1);
  REQUIRE(limits.wildcard_subscription_available == 1);
  REQUIRE(limits.subscription_identifiers_available == 1);
  REQUIRE(limits.shared_subscription_available == 1);
  REQUIRE(client->codec.send_quota == 65535);
}

TEST_CASE("v5 CONNACK: the client rejects a second CONNACK [MQTT-3.2.0-2]", "[v5][connack][decoder]") {
  Decoded result = decode_checked(a_connected_client, connack_v5());

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the client rejects a second CONNACK in the same input [MQTT-3.2.0-2]", "[v5][connack][decoder]") {
  Decoded result = decode_checked(a_connecting_client, connack_v5() + connack_v5());

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 5);
  REQUIRE(result.events == Events{ "connack_begin", "connack_properties_begin length=0", SUCCESS_END });
}

TEST_CASE("v5 CONNACK: the client rejects a CONNACK before it sends CONNECT", "[v5][connack][decoder]") {
  Decoded result = decode_checked(a_new_client, connack_v5());

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
}

TEST_CASE("v5 CONNACK: the server rejects a CONNACK", "[v5][connack][decoder]") {
  Factory server = GENERATE(Factory([] {
    return new_server();
  }),
      Factory([] {
        return server_after(connect_v5());
      }),
      Factory([] {
        return connected_server(5);
      }));

  Decoded result = decode_checked(server, connack_v5());

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the client rejects a server packet other than CONNACK or AUTH before CONNACK "
          "[MQTT-3.2.0-1]",
    "[v5][connack][decoder]") {
  Bytes bytes = GENERATE(from_range(server_packets_other_than_connack()));

  Decoded result = decode_checked(a_connecting_client, bytes);

  INFO("packet " << to_hex(bytes));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the client accepts an AUTH before CONNACK after a CONNECT with an Authentication Method "
          "[MQTT-3.2.0-1]",
    "[v5][connack][decoder]") {
  Bytes properties = prop_str(0x15, "SCRAM");

  Decoded result = decode_checked(a_client_for_every_property, packet(0xF0, u8(0x18) + props(properties)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "auth_begin",
                               "auth_properties_begin length=" + std::to_string(properties.size()),
                               "property authentication_method=\"SCRAM\"",
                               "auth_end reason_code=0x18" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 CONNACK: the client accepts server packets after a successful CONNACK [MQTT-3.2.0-1]", "[v5][connack][decoder]") {
  Decoded result = decode_checked(a_connecting_client, connack_v5() + hex("d0 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 7);
  REQUIRE(result.events == Events{ "connack_begin", "connack_properties_begin length=0", SUCCESS_END, "pingresp" });
}

TEST_CASE("v5 CONNACK: the client rejects Response Information it did not request [MQTT-3.1.2-28]", "[v5][connack][decoder]") {
  Factory client = GENERATE(Factory([] {
    return client_after(connect_message(5));
  }),
      Factory([] {
        mqtt_properties p{};
        p.present = MQTT_PROPERTY(0x19);
        p.request_response_information = 0;
        return client_with(&p);
      }));
  Bytes properties = prop_str(0x1A, "resp/");

  Decoded result = decode_checked(client, connack_v5(props(properties)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "connack_begin", "connack_properties_begin length=" + std::to_string(properties.size()) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the client accepts Response Information that it requested [MQTT-3.1.2-28]", "[v5][connack][decoder]") {
  Bytes properties = prop_str(0x1A, "resp/");

  Decoded result = decode_checked(a_client_for_every_property, connack_v5(props(prop_str(0x15, "SCRAM") + properties)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connack_begin",
                               "connack_properties_begin length=" + std::to_string(properties.size() + 8),
                               "property authentication_method=\"SCRAM\"",
                               "property response_information=\"resp/\"",
                               SUCCESS_END });
}

TEST_CASE("v5 CONNACK: after Request Problem Information 0, the client rejects a Reason String or User Property "
          "in an acknowledgement [MQTT-3.1.2-29]",
    "[v5][connack][decoder]") {
  Bytes property = GENERATE(prop_str(0x1F, "why"), prop_user("k", "v"));
  int which = GENERATE(0, 1, 2);
  /* The client sends the request first, so the acknowledgement answers something. */
  Factory client = [which] {
    EndpointPtr endpoint = client_without_problem_information();
    mqtt_subscription subscription{ utf8("a"), {} };
    mqtt_utf8_string filter = utf8("a");
    mqtt_publish_message publish{};
    publish.qos = 1;
    publish.packet_identifier = 1;
    publish.topic_name = utf8("t");
    mqtt_message request = which == 0   ? message_of(publish)
                           : which == 1 ? message_of(mqtt_subscribe_message{ 1, nullptr, &subscription, 1 })
                                        : message_of(mqtt_unsubscribe_message{ 1, nullptr, &filter, 1 });
    REQUIRE(encode(*endpoint, request).result == MQTT_RESULT_DONE);
    return endpoint;
  };
  Bytes bytes = which == 0   ? packet(0x40, u16(1) + u8(0x00) + props(property))
                : which == 1 ? packet(0x90, u16(1) + props(property) + u8(0x00))
                             : packet(0xB0, u16(1) + props(property) + u8(0x00));
  std::string name = which == 0 ? "puback" : which == 1 ? "suback" : "unsuback";

  Decoded result = decode_checked(client, bytes);

  INFO("packet " << to_hex(bytes));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ name + "_begin", name + "_properties_begin length=" + std::to_string(property.size()) });
}

TEST_CASE("v5 CONNACK: after Request Problem Information 0, the client rejects a Reason String in an AUTH "
          "[MQTT-3.1.2-29]",
    "[v5][connack][decoder]") {
  Factory client = [] {
    mqtt_properties p{};
    p.present = MQTT_PROPERTY(0x15) | MQTT_PROPERTY(0x17);
    p.authentication_method = utf8("SCRAM");
    p.request_problem_information = 0;
    return client_with(&p);
  };
  Bytes properties = prop_str(0x15, "SCRAM") + prop_str(0x1F, "why");

  Decoded result = decode_checked(client, packet(0xF0, u8(0x18) + props(properties)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "auth_begin",
                               "auth_properties_begin length=" + std::to_string(properties.size()),
                               "property authentication_method=\"SCRAM\"" });
}

TEST_CASE("v5 CONNACK: after Request Problem Information 0, the client accepts a Reason String or User Property "
          "in CONNACK, PUBLISH, and DISCONNECT [MQTT-3.1.2-29]",
    "[v5][connack][decoder]") {
  Bytes properties = prop_str(0x1F, "why") + prop_user("k", "v");
  Factory client = [] {
    mqtt_properties p{};
    p.present = MQTT_PROPERTY(0x17);
    p.request_problem_information = 0;
    return client_with(&p);
  };
  Bytes bytes = connack_v5(props(properties)) + packet(0x30, str("t") + props(prop_user("k", "v")) + raw("x")) +
                packet(0xE0, u8(0x00) + props(properties));

  Decoded result = decode_checked(client, bytes);

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events == Events{ "connack_begin",
                               "connack_properties_begin length=" + std::to_string(properties.size()),
                               "property reason_string=\"why\"",
                               "property user_property=\"k\"=\"v\"",
                               SUCCESS_END,
                               "publish_begin",
                               "topic_name=\"t\"",
                               "publish_properties_begin length=7",
                               "property user_property=\"k\"=\"v\"",
                               "payload=\"x\"",
                               "publish_end dup=0 qos=0 retain=0 packet_identifier=0",
                               "disconnect_begin",
                               "disconnect_properties_begin length=" + std::to_string(properties.size()),
                               "property reason_string=\"why\"",
                               "property user_property=\"k\"=\"v\"",
                               "disconnect_end reason_code=0x00" });
}

TEST_CASE("v5 CONNACK: by default, the client accepts a Reason String in an acknowledgement [MQTT-3.1.2-29]",
    "[v5][connack][decoder]") {
  Factory client = [] {
    EndpointPtr endpoint = connected_client(5);
    mqtt_subscription subscription{ utf8("a"), {} };
    REQUIRE(encode(*endpoint, message_of(mqtt_subscribe_message{ 1, nullptr, &subscription, 1 })).result == MQTT_RESULT_DONE);
    return endpoint;
  };

  Decoded result = decode_checked(client, packet(0x90, u16(1) + props(prop_str(0x1F, "why")) + u8(0x00)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "suback_begin",
                               "suback_properties_begin length=6",
                               "property reason_string=\"why\"",
                               "reason_code=0x00",
                               "suback_end packet_identifier=1" });
}

/**
 * ENCODER
 */

TEST_CASE("v5 CONNACK: the server encodes a minimal CONNACK and the connection is up", "[v5][connack][encoder]") {
  EndpointPtr server = server_after(connect_v5());

  Encoded encoded = encode(*server, message_of(connack_message()));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("20 03 00 00 00"));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 CONNACK: the server encodes an empty property list as a Property Length of 0", "[v5][connack][encoder]") {
  mqtt_properties empty{};
  EndpointPtr server = server_after(connect_v5());

  Encoded encoded = encode(*server, message_of(connack_with(&empty)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("20 03 00 00 00"));
}

TEST_CASE("v5 CONNACK: the server encodes Session Present 1 after Clean Start 0", "[v5][connack][encoder]") {
  mqtt_connack_message connack = connack_message();
  connack.session_present = 1;
  EndpointPtr server = server_after(connect_v5(props(), 0x00));

  Encoded encoded = encode(*server, message_of(connack));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("20 03 01 00 00"));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 CONNACK: the server cannot encode Session Present 1 after Clean Start 1 [MQTT-3.2.2-2]", "[v5][connack][encoder]") {
  mqtt_connack_message connack = connack_message();
  connack.session_present = 1;
  EndpointPtr server = server_after(connect_v5(props(), 0x02));

  Encoded encoded = encode(*server, message_of(connack));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 CONNACK: the server encodes each refusing Reason Code and closes the connection [MQTT-3.2.2-7] "
          "[MQTT-3.2.2-8]",
    "[v5][connack][encoder]") {
  int code = GENERATE(from_range(REFUSING_CODES));
  EndpointPtr server = server_after(connect_v5());

  Encoded encoded = encode(*server, message_of(connack_with(nullptr, static_cast<uint8_t>(code))));

  INFO("reason code " << reason_hex(code));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0x20, u8(0x00) + u8(code) + props()));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the server cannot send anything after a refusing CONNACK [MQTT-3.2.2-7]", "[v5][connack][encoder]") {
  int which = GENERATE(0, 4, 5);
  EndpointPtr server = server_after(connect_v5());
  REQUIRE(encode(*server, message_of(connack_with(nullptr, 0x87))).result == MQTT_RESULT_DONE);

  Encoded encoded = encode(*server, server_message(which));

  INFO("message " << which);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "v5 CONNACK: the server cannot encode a Reason Code that CONNACK does not allow [MQTT-3.2.2-8]", "[v5][connack][encoder]") {
  int code = GENERATE(from_range(INVALID_CODES));
  EndpointPtr server = server_after(connect_v5());

  Encoded encoded = encode(*server, message_of(connack_with(nullptr, static_cast<uint8_t>(code))));

  INFO("reason code " << reason_hex(code));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 CONNACK: the server cannot encode Session Present 1 with a non-zero Reason Code [MQTT-3.2.2-6]",
    "[v5][connack][encoder]") {
  int code = GENERATE(0x80, 0x87, 0x88, 0x9F);
  mqtt_connack_message connack = connack_with(nullptr, static_cast<uint8_t>(code));
  connack.session_present = 1;
  EndpointPtr server = server_after(connect_v5(props(), 0x00));

  Encoded encoded = encode(*server, message_of(connack));

  INFO("reason code " << reason_hex(code));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 CONNACK: the server encodes every property in order of identifier", "[v5][connack][encoder]") {
  mqtt_properties properties = all_connack_properties();
  EndpointPtr server = server_after(CONNECT_FOR_EVERY_PROPERTY);

  Encoded encoded = encode(*server, message_of(connack_with(&properties)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == connack_v5(props(ALL_CONNACK_PROPERTIES)));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 CONNACK: a client decodes what a server encodes", "[v5][connack][encoder][decoder]") {
  mqtt_properties properties = all_connack_properties();
  EndpointPtr server = server_after(CONNECT_FOR_EVERY_PROPERTY);
  EndpointPtr client = a_client_for_every_property();

  Decoded result = send(*server, *client, message_of(connack_with(&properties)));

  Events expected = { "connack_begin", "connack_properties_begin length=" + std::to_string(ALL_CONNACK_PROPERTIES.size()) };
  expected.insert(expected.end(), ALL_CONNACK_PROPERTY_EVENTS.begin(), ALL_CONNACK_PROPERTY_EVENTS.end());
  expected.push_back(SUCCESS_END);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == expected);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 CONNACK: the server encodes User Properties in array order", "[v5][connack][encoder]") {
  const mqtt_user_property users[] = { { utf8("b"), utf8("1") }, { utf8("a"), utf8("2") } };
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("r");
  properties.user_properties = users;
  properties.user_properties_count = 2;
  EndpointPtr server = server_after(connect_v5());

  Encoded encoded = encode(*server, message_of(connack_with(&properties)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == connack_v5(props(prop_str(0x1F, "r") + prop_user("b", "1") + prop_user("a", "2"))));
}

TEST_CASE("v5 CONNACK: the server cannot encode a property value out of range", "[v5][connack][encoder]") {
  mqtt_properties properties{};
  int which = GENERATE(range(0, 9));
  switch (which) {
    case 0:
      properties.present = MQTT_PROPERTY(0x21);
      properties.receive_maximum = 0;
      break;
    case 1:
      properties.present = MQTT_PROPERTY(0x24);
      properties.maximum_qos = 2;
      break;
    case 2:
      properties.present = MQTT_PROPERTY(0x24);
      properties.maximum_qos = 0xFF;
      break;
    case 3:
      properties.present = MQTT_PROPERTY(0x25);
      properties.retain_available = 2;
      break;
    case 4:
      properties.present = MQTT_PROPERTY(0x27);
      properties.maximum_packet_size = 0;
      break;
    case 5:
      properties.present = MQTT_PROPERTY(0x28);
      properties.wildcard_subscription_available = 2;
      break;
    case 6:
      properties.present = MQTT_PROPERTY(0x29);
      properties.subscription_identifier_available = 2;
      break;
    case 7:
      properties.present = MQTT_PROPERTY(0x2A);
      properties.shared_subscription_available = 2;
      break;
    default:
      properties.present = MQTT_PROPERTY(0x2A);
      properties.shared_subscription_available = 0xFF;
      break;
  }
  EndpointPtr server = server_after(connect_v5());

  Encoded encoded = encode(*server, message_of(connack_with(&properties)));

  INFO("case " << which);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 CONNACK: the server cannot encode a property that CONNACK does not allow", "[v5][connack][encoder]") {
  static const mqtt_intv subscription_identifier[] = { 1 };
  mqtt_properties properties{};
  int identifier = GENERATE(0x01, 0x02, 0x03, 0x08, 0x09, 0x0B, 0x17, 0x18, 0x19, 0x23);
  properties.present = identifier == 0x0B ? 0 : MQTT_PROPERTY(identifier);
  properties.payload_format_indicator = 1;
  properties.message_expiry_interval = 1;
  properties.content_type = utf8("t");
  properties.response_topic = utf8("t");
  properties.correlation_data = binary("c");
  properties.subscription_identifiers = subscription_identifier;
  properties.subscription_identifiers_count = identifier == 0x0B ? 1 : 0;
  properties.request_problem_information = 1;
  properties.will_delay_interval = 1;
  properties.request_response_information = 1;
  properties.topic_alias = 1;
  EndpointPtr server = server_after(connect_v5());

  Encoded encoded = encode(*server, message_of(connack_with(&properties)));

  INFO("property " << reason_hex(identifier));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 CONNACK: the server cannot encode Authentication Data without an Authentication Method", "[v5][connack][encoder]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x16);
  properties.authentication_data = binary("x");
  EndpointPtr server = server_after(CONNECT_FOR_EVERY_PROPERTY);

  Encoded encoded = encode(*server, message_of(connack_with(&properties)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNACK: the server records the limits it announces", "[v5][connack][encoder]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x21) | MQTT_PROPERTY(0x22) | MQTT_PROPERTY(0x24) | MQTT_PROPERTY(0x25) |
                       MQTT_PROPERTY(0x27) | MQTT_PROPERTY(0x28) | MQTT_PROPERTY(0x29) | MQTT_PROPERTY(0x2A);
  properties.receive_maximum = 10;
  properties.topic_alias_maximum = 5;
  properties.maximum_qos = 0;
  properties.retain_available = 0;
  properties.maximum_packet_size = 1024;
  properties.wildcard_subscription_available = 0;
  properties.subscription_identifier_available = 0;
  properties.shared_subscription_available = 0;

  EndpointPtr server = connected_server(connect_v5(), connack_with(&properties));

  const mqtt_codec_limits &limits = server->codec.local_limits;
  REQUIRE(limits.receive_maximum == 10);
  REQUIRE(limits.topic_alias_maximum == 5);
  REQUIRE(limits.maximum_qos == 0);
  REQUIRE(limits.retain_available == 0);
  REQUIRE(limits.maximum_packet_size == 1024);
  REQUIRE(limits.wildcard_subscription_available == 0);
  REQUIRE(limits.subscription_identifiers_available == 0);
  REQUIRE(limits.shared_subscription_available == 0);
}

TEST_CASE("v5 CONNACK: the server uses the default limits when it announces none", "[v5][connack][encoder]") {
  EndpointPtr server = connected_server(connect_v5(), connack_message());

  const mqtt_codec_limits &limits = server->codec.local_limits;
  REQUIRE(limits.receive_maximum == 65535);
  REQUIRE(limits.topic_alias_maximum == 0);
  REQUIRE(limits.maximum_qos == 2);
  REQUIRE(limits.retain_available == 1);
  REQUIRE(limits.wildcard_subscription_available == 1);
  REQUIRE(limits.subscription_identifiers_available == 1);
  REQUIRE(limits.shared_subscription_available == 1);
}

TEST_CASE("v5 CONNACK: the server cannot encode a second CONNACK [MQTT-3.2.0-2]", "[v5][connack][encoder]") {
  EndpointPtr server = connected_server(5);

  Encoded encoded = encode(*server, message_of(connack_message()));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 CONNACK: the server cannot encode a CONNACK before it receives CONNECT", "[v5][connack][encoder]") {
  EndpointPtr server = new_server();

  Encoded encoded = encode(*server, message_of(connack_message()));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
}

TEST_CASE("v5 CONNACK: the client cannot encode a CONNACK", "[v5][connack][encoder]") {
  Factory make = GENERATE(Factory([] {
    return new_client();
  }),
      Factory([] {
        return client_after(connect_message(5));
      }),
      Factory([] {
        return connected_client(5);
      }));
  EndpointPtr client = make();
  mqtt_codec_connection_state before = client->codec.connection_state;

  Encoded encoded = encode(*client, message_of(connack_message()));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == before);
}

TEST_CASE("v5 CONNACK: the server cannot encode a packet other than CONNACK or AUTH before CONNACK "
          "[MQTT-3.2.0-1]",
    "[v5][connack][encoder]") {
  int which = GENERATE(range(0, 6));
  EndpointPtr server = server_after(connect_v5());

  Encoded encoded = encode(*server, server_message(which));

  INFO("message " << which);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 CONNACK: the server can encode an AUTH before CONNACK after a CONNECT with an Authentication Method "
          "[MQTT-3.2.0-1]",
    "[v5][connack][encoder]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x15);
  properties.authentication_method = utf8("SCRAM");
  EndpointPtr server = server_after(CONNECT_FOR_EVERY_PROPERTY);

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_AUTH, mqtt_reason_message{ 0x18, &properties }));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0xF0, u8(0x18) + props(prop_str(0x15, "SCRAM"))));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 CONNACK: the server can encode other packets after a successful CONNACK [MQTT-3.2.0-1]", "[v5][connack][encoder]") {
  EndpointPtr server = connected_server(5);

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_PINGRESP));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("d0 00"));
}

TEST_CASE("v5 CONNACK: the server cannot encode Response Information that the client did not request "
          "[MQTT-3.1.2-28]",
    "[v5][connack][encoder]") {
  Bytes connect = GENERATE(connect_v5(), connect_v5(props(prop_byte(0x19, 0))));
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1A);
  properties.response_information = utf8("resp/");
  EndpointPtr server = server_after(connect);

  Encoded encoded = encode(*server, message_of(connack_with(&properties)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE(
    "v5 CONNACK: the server encodes Response Information that the client requested [MQTT-3.1.2-28]", "[v5][connack][encoder]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1A);
  properties.response_information = utf8("resp/");
  EndpointPtr server = server_after(connect_v5(props(prop_byte(0x19, 1))));

  Encoded encoded = encode(*server, message_of(connack_with(&properties)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == connack_v5(props(prop_str(0x1A, "resp/"))));
}

TEST_CASE("v5 CONNACK: after Request Problem Information 0, the server cannot encode a Reason String or User "
          "Property in an acknowledgement [MQTT-3.1.2-29]",
    "[v5][connack][encoder]") {
  static const mqtt_user_property user[] = { { utf8("k"), utf8("v") } };
  static const mqtt_byte granted[] = { 0x00 };
  mqtt_properties properties{};
  int property = GENERATE(0, 1);
  properties.present = property == 0 ? MQTT_PROPERTY(0x1F) : 0;
  properties.reason_string = utf8("why");
  properties.user_properties = user;
  properties.user_properties_count = property == 0 ? 0 : 1;
  int which = GENERATE(0, 1, 2);
  /* The server receives the request first, so the acknowledgement answers something. */
  Bytes request = which == 0   ? packet(0x32, str("t") + u16(1) + props() + raw("x"))
                  : which == 1 ? packet(0x82, u16(1) + props() + str("a") + u8(0x00))
                               : packet(0xA2, u16(1) + props() + str("a"));
  mqtt_message acknowledgement = which == 0 ? message_of(MQTT_PACKET_TYPE_PUBACK, mqtt_ack_message{ 1, 0x00, &properties })
                                 : which == 1
                                     ? message_of(MQTT_PACKET_TYPE_SUBACK, mqtt_suback_message{ 1, &properties, granted, 1 })
                                     : message_of(MQTT_PACKET_TYPE_UNSUBACK, mqtt_suback_message{ 1, &properties, granted, 1 });
  EndpointPtr server = connected_server(CONNECT_WITHOUT_PROBLEM_INFORMATION, connack_message());
  REQUIRE(decode(*server, request).result == MQTT_RESULT_DONE);

  Encoded encoded = encode(*server, acknowledgement);

  INFO("request " << to_hex(request) << ", property " << property);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNACK: after Request Problem Information 0, the server encodes a Reason String in CONNACK and "
          "DISCONNECT [MQTT-3.1.2-29]",
    "[v5][connack][encoder]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("why");
  EndpointPtr server = server_after(CONNECT_WITHOUT_PROBLEM_INFORMATION);

  Encoded connack = encode(*server, message_of(connack_with(&properties)));
  Encoded disconnect = encode(*server, message_of(MQTT_PACKET_TYPE_DISCONNECT, mqtt_reason_message{ 0x80, &properties }));

  REQUIRE(connack.result == MQTT_RESULT_DONE);
  REQUIRE(connack.bytes == connack_v5(props(prop_str(0x1F, "why"))));
  REQUIRE(disconnect.result == MQTT_RESULT_DONE);
  REQUIRE(disconnect.bytes == packet(0xE0, u8(0x80) + props(prop_str(0x1F, "why"))));
}

/**
 * A CONNACK THAT FITS THE CONNECT
 */

namespace {

/* A CONNECT with an empty Client Identifier. */
const Bytes EMPTY_ID_CONNECT = connect_v5(props(), 0x02, str(""));
/* A CONNECT with Will QoS 2 and Will Retain 1. */
const Bytes WILL_CONNECT = connect_v5(props(), 0x36, str("client") + props() + str("w") + bin(raw("x")));

mqtt_connect_message empty_id_connect() {
  mqtt_connect_message connect = connect_message(5);
  connect.client_identifier = utf8("");
  return connect;
}

mqtt_connect_message will_connect() {
  mqtt_connect_message connect = connect_message(5);
  connect.will = 1;
  connect.will_qos = 2;
  connect.will_retain = 1;
  connect.will_topic = utf8("w");
  connect.will_payload = binary("x");
  return connect;
}

/* A server decodes the CONNECT, then encodes a CONNACK with this Reason Code and these properties. */
Encoded connack_after(const Bytes &connect, uint8_t reason_code, const mqtt_properties *properties) {
  EndpointPtr server = server_after(connect);
  mqtt_connack_message connack = connack_message();
  connack.reason_code = reason_code;
  connack.properties = properties;
  return encode(*server, message_of(connack));
}

mqtt_properties assigned_identifier() {
  mqtt_properties p{};
  p.present = MQTT_PROPERTY(0x12);
  p.assigned_client_identifier = utf8("id-1");
  return p;
}

mqtt_properties maximum_qos(uint8_t qos) {
  mqtt_properties p{};
  p.present = MQTT_PROPERTY(0x24);
  p.maximum_qos = qos;
  return p;
}

mqtt_properties no_retain() {
  mqtt_properties p{};
  p.present = MQTT_PROPERTY(0x25);
  p.retain_available = 0;
  return p;
}

} // namespace

TEST_CASE("v5 CONNACK: the server must assign a Client Identifier in a successful CONNACK after an empty one "
          "[MQTT-3.2.2-16]",
    "[v5][connack][encoder]") {
  mqtt_properties assigned = assigned_identifier();

  Encoded without = connack_after(EMPTY_ID_CONNECT, 0x00, nullptr);
  Encoded with = connack_after(EMPTY_ID_CONNECT, 0x00, &assigned);
  Encoded refusing = connack_after(EMPTY_ID_CONNECT, 0x85, nullptr);

  REQUIRE(without.result == MQTT_RESULT_ERROR);
  REQUIRE(without.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(with.result == MQTT_RESULT_DONE);
  REQUIRE(refusing.result == MQTT_RESULT_DONE);
}

TEST_CASE("v5 CONNACK: the client rejects a successful CONNACK with no Assigned Client Identifier after an empty "
          "Client Identifier [MQTT-3.2.2-16]",
    "[v5][connack][decoder]") {
  Factory client = [] {
    return client_after(empty_id_connect());
  };

  Decoded without = decode_checked(client, connack_v5());
  Decoded with = decode_checked(client, connack_v5(props(prop_str(0x12, "id-1"))));

  REQUIRE(without.result == MQTT_RESULT_ERROR);
  REQUIRE(without.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(without.consumed == 4);
  REQUIRE(without.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(with.result == MQTT_RESULT_DONE);
  REQUIRE(with.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 CONNACK: the server cannot accept a Will QoS above the Maximum QoS in the same CONNACK "
          "[MQTT-3.2.2-12]",
    "[v5][connack][encoder]") {
  uint8_t qos = GENERATE(0, 1);
  mqtt_properties maximum = maximum_qos(qos);

  Encoded accepting = connack_after(WILL_CONNECT, 0x00, &maximum);
  Encoded refusing = connack_after(WILL_CONNECT, MQTT_REASON_CODE_QOS_NOT_SUPPORTED, &maximum);

  INFO("Maximum QoS " << int(qos));
  REQUIRE(accepting.result == MQTT_RESULT_ERROR);
  REQUIRE(accepting.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(refusing.result == MQTT_RESULT_DONE);
}

TEST_CASE("v5 CONNACK: the client rejects a successful CONNACK with a Maximum QoS below its Will QoS "
          "[MQTT-3.2.2-12]",
    "[v5][connack][decoder]") {
  uint8_t qos = GENERATE(0, 1);
  Factory client = [] {
    return client_after(will_connect());
  };

  Decoded result = decode_checked(client, connack_v5(props(prop_byte(0x24, qos))));

  INFO("Maximum QoS " << int(qos));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 6);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNACK: the server cannot accept Will Retain 1 in a CONNACK with Retain Available 0 [MQTT-3.2.2-13]",
    "[v5][connack][encoder]") {
  mqtt_properties retain = no_retain();

  Encoded accepting = connack_after(WILL_CONNECT, 0x00, &retain);
  Encoded refusing = connack_after(WILL_CONNECT, MQTT_REASON_CODE_RETAIN_NOT_SUPPORTED, &retain);

  REQUIRE(accepting.result == MQTT_RESULT_ERROR);
  REQUIRE(accepting.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(refusing.result == MQTT_RESULT_DONE);
}

TEST_CASE("v5 CONNACK: the client rejects a successful CONNACK with Retain Available 0 after Will Retain 1 "
          "[MQTT-3.2.2-13]",
    "[v5][connack][decoder]") {
  Factory client = [] {
    return client_after(will_connect());
  };

  Decoded result = decode_checked(client, connack_v5(props(prop_byte(0x25, 0))));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 6);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}
