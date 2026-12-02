#include "../../_support/harness.h"

#include <catch_amalgamated.hpp>

using Events = std::vector<std::string>;

namespace {

const Factory a_new_server = [] {
  return new_server();
};

const std::string MINIMAL_END = "connect_end protocol_version=4 clean_start=1 will=0 will_qos=0 will_retain=0 "
                                "username=0 password=0 keep_alive=60";

/* User Name, Password, Will Retain, Will QoS 1, Will Flag, and Clean Session. */
const uint8_t ALL_FLAGS = 0xEE;

const Bytes FULL_CONNECT =
    connect_v311(ALL_FLAGS, str("client") + str("will/topic") + bin(raw("bye")) + str("user") + bin(raw("pass")));

/* A CONNECT up to the end of the Connect Flags, for tests that change what follows. */
Bytes connect_head(uint8_t flags) {
  return str("MQTT") + u8(4) + u8(flags);
}

mqtt_connect_return_code return_code_for(int reason_code) {
  return mqtt_reason_code_to_connect_return_code(static_cast<mqtt_reason_code>(reason_code));
}

} // namespace

/**
 * DECODER
 */

TEST_CASE("v3.1.1 CONNECT: the server decodes a minimal CONNECT [MQTT-3.1.3-3]", "[v311][connect][decoder]") {
  Bytes bytes = hex("10 12 00 04 4d 51 54 54 04 02 00 3c 00 06 63 6c 69 65 6e 74");

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 20);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"client\"", MINIMAL_END });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v3.1.1 CONNECT: the server sets the protocol version from the CONNECT", "[v311][connect][decoder]") {
  EndpointPtr server = new_server();

  Decoded result = decode(*server, connect_v311());

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(server->codec.protocol_version == 4);
}

TEST_CASE("v3.1.1 CONNECT: the server decodes every field in order [MQTT-3.1.3-1] [MQTT-3.1.2-9] [MQTT-3.1.2-19] "
          "[MQTT-3.1.2-21]",
    "[v311][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, FULL_CONNECT);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == FULL_CONNECT.size());
  REQUIRE(result.events == Events{ "connect_begin",
                               "client_identifier=\"client\"",
                               "will_topic=\"will/topic\"",
                               "will_payload=\"bye\"",
                               "username=\"user\"",
                               "password=\"pass\"",
                               "connect_end protocol_version=4 clean_start=1 will=1 will_qos=1 will_retain=1 "
                               "username=1 password=1 keep_alive=60" });
}

TEST_CASE("v3.1.1 CONNECT: the server reads no Property Length", "[v311][connect][decoder]") {
  /* An MQTT 5.0 style Property Length of 0 reads as a zero-length Client Identifier, so 2 bytes are left over. */
  Bytes bytes = packet(0x10, connect_head(0x02) + u16(60) + hex("00") + str("c"));

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"\"" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNECT: the server decodes the Keep Alive as a big-endian Two Byte Integer", "[v311][connect][decoder]") {
  auto row = GENERATE(table<uint16_t, const char *>({ { 0x1234, "4660" }, { 0, "0" }, { 0xFFFF, "65535" } }));
  Bytes bytes = packet(0x10, connect_head(0x02) + u16(std::get<0>(row)) + str("c"));

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == std::string("connect_end protocol_version=4 clean_start=1 will=0 will_qos=0 "
                                              "will_retain=0 username=0 password=0 keep_alive=") +
                                      std::get<1>(row));
}

TEST_CASE("v3.1.1 CONNECT: the server decodes Clean Session 0", "[v311][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v311(0x00));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "client_identifier=\"client\"",
                               "connect_end protocol_version=4 clean_start=0 will=0 will_qos=0 will_retain=0 "
                               "username=0 password=0 keep_alive=60" });
}

TEST_CASE("v3.1.1 CONNECT: the server accepts a zero-length Client Identifier with Clean Session 1", "[v311][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v311(0x02, str("")));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"\"", MINIMAL_END });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v3.1.1 CONNECT: the server rejects a zero-length Client Identifier with Clean Session 0 as Client "
          "Identifier not valid [MQTT-3.1.3-8]",
    "[v311][connect][decoder]") {
  /* The server checks the whole CONNECT first [MQTT-3.1.4-1], so the error is at the last byte of the packet. */
  Decoded result = decode_checked(a_new_server, connect_v311(0x80, str("") + str("user")));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_CLIENT_IDENTIFIER_NOT_VALID);
  REQUIRE(result.consumed == 19);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"\"", "username=\"user\"" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(return_code_for(result.reason_code) == MQTT_CONNECT_RETURN_CODE_IDENTIFIER_REJECTED);
}

TEST_CASE("v3.1.1 CONNECT: the server accepts a Client Identifier of 1 to 23 alphanumeric bytes [MQTT-3.1.3-5]",
    "[v311][connect][decoder]") {
  std::string client_identifier = GENERATE("a", "Z", "0123456789", "abcdefghijKLMNOPQRST012");

  Decoded result = decode_checked(a_new_server, connect_v311(0x02, str(client_identifier)));

  INFO("client identifier " << client_identifier);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"" + client_identifier + "\"", MINIMAL_END });
}

TEST_CASE("v3.1.1 CONNECT: the server accepts a longer Client Identifier with other characters", "[v311][connect][decoder]") {
  std::string client_identifier = GENERATE("abcdefghijklmnopqrstuvwxyz0123456789", "a-b_c/d e", "$client");

  Decoded result = decode_checked(a_new_server, connect_v311(0x02, str(client_identifier)));

  INFO("client identifier " << client_identifier);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"" + client_identifier + "\"", MINIMAL_END });
}

TEST_CASE(
    "v3.1.1 CONNECT: the server keeps a byte order mark in the Client Identifier [MQTT-1.5.3-3]", "[v311][connect][decoder]") {
  Bytes client_identifier = u16(4) + hex("ef bb bf") + raw("c");

  Decoded result = decode_checked(a_new_server, connect_v311(0x02, client_identifier));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"\\xef\\xbb\\xbfc\"", MINIMAL_END });
}

TEST_CASE("v3.1.1 CONNECT: the server decodes a User Name and Password of zero length", "[v311][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v311(0xC2, str("c") + str("") + bin({})));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "client_identifier=\"c\"",
                               "username=\"\"",
                               "password=\"\"",
                               "connect_end protocol_version=4 clean_start=1 will=0 will_qos=0 will_retain=0 "
                               "username=1 password=1 keep_alive=60" });
}

TEST_CASE("v3.1.1 CONNECT: the server decodes a User Name without a Password [MQTT-3.1.2-19] [MQTT-3.1.2-20]",
    "[v311][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v311(0x82, str("c") + str("user")));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "client_identifier=\"c\"",
                               "username=\"user\"",
                               "connect_end protocol_version=4 clean_start=1 will=0 will_qos=0 will_retain=0 "
                               "username=1 password=0 keep_alive=60" });
}

TEST_CASE("v3.1.1 CONNECT: the server decodes a Password as binary data", "[v311][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v311(0xC2, str("c") + str("u") + bin(hex("00 ff c0"))));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "client_identifier=\"c\"",
                               "username=\"u\"",
                               "password=\"\\x00\\xff\\xc0\"",
                               "connect_end protocol_version=4 clean_start=1 will=0 will_qos=0 will_retain=0 "
                               "username=1 password=1 keep_alive=60" });
}

TEST_CASE("v3.1.1 CONNECT: the server decodes Will QoS 0, 1, and 2, and Will Retain [MQTT-3.1.2-9] [MQTT-3.1.2-14]",
    "[v311][connect][decoder]") {
  auto row = GENERATE(table<uint8_t, const char *>({ { 0x06, "will_qos=0 will_retain=0" },
      { 0x0E, "will_qos=1 will_retain=0" },
      { 0x16, "will_qos=2 will_retain=0" },
      { 0x26, "will_qos=0 will_retain=1" },
      { 0x36, "will_qos=2 will_retain=1" } }));
  Bytes payload = str("c") + str("w") + bin(hex("00 ff 01"));

  Decoded result = decode_checked(a_new_server, connect_v311(std::get<0>(row), payload));

  INFO("connect flags " << int(std::get<0>(row)));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "client_identifier=\"c\"",
                               "will_topic=\"w\"",
                               "will_payload=\"\\x00\\xff\\x01\"",
                               std::string("connect_end protocol_version=4 clean_start=1 will=1 ") + std::get<1>(row) +
                                   " username=0 password=0 keep_alive=60" });
}

TEST_CASE("v3.1.1 CONNECT: the server rejects a packet other than CONNECT as the first packet [MQTT-3.1.0-1]",
    "[v311][connect][decoder]") {
  std::string first = GENERATE("c0 00",
      "30 03 00 01 61",
      "82 06 00 01 00 01 61 00",
      "a2 05 00 01 00 01 61",
      "40 02 00 01",
      "62 02 00 01",
      "20 02 00 00",
      "e0 00");

  Decoded result = decode_checked(a_new_server, hex(first));

  INFO("first packet " << first);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "v3.1.1 CONNECT: the server rejects a second CONNECT before it sends CONNACK [MQTT-3.1.0-2]", "[v311][connect][decoder]") {
  Factory after_connect = [] {
    return server_after(connect_v311());
  };

  Decoded result = decode_checked(after_connect, connect_v311());

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "v3.1.1 CONNECT: the server rejects a second CONNECT after the connection is up [MQTT-3.1.0-2]", "[v311][connect][decoder]") {
  Factory connected = [] {
    return connected_server(4);
  };

  Decoded result = decode_checked(connected, connect_v311());

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNECT: the client rejects a CONNECT from the server", "[v311][connect][decoder]") {
  Factory client = GENERATE(Factory([] {
    return client_after(connect_message(4));
  }),
      Factory([] {
        return connected_client(4);
      }));

  Decoded result = decode_checked(client, connect_v311());

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
}

TEST_CASE("v3.1.1 CONNECT: the server rejects set fixed header flags [MQTT-2.2.2-1] [MQTT-2.2.2-2]", "[v311][connect][decoder]") {
  uint8_t first_byte = GENERATE(0x11, 0x12, 0x14, 0x18, 0x1F);
  Bytes bytes = connect_v311();
  bytes[0] = first_byte;

  Decoded result = decode_checked(a_new_server, bytes);

  INFO("first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
}

TEST_CASE("v3.1.1 CONNECT: the server rejects a Protocol Name other than MQTT [MQTT-3.1.2-1]", "[v311][connect][decoder]") {
  Bytes name = GENERATE(str("MQTX"), str("mqtt"), str("MQT"), str("MQTTT"), str(""));
  Bytes bytes = packet(0x10, name + u8(4) + u8(0x02) + u16(60) + str("c"));

  Decoded result = decode_checked(a_new_server, bytes);

  INFO("protocol name " << to_hex(name));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION);
  REQUIRE(result.events == Events{ "connect_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNECT: the server rejects the MQTT 3.1 Protocol Name MQIsdp [MQTT-3.1.2-1]", "[v311][connect][decoder]") {
  Bytes bytes = packet(0x10, str("MQIsdp") + u8(3) + u8(0x02) + u16(60) + str("c"));

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION);
  REQUIRE(result.events == Events{ "connect_begin" });
}

TEST_CASE("v3.1.1 CONNECT: the server rejects an unsupported Protocol Level, which maps to return code 0x01 "
          "[MQTT-3.1.2-2]",
    "[v311][connect][decoder]") {
  uint8_t level = GENERATE(0, 1, 2, 3, 6, 0x84, 0xFF);
  Bytes bytes = packet(0x10, str("MQTT") + u8(level) + u8(0x02) + u16(60) + str("c"));

  Decoded result = decode_checked(a_new_server, bytes);

  INFO("protocol level " << int(level));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION);
  REQUIRE(result.consumed == 8);
  REQUIRE(result.events == Events{ "connect_begin" });
  REQUIRE(return_code_for(result.reason_code) == MQTT_CONNECT_RETURN_CODE_UNACCEPTABLE_PROTOCOL_VERSION);
}

TEST_CASE("v3.1.1 CONNECT: the server rejects a set reserved flag and closes the connection [MQTT-3.1.2-3] "
          "[MQTT-3.1.4-1]",
    "[v311][connect][decoder]") {
  uint8_t flags = GENERATE(0x01, 0x03);

  Decoded result = decode_checked(a_new_server, connect_v311(flags));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 9);
  REQUIRE(result.events == Events{ "connect_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNECT: the server rejects Will QoS 3 [MQTT-3.1.2-14]", "[v311][connect][decoder]") {
  uint8_t flags = GENERATE(0x1E, 0x3E);

  Decoded result = decode_checked(a_new_server, connect_v311(flags, str("c") + str("w") + bin(raw("x"))));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 9);
  REQUIRE(result.events == Events{ "connect_begin" });
}

TEST_CASE("v3.1.1 CONNECT: the server rejects a Will QoS without the Will Flag [MQTT-3.1.2-11] [MQTT-3.1.2-13]",
    "[v311][connect][decoder]") {
  uint8_t flags = GENERATE(0x0A, 0x12, 0x1A);

  Decoded result = decode_checked(a_new_server, connect_v311(flags));

  INFO("connect flags " << int(flags));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 9);
  REQUIRE(result.events == Events{ "connect_begin" });
}

TEST_CASE("v3.1.1 CONNECT: the server rejects Will Retain without the Will Flag [MQTT-3.1.2-11] [MQTT-3.1.2-15]",
    "[v311][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v311(0x22));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 9);
  REQUIRE(result.events == Events{ "connect_begin" });
}

TEST_CASE(
    "v3.1.1 CONNECT: the server rejects a Password Flag without the User Name Flag [MQTT-3.1.2-22]", "[v311][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v311(0x42, str("c") + bin(raw("secret"))));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 9);
  REQUIRE(result.events == Events{ "connect_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNECT: the server rejects a Will Flag without the Will fields [MQTT-3.1.2-9]", "[v311][connect][decoder]") {
  auto row = GENERATE(table<Bytes, Events>({
      { str("c"), Events{ "connect_begin", "client_identifier=\"c\"" } },
      { str("c") + str("w"), Events{ "connect_begin", "client_identifier=\"c\"", "will_topic=\"w\"" } },
  }));

  Decoded result = decode_checked(a_new_server, connect_v311(0x06, std::get<0>(row)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == std::get<1>(row));
}

TEST_CASE("v3.1.1 CONNECT: the server rejects Will fields without the Will Flag [MQTT-3.1.2-11]", "[v311][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v311(0x02, str("c") + str("w") + bin(raw("x"))));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"c\"" });
}

TEST_CASE("v3.1.1 CONNECT: the server rejects a User Name Flag without a User Name [MQTT-3.1.2-19]", "[v311][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v311(0x82, str("c")));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"c\"" });
}

TEST_CASE(
    "v3.1.1 CONNECT: the server rejects a User Name without the User Name Flag [MQTT-3.1.2-18]", "[v311][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v311(0x02, str("c") + str("user")));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"c\"" });
}

TEST_CASE("v3.1.1 CONNECT: the server rejects a Password Flag without a Password [MQTT-3.1.2-21]", "[v311][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v311(0xC2, str("c") + str("user")));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"c\"", "username=\"user\"" });
}

TEST_CASE("v3.1.1 CONNECT: the server rejects a Password without the Password Flag [MQTT-3.1.2-20]", "[v311][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v311(0x82, str("c") + str("user") + bin(raw("p"))));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"c\"", "username=\"user\"" });
}

TEST_CASE("v3.1.1 CONNECT: the server rejects a CONNECT with no Client Identifier [MQTT-3.1.3-3]", "[v311][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, packet(0x10, connect_head(0x02) + u16(60)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin" });
}

TEST_CASE("v3.1.1 CONNECT: the server rejects ill-formed UTF-8 in the Client Identifier [MQTT-3.1.3-4] "
          "[MQTT-1.5.3-1] [MQTT-1.5.3-2]",
    "[v311][connect][decoder]") {
  Bytes client_identifier = GENERATE(hex("00 01 ff"),
      hex("00 01 80"),
      hex("00 02 c3 28"),
      hex("00 03 ed a0 80"),
      hex("00 01 00"),
      hex("00 02 c0 80"),
      hex("00 01 c3"));

  Decoded result = decode_checked(a_new_server, connect_v311(0x02, client_identifier));

  INFO("client identifier " << to_hex(client_identifier));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNECT: the server rejects ill-formed UTF-8 in the Will Topic [MQTT-3.1.3-10]", "[v311][connect][decoder]") {
  Bytes will_topic = GENERATE(hex("00 01 fe"), hex("00 03 ed bf bf"), hex("00 02 61 00"));

  Decoded result = decode_checked(a_new_server, connect_v311(0x06, str("c") + will_topic + bin(raw("x"))));

  INFO("will topic " << to_hex(will_topic));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"c\"" });
}

TEST_CASE("v3.1.1 CONNECT: the server rejects ill-formed UTF-8 in the User Name [MQTT-3.1.3-11]", "[v311][connect][decoder]") {
  Bytes username = GENERATE(hex("00 02 e2 82"), hex("00 01 00"), hex("00 04 f4 90 80 80"));

  Decoded result = decode_checked(a_new_server, connect_v311(0x82, str("c") + username));

  INFO("user name " << to_hex(username));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"c\"" });
}

TEST_CASE("v3.1.1 CONNECT: the server rejects a wildcard in the Will Topic [MQTT-4.7.1-1]", "[v311][connect][decoder]") {
  /* The Will Topic starts at byte 17. The table gives the offset of the wildcard. */
  auto row = GENERATE(table<std::string, size_t>({ { "a/+", 19 }, { "#", 17 }, { "a/#", 19 }, { "+", 17 } }));

  Decoded result = decode_checked(a_new_server, connect_v311(0x06, str("c") + str(std::get<0>(row)) + bin(raw("x"))));

  INFO("will topic " << std::get<0>(row));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == std::get<1>(row));
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"c\"" });
}

TEST_CASE("v3.1.1 CONNECT: the server rejects an empty Will Topic [MQTT-4.7.3-1]", "[v311][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v311(0x06, str("c") + str("") + bin(raw("x"))));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 16);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"c\"" });
}

TEST_CASE("v3.1.1 CONNECT: the server rejects a Remaining Length shorter than the fields", "[v311][connect][decoder]") {
  Bytes bytes = connect_v311();
  bytes[1] = static_cast<uint8_t>(bytes[1] - 1);
  bytes.pop_back();

  Decoded result = decode_checked(a_new_server, bytes + hex("c0 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin" });
}

TEST_CASE("v3.1.1 CONNECT: the server rejects a Remaining Length longer than the fields", "[v311][connect][decoder]") {
  Bytes bytes = packet(0x10, connect_head(0x02) + u16(60) + str("c") + hex("00"));

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"c\"" });
}

TEST_CASE("v3.1.1 CONNECT: the server rejects a CONNECT larger than its maximum packet size", "[v311][connect][decoder]") {
  Factory small_server = [] {
    return new_server([](mqtt_codec_settings &s) {
      s.maximum_packet_size = 19;
    });
  };

  Decoded result = decode_checked(small_server, connect_v311());

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(result.consumed == 1);
  REQUIRE(result.events.empty());
}

TEST_CASE("v3.1.1 CONNECT: the server accepts a CONNECT equal to its maximum packet size", "[v311][connect][decoder]") {
  Factory small_server = [] {
    return new_server([](mqtt_codec_settings &s) {
      s.maximum_packet_size = 20;
    });
  };

  Decoded result = decode_checked(small_server, connect_v311());

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin", "client_identifier=\"client\"", MINIMAL_END });
}

TEST_CASE(
    "v3.1.1 CONNECT: the server accepts packets that follow the CONNECT before it sends CONNACK", "[v311][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v311() + hex("32 05 00 01 61 00 07") + hex("c0 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "client_identifier=\"client\"",
                               MINIMAL_END,
                               "publish_begin",
                               "topic_name=\"a\"",
                               "payload=\"\"",
                               "publish_end dup=0 qos=1 retain=0 packet_identifier=7",
                               "pingreq" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

/**
 * ENCODER
 */

TEST_CASE("v3.1.1 CONNECT: the client encodes a minimal CONNECT", "[v311][connect][encoder]") {
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect_message(4)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("10 12 00 04 4d 51 54 54 04 02 00 3c 00 06 63 6c 69 65 6e 74"));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
  REQUIRE(client->codec.protocol_version == 4);
}

TEST_CASE("v3.1.1 CONNECT: the client encodes every field in order [MQTT-3.1.3-1] [MQTT-3.1.2-9] [MQTT-3.1.2-19] "
          "[MQTT-3.1.2-21]",
    "[v311][connect][encoder]") {
  mqtt_connect_message connect = connect_message(4);
  connect.will = 1;
  connect.will_qos = 1;
  connect.will_retain = 1;
  connect.will_topic = utf8("will/topic");
  connect.will_payload = binary("bye");
  connect.username_present = 1;
  connect.username = utf8("user");
  connect.password_present = 1;
  connect.password = binary("pass");
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == FULL_CONNECT);
}

TEST_CASE("v3.1.1 CONNECT: the client encodes Will QoS 2 with Clean Session 0 [MQTT-3.1.2-14]", "[v311][connect][encoder]") {
  mqtt_connect_message connect = connect_message(4);
  connect.clean_start = 0;
  connect.will = 1;
  connect.will_qos = 2;
  connect.will_topic = utf8("w");
  Bytes will_payload = hex("00 ff");
  connect.will_payload = binary(will_payload);
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == connect_v311(0x14, str("client") + str("w") + bin(hex("00 ff"))));
}

TEST_CASE("v3.1.1 CONNECT: the client encodes the Keep Alive as a big-endian Two Byte Integer", "[v311][connect][encoder]") {
  uint16_t keep_alive = GENERATE(0, 0x1234, 0xFFFF);
  mqtt_connect_message connect = connect_message(4);
  connect.keep_alive = keep_alive;
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0x10, connect_head(0x02) + u16(keep_alive) + str("client")));
}

TEST_CASE("v3.1.1 CONNECT: the client encodes a zero-length Client Identifier with Clean Session 1 [MQTT-3.1.3-7]",
    "[v311][connect][encoder]") {
  mqtt_connect_message connect = connect_message(4);
  connect.client_identifier = utf8("");
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("10 0c 00 04 4d 51 54 54 04 02 00 3c 00 00"));
}

TEST_CASE("v3.1.1 CONNECT: the client cannot encode a zero-length Client Identifier with Clean Session 0 "
          "[MQTT-3.1.3-7]",
    "[v311][connect][encoder]") {
  mqtt_connect_message connect = connect_message(4);
  connect.clean_start = 0;
  connect.client_identifier = utf8("");
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_CLIENT_IDENTIFIER_NOT_VALID);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
}

TEST_CASE("v3.1.1 CONNECT: a server decodes what a client encodes", "[v311][connect][encoder][decoder]") {
  mqtt_connect_message connect = connect_message(4);
  connect.clean_start = 0;
  connect.keep_alive = 0;
  connect.username_present = 1;
  connect.username = utf8("u");
  connect.password_present = 1;
  connect.password = binary("p");
  EndpointPtr client = new_client();
  EndpointPtr server = new_server();

  Decoded result = send(*client, *server, message_of(connect));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "client_identifier=\"client\"",
                               "username=\"u\"",
                               "password=\"p\"",
                               "connect_end protocol_version=4 clean_start=0 will=0 will_qos=0 will_retain=0 "
                               "username=1 password=1 keep_alive=0" });
  REQUIRE(server->codec.protocol_version == 4);
}

TEST_CASE("v3.1.1 CONNECT: the client asks for the size before it writes anything", "[v311][connect][encoder]") {
  EndpointPtr client = new_client();
  mqtt_message message = message_of(connect_message(4));
  mqtt_byte small[19];
  size_t length = 0;

  mqtt_result result = mqtt_codec_encode(&client->codec, &message, small, sizeof(small), &length);

  REQUIRE(result == MQTT_RESULT_BUFFER_TOO_SMALL);
  REQUIRE(length == 20);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
}

TEST_CASE("v3.1.1 CONNECT: the server cannot encode a CONNECT", "[v311][connect][encoder]") {
  EndpointPtr server = new_server();

  Encoded encoded = encode(*server, message_of(connect_message(4)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
}

TEST_CASE("v3.1.1 CONNECT: the client cannot encode a second CONNECT [MQTT-3.1.0-2]", "[v311][connect][encoder]") {
  EndpointPtr client = client_after(connect_message(4));

  Encoded encoded = encode(*client, message_of(connect_message(4)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v3.1.1 CONNECT: the client cannot encode a second CONNECT after the connection is up [MQTT-3.1.0-2]",
    "[v311][connect][encoder]") {
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(connect_message(4)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 CONNECT: the client cannot encode another packet before CONNECT [MQTT-3.1.0-1]", "[v311][connect][encoder]") {
  mqtt_publish_message publish{};
  publish.topic_name = utf8("a");
  mqtt_message message = GENERATE_COPY(
      message_of(MQTT_PACKET_TYPE_PINGREQ), message_of(publish), message_of(MQTT_PACKET_TYPE_DISCONNECT, mqtt_reason_message{}));
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message);

  INFO("packet type " << message.type);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
}

TEST_CASE("v3.1.1 CONNECT: the client can encode other packets before CONNACK", "[v311][connect][encoder]") {
  EndpointPtr client = client_after(connect_message(4));

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_PINGREQ));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("c0 00"));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v3.1.1 CONNECT: the client cannot encode an unsupported protocol version", "[v311][connect][encoder]") {
  uint8_t version = GENERATE(0, 3, 6);
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect_message(version)));

  INFO("protocol version " << int(version));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION);
}

TEST_CASE("v3.1.1 CONNECT: the client cannot encode CONNECT properties or Will properties", "[v311][connect][encoder]") {
  static const mqtt_properties empty{};
  mqtt_connect_message connect = connect_message(4);
  int field = GENERATE(0, 1);
  if (field == 0) {
    connect.properties = &empty;
  } else {
    connect.will = 1;
    connect.will_topic = utf8("w");
    connect.will_properties = &empty;
  }
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  INFO("field " << field);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
}

TEST_CASE("v3.1.1 CONNECT: the client cannot encode a Password without a User Name [MQTT-3.1.2-22]", "[v311][connect][encoder]") {
  mqtt_connect_message connect = connect_message(4);
  connect.password_present = 1;
  connect.password = binary("secret");
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
}

TEST_CASE("v3.1.1 CONNECT: the client cannot encode Will QoS 3 [MQTT-3.1.2-14]", "[v311][connect][encoder]") {
  mqtt_connect_message connect = connect_message(4);
  connect.will = 1;
  connect.will_qos = 3;
  connect.will_topic = utf8("w");
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v3.1.1 CONNECT: the client cannot encode Will QoS or Will Retain without a Will [MQTT-3.1.2-11] "
          "[MQTT-3.1.2-13] [MQTT-3.1.2-15]",
    "[v311][connect][encoder]") {
  mqtt_connect_message connect = connect_message(4);
  int field = GENERATE(0, 1);
  if (field == 0) {
    connect.will_qos = 1;
  } else {
    connect.will_retain = 1;
  }
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  INFO("field " << field);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v3.1.1 CONNECT: the client cannot encode a Will Topic with a wildcard or no characters [MQTT-4.7.1-1] "
          "[MQTT-4.7.3-1]",
    "[v311][connect][encoder]") {
  const char *topic = GENERATE("a/+", "#", "a#", "");
  mqtt_connect_message connect = connect_message(4);
  connect.will = 1;
  connect.will_topic = utf8(topic);
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  INFO("will topic " << topic);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 CONNECT: the client cannot encode ill-formed UTF-8 [MQTT-3.1.3-4] [MQTT-3.1.3-10] [MQTT-3.1.3-11] "
          "[MQTT-1.5.3-1] [MQTT-1.5.3-2]",
    "[v311][connect][encoder]") {
  static const Bytes null_character = hex("63 00 64");
  static const Bytes surrogate = hex("ed a0 80");
  const Bytes &text = GENERATE(std::cref(null_character), std::cref(surrogate));
  mqtt_utf8_string bad{ static_cast<mqtt_int2>(text.size()), text.data() };
  int field = GENERATE(0, 1, 2);
  mqtt_connect_message connect = connect_message(4);
  if (field == 0) {
    connect.client_identifier = bad;
  } else if (field == 1) {
    connect.will = 1;
    connect.will_topic = bad;
  } else {
    connect.username_present = 1;
    connect.username = bad;
  }
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  INFO("field " << field << " text " << to_hex(text));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

/**
 * ANSWERING A REJECTED CONNECT
 */

TEST_CASE("v3.1.1 CONNECT: the server answers an unsupported Protocol Level with CONNACK return code 0x01 "
          "[MQTT-3.1.2-2]",
    "[v311][connect][encoder]") {
  EndpointPtr server = new_server();
  Decoded rejected = decode(*server, packet(0x10, str("MQTT") + u8(3) + u8(0x02) + u16(60) + str("c")));
  mqtt_connack_message connack = connack_message();
  connack.reason_code = return_code_for(rejected.reason_code);

  Encoded encoded = encode(*server, message_of(connack));

  REQUIRE(rejected.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("20 02 00 01"));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNECT: the server answers a zero-length Client Identifier with Clean Session 0 with CONNACK "
          "return code 0x02 [MQTT-3.1.3-8]",
    "[v311][connect][encoder]") {
  EndpointPtr server = new_server();
  Decoded rejected = decode(*server, connect_v311(0x00, str("")));
  mqtt_connack_message connack = connack_message();
  connack.reason_code = return_code_for(rejected.reason_code);

  Encoded encoded = encode(*server, message_of(connack));

  REQUIRE(rejected.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("20 02 00 02"));
}

TEST_CASE("v3.1.1 CONNECT: the server cannot send a DISCONNECT after an error", "[v311][connect][encoder]") {
  EndpointPtr server = connected_server(4);
  Decoded rejected = decode(*server, hex("32 07 00 01 74 00 00 00 78"));

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_DISCONNECT, mqtt_reason_message{ 0x00, nullptr }));

  REQUIRE(rejected.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

/**
 * ERROR REPLY
 */

namespace {

/* A new server that decoded bytes that must fail. */
EndpointPtr server_failing(const Bytes &bytes, const Configure &configure = {}) {
  EndpointPtr server = new_server(configure);
  Decoded decoded = decode(*server, bytes);
  INFO("setup: decode " << decoded);
  REQUIRE(decoded.result == MQTT_RESULT_ERROR);
  return server;
}

/* Builds the reply with mqtt_codec_error_reply, then encodes it. */
Encoded encode_error_reply(Endpoint &endpoint) {
  mqtt_message reply{};
  INFO("setup: mqtt_codec_error_reply returns 1");
  REQUIRE(mqtt_codec_error_reply(&endpoint.codec, &reply) == 1);
  return encode(endpoint, reply);
}

} // namespace

TEST_CASE("v3.1.1 CONNECT: the server has no error reply for a packet that breaks the CONNECT rules [MQTT-3.1.4-1] "
          "[MQTT-3.1.0-1]",
    "[v311][connect][encoder]") {
  Bytes bytes = GENERATE(connect_v311(0x03), connect_v311(0x1E, str("c") + str("w") + bin(raw("x"))), hex("c0 00"));
  EndpointPtr server = server_failing(bytes);
  mqtt_message reply{};

  int has_reply = mqtt_codec_error_reply(&server->codec, &reply);

  INFO("bytes " << to_hex(bytes));
  REQUIRE(has_reply == 0);
}

TEST_CASE("v3.1.1 CONNECT: the error reply to an unsupported Protocol Level is return code 0x01 [MQTT-3.1.2-2]",
    "[v311][connect][encoder]") {
  EndpointPtr server = server_failing(packet(0x10, str("MQTT") + u8(3) + u8(0x02) + u16(60) + str("c")));

  Encoded reply = encode_error_reply(*server);

  REQUIRE(reply.result == MQTT_RESULT_DONE);
  REQUIRE(reply.bytes == hex("20 02 00 01"));
}

TEST_CASE("v3.1.1 CONNECT: the error reply to a zero-length Client Identifier with Clean Session 0 is return code 0x02 "
          "[MQTT-3.1.3-9]",
    "[v311][connect][encoder]") {
  EndpointPtr server = server_failing(connect_v311(0x00, str("")));

  Encoded reply = encode_error_reply(*server);

  REQUIRE(reply.result == MQTT_RESULT_DONE);
  REQUIRE(reply.bytes == hex("20 02 00 02"));
}

TEST_CASE("v3.1.1 CONNECT: the error reply to a callback error is a CONNACK with the matching return code",
    "[v311][connect][encoder]") {
  auto row = GENERATE(table<int, std::string>({ { 0x86, "20 02 00 04" },
      { 0x87, "20 02 00 05" },
      { 0x88, "20 02 00 03" },
      { 0x89, "20 02 00 03" },
      { 0x8A, "20 02 00 05" },
      { 0x8C, "20 02 00 04" } }));
  EndpointPtr failing = new_server();
  failing->recorder.fail_on = "username";
  failing->recorder.fail_reason_code = std::get<0>(row);
  Decoded decoded = decode(*failing, connect_v311(0x82, str("client") + str("user")));

  Encoded reply = encode_error_reply(*failing);

  INFO("Reason Code " << reason_hex(std::get<0>(row)));
  REQUIRE(decoded.result == MQTT_RESULT_ERROR);
  REQUIRE(reply.result == MQTT_RESULT_DONE);
  REQUIRE(reply.bytes == hex(std::get<1>(row)));
}

TEST_CASE("v3.1.1 CONNECT: the server has no error reply for a callback error with no return code [MQTT-3.2.2-6]",
    "[v311][connect][encoder]") {
  /* 0 means the callback returns MQTT_RESULT_ERROR without mqtt_codec_fail, which is Reason Code 0x83. */
  int reason_code = GENERATE(0, 0x80, 0x81, 0x82, 0x97);
  EndpointPtr server = new_server();
  server->recorder.fail_on = "username";
  server->recorder.fail_reason_code = reason_code;
  Decoded decoded = decode(*server, connect_v311(0x82, str("client") + str("user")));
  mqtt_message reply{};

  int has_reply = mqtt_codec_error_reply(&server->codec, &reply);

  INFO("Reason Code " << reason_hex(reason_code));
  REQUIRE(decoded.result == MQTT_RESULT_ERROR);
  REQUIRE(has_reply == 0);
}

TEST_CASE("v3.1.1 CONNECT: the server has no error reply for a zero-length Client Identifier in a CONNECT that is "
          "malformed later [MQTT-3.1.4-1]",
    "[v311][connect][encoder]") {
  /* Clean Session 0 and the Will Flag set, but the Will fields are missing. */
  EndpointPtr server = server_failing(connect_v311(0x04, str("")));
  mqtt_message reply{};

  int has_reply = mqtt_codec_error_reply(&server->codec, &reply);

  REQUIRE(server->codec.decoder.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(has_reply == 0);
}
