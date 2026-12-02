#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

using Events = std::vector<std::string>;

namespace {

const Factory a_connected_server = [] { return connected_server(4); };
const Factory a_connected_client = [] { return connected_client(4); };

/* Side 0 is the server and side 1 is the client. The acknowledgements travel in both directions. */
const Factory &receiver(int side) {
  return side == 0 ? a_connected_server : a_connected_client;
}

EndpointPtr sender(int side) {
  return side == 0 ? connected_server(4) : connected_client(4);
}

const char *role(int side) {
  return side == 0 ? "server" : "client";
}

/* Each acknowledgement: its type, the first byte of its fixed header, and its event name. */
auto all_acks() {
  return Catch::Generators::table<mqtt_packet_type, uint8_t, std::string>({
      { MQTT_PACKET_TYPE_PUBACK, 0x40, "puback" },
      { MQTT_PACKET_TYPE_PUBREC, 0x50, "pubrec" },
      { MQTT_PACKET_TYPE_PUBREL, 0x62, "pubrel" },
      { MQTT_PACKET_TYPE_PUBCOMP, 0x70, "pubcomp" },
  });
}

mqtt_ack_message ack_of(uint16_t packet_identifier) {
  mqtt_ack_message ack{};
  ack.packet_identifier = packet_identifier;
  return ack;
}

} // namespace

/**
 * DECODER
 */

TEST_CASE("v3.1.1 PUBACK, PUBREC, PUBREL, PUBCOMP: the server and the client decode each acknowledgement "
          "[MQTT-3.6.1-1]",
    "[v311][acks][decoder]") {
  int side = GENERATE(0, 1);
  auto ack = GENERATE(all_acks());
  const std::string &name = std::get<2>(ack);

  Decoded result = decode_checked(receiver(side), u8(std::get<1>(ack)) + hex("02 00 07"));

  INFO(role(side) << " decodes " << name);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 4);
  REQUIRE(result.events == Events{ name + "_begin", name + "_end packet_identifier=7 reason_code=0x00" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 PUBACK, PUBREC, PUBREL, PUBCOMP: the decoder reads the Packet Identifier as a big-endian Two Byte "
          "Integer",
    "[v311][acks][decoder]") {
  auto ack = GENERATE(all_acks());
  auto row = GENERATE(table<std::string, std::string>({ { "01 02", "258" }, { "ff ff", "65535" }, { "00 01", "1" } }));
  const std::string &name = std::get<2>(ack);

  Decoded result = decode_checked(a_connected_client, u8(std::get<1>(ack)) + hex("02 " + std::get<0>(row)));

  INFO(name << " " << std::get<0>(row));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events ==
          Events{ name + "_begin", name + "_end packet_identifier=" + std::get<1>(row) + " reason_code=0x00" });
}

TEST_CASE("v3.1.1 PUBACK, PUBREC, PUBREL, PUBCOMP: the decoder rejects a Remaining Length other than 2, including "
          "an MQTT 5.0 Reason Code",
    "[v311][acks][decoder]") {
  int side = GENERATE(0, 1);
  auto ack = GENERATE(all_acks());
  std::string rest = GENERATE("00", "01 00", "03 00 07 00", "03 00 07 10", "04 00 07 00 00");
  const std::string &name = std::get<2>(ack);

  Decoded result = decode_checked(receiver(side), u8(std::get<1>(ack)) + hex(rest));

  INFO(role(side) << " decodes " << name << " with " << rest);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE((result.events.empty() || result.events == Events{ name + "_begin" }));
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 PUBACK, PUBREC, PUBCOMP: the decoder rejects set fixed header flags [MQTT-2.2.2-1] [MQTT-2.2.2-2]",
    "[v311][acks][decoder]") {
  int side = GENERATE(0, 1);
  uint8_t type = GENERATE(0x40, 0x50, 0x70);
  uint8_t flag = GENERATE(0x01, 0x02, 0x04, 0x08, 0x0F);

  Decoded result = decode_checked(receiver(side), u8(type | flag) + hex("02 00 07"));

  INFO(role(side) << " first byte " << int(type | flag));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 PUBREL: the decoder rejects fixed header flags other than 0010 [MQTT-3.6.1-1] [MQTT-2.2.2-2]",
    "[v311][acks][decoder]") {
  int side = GENERATE(0, 1);
  uint8_t first_byte = GENERATE(0x60, 0x61, 0x63, 0x64, 0x66, 0x6A, 0x6F);

  Decoded result = decode_checked(receiver(side), u8(first_byte) + hex("02 00 07"));

  INFO(role(side) << " first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 PUBACK, PUBREC, PUBREL, PUBCOMP: the decoder rejects Packet Identifier 0", "[v311][acks][decoder]") {
  int side = GENERATE(0, 1);
  auto ack = GENERATE(all_acks());
  const std::string &name = std::get<2>(ack);

  Decoded result = decode_checked(receiver(side), u8(std::get<1>(ack)) + hex("02 00 00"));

  INFO(role(side) << " decodes " << name);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ name + "_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 PUBACK, PUBREC, PUBREL, PUBCOMP: the server decodes an acknowledgement before it sends CONNACK",
    "[v311][acks][decoder]") {
  Factory connecting = [] { return server_after(connect_v311()); };
  auto ack = GENERATE(all_acks());
  const std::string &name = std::get<2>(ack);

  Decoded result = decode_checked(connecting, u8(std::get<1>(ack)) + hex("02 00 07"));

  INFO(name);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ name + "_begin", name + "_end packet_identifier=7 reason_code=0x00" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

/**
 * ENCODER
 */

TEST_CASE("v3.1.1 PUBACK, PUBREC, PUBREL, PUBCOMP: the server and the client encode each acknowledgement "
          "[MQTT-3.6.1-1]",
    "[v311][acks][encoder]") {
  int side = GENERATE(0, 1);
  auto ack = GENERATE(all_acks());
  EndpointPtr endpoint = sender(side);

  Encoded encoded = encode(*endpoint, message_of(std::get<0>(ack), ack_of(0x0102)));

  INFO(role(side) << " encodes " << std::get<2>(ack));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == u8(std::get<1>(ack)) + hex("02 01 02"));
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 PUBACK, PUBREC, PUBREL, PUBCOMP: the encoder refuses a Reason Code", "[v311][acks][encoder]") {
  int side = GENERATE(0, 1);
  auto ack = GENERATE(all_acks());
  uint8_t reason_code = GENERATE(0x10, 0x80, 0x92);
  mqtt_ack_message message = ack_of(7);
  message.reason_code = reason_code;
  EndpointPtr endpoint = sender(side);

  Encoded encoded = encode(*endpoint, message_of(std::get<0>(ack), message));

  INFO(role(side) << " encodes " << std::get<2>(ack) << " with " << reason_hex(reason_code));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 PUBACK, PUBREC, PUBREL, PUBCOMP: the encoder refuses properties", "[v311][acks][encoder]") {
  static const mqtt_properties empty{};
  int side = GENERATE(0, 1);
  auto ack = GENERATE(all_acks());
  mqtt_ack_message message = ack_of(7);
  message.properties = &empty;
  EndpointPtr endpoint = sender(side);

  Encoded encoded = encode(*endpoint, message_of(std::get<0>(ack), message));

  INFO(role(side) << " encodes " << std::get<2>(ack));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 PUBACK, PUBREC, PUBREL, PUBCOMP: the encoder refuses Packet Identifier 0", "[v311][acks][encoder]") {
  int side = GENERATE(0, 1);
  auto ack = GENERATE(all_acks());
  EndpointPtr endpoint = sender(side);

  Encoded encoded = encode(*endpoint, message_of(std::get<0>(ack), ack_of(0)));

  INFO(role(side) << " encodes " << std::get<2>(ack));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 PUBACK: a QoS 1 exchange passes between client and server", "[v311][acks][encoder][decoder]") {
  Pair pair = connected_pair(4);
  mqtt_publish_message publish{};
  publish.qos = 1;
  publish.topic_name = utf8("t");
  publish.packet_identifier = 9;
  publish.payload = payload_of("m");

  Decoded published = send(*pair.client, *pair.server, message_of(publish));
  Decoded acknowledged = send(*pair.server, *pair.client, message_of(MQTT_PACKET_TYPE_PUBACK, ack_of(9)));

  REQUIRE(published.result == MQTT_RESULT_DONE);
  REQUIRE(published.events.back() == "publish_end dup=0 qos=1 retain=0 packet_identifier=9");
  REQUIRE(acknowledged.result == MQTT_RESULT_DONE);
  REQUIRE(acknowledged.events == Events{ "puback_begin", "puback_end packet_identifier=9 reason_code=0x00" });
}

TEST_CASE("v3.1.1 PUBREC, PUBREL, PUBCOMP: a QoS 2 exchange passes between server and client",
    "[v311][acks][encoder][decoder]") {
  Pair pair = connected_pair(4);
  mqtt_publish_message publish{};
  publish.qos = 2;
  publish.topic_name = utf8("t");
  publish.packet_identifier = 65535;
  publish.payload = payload_of("m");

  Decoded published = send(*pair.server, *pair.client, message_of(publish));
  Decoded received = send(*pair.client, *pair.server, message_of(MQTT_PACKET_TYPE_PUBREC, ack_of(65535)));
  Decoded released = send(*pair.server, *pair.client, message_of(MQTT_PACKET_TYPE_PUBREL, ack_of(65535)));
  Decoded completed = send(*pair.client, *pair.server, message_of(MQTT_PACKET_TYPE_PUBCOMP, ack_of(65535)));

  REQUIRE(published.result == MQTT_RESULT_DONE);
  REQUIRE(published.events.back() == "publish_end dup=0 qos=2 retain=0 packet_identifier=65535");
  REQUIRE(received.events == Events{ "pubrec_begin", "pubrec_end packet_identifier=65535 reason_code=0x00" });
  REQUIRE(released.events == Events{ "pubrel_begin", "pubrel_end packet_identifier=65535 reason_code=0x00" });
  REQUIRE(completed.events == Events{ "pubcomp_begin", "pubcomp_end packet_identifier=65535 reason_code=0x00" });
  REQUIRE(completed.result == MQTT_RESULT_DONE);
}
