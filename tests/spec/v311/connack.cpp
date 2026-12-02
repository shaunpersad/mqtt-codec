#include "../../_support/harness.h"

#include <catch_amalgamated.hpp>

using Events = std::vector<std::string>;

namespace {

/* A client that sent a CONNECT with Clean Session 1 and waits for CONNACK. */
const Factory a_connecting_client = [] {
  return client_after(connect_message(4));
};

/* A client that sent a CONNECT with Clean Session 0 and waits for CONNACK. */
const Factory a_resuming_client = [] {
  mqtt_connect_message connect = connect_message(4);
  connect.clean_start = 0;
  return client_after(connect);
};

mqtt_connack_message connack_with(uint8_t session_present, uint8_t return_code) {
  mqtt_connack_message connack = connack_message();
  connack.session_present = session_present;
  connack.reason_code = return_code;
  return connack;
}

std::string connack_end(int session_present, const std::string &return_code) {
  return "connack_end session_present=" + std::to_string(session_present) + " reason_code=" + return_code;
}

} // namespace

/**
 * DECODER
 */

TEST_CASE("v3.1.1 CONNACK: the client decodes a CONNACK that accepts the connection [MQTT-3.2.0-1]", "[v311][connack][decoder]") {
  Decoded result = decode_checked(a_connecting_client, hex("20 02 00 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 4);
  REQUIRE(result.events == Events{ "connack_begin", connack_end(0, "0x00") });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 CONNACK: the client decodes Session Present 1", "[v311][connack][decoder]") {
  Decoded result = decode_checked(a_resuming_client, hex("20 02 01 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connack_begin", connack_end(1, "0x00") });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 CONNACK: the client rejects Session Present 1 after Clean Session 1 [MQTT-3.2.2-1] [MQTT-4.8.0-1]",
    "[v311][connack][decoder]") {
  Decoded result = decode_checked(a_connecting_client, hex("20 02 01 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "connack_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "v3.1.1 CONNACK: the client closes the connection after a refusing return code [MQTT-3.2.2-5]", "[v311][connack][decoder]") {
  auto row = GENERATE(
      table<uint8_t, const char *>({ { 0x01, "0x01" }, { 0x02, "0x02" }, { 0x03, "0x03" }, { 0x04, "0x04" }, { 0x05, "0x05" } }));

  Decoded result = decode_checked(a_connecting_client, hex("20 02 00") + u8(std::get<0>(row)));

  INFO("return code " << std::get<1>(row));
  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 4);
  REQUIRE(result.events == Events{ "connack_begin", connack_end(0, std::get<1>(row)) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNACK: the client ignores the bytes after a refusing CONNACK [MQTT-3.2.2-5]", "[v311][connack][decoder]") {
  Decoded result = decode_checked(a_connecting_client, hex("20 02 00 05 30 03 00 01 61"));

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 4);
  REQUIRE(result.events == Events{ "connack_begin", connack_end(0, "0x05") });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "v3.1.1 CONNACK: the client cannot encode after a refusing CONNACK [MQTT-3.2.2-5]", "[v311][connack][decoder][encoder]") {
  EndpointPtr client = client_after(connect_message(4));
  Decoded refused = decode(*client, hex("20 02 00 02"));

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_PINGREQ));

  REQUIRE(refused.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNACK: the client rejects a reserved return code", "[v311][connack][decoder]") {
  uint8_t return_code = GENERATE(0x06, 0x07, 0x10, 0x7F, 0x80, 0x84, 0x85, 0x86, 0x87, 0x88, 0xFF);

  Decoded result = decode_checked(a_connecting_client, hex("20 02 00") + u8(return_code));

  INFO("return code " << int(return_code));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "connack_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNACK: the client rejects Session Present 1 with a non-zero return code [MQTT-3.2.2-4]",
    "[v311][connack][decoder]") {
  uint8_t return_code = GENERATE(0x01, 0x02, 0x03, 0x04, 0x05);

  Decoded result = decode_checked(a_resuming_client, hex("20 02 01") + u8(return_code));

  INFO("return code " << int(return_code));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "connack_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNACK: the client rejects set reserved bits in the Connect Acknowledge Flags", "[v311][connack][decoder]") {
  uint8_t flags = GENERATE(0x02, 0x03, 0x04, 0x40, 0x80, 0xFE, 0xFF);

  Decoded result = decode_checked(a_connecting_client, hex("20 02") + u8(flags) + hex("00"));

  INFO("acknowledge flags " << int(flags));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "connack_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNACK: the client rejects set fixed header flags [MQTT-2.2.2-1] [MQTT-2.2.2-2]", "[v311][connack][decoder]") {
  uint8_t first_byte = GENERATE(0x21, 0x22, 0x24, 0x28, 0x2F);

  Decoded result = decode_checked(a_connecting_client, u8(first_byte) + hex("02 00 00"));

  INFO("first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNACK: the client rejects a Remaining Length other than 2", "[v311][connack][decoder]") {
  std::string bytes = GENERATE("20 00", "20 01 00", "20 03 00 00 00", "20 04 00 00 00 00");

  Decoded result = decode_checked(a_connecting_client, hex(bytes));

  INFO("bytes " << bytes);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connack_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNACK: the client rejects a second CONNACK", "[v311][connack][decoder]") {
  Factory connected = [] {
    return connected_client(4);
  };

  Decoded result = decode_checked(connected, hex("20 02 00 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNACK: the client rejects a CONNACK before it sends CONNECT", "[v311][connack][decoder]") {
  Factory fresh = [] {
    return new_client();
  };

  Decoded result = decode_checked(fresh, hex("20 02 00 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
}

TEST_CASE("v3.1.1 CONNACK: the client rejects another packet before CONNACK [MQTT-3.2.0-1]", "[v311][connack][decoder]") {
  std::string first = GENERATE("30 03 00 01 61",
      "32 05 00 01 61 00 01",
      "40 02 00 01",
      "50 02 00 01",
      "62 02 00 01",
      "70 02 00 01",
      "90 03 00 01 00",
      "b0 02 00 01",
      "d0 00");

  Decoded result = decode_checked(a_connecting_client, hex(first));

  INFO("first packet " << first);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNACK: the server rejects a CONNACK", "[v311][connack][decoder]") {
  Factory server = GENERATE(Factory([] {
    return server_after(connect_v311());
  }),
      Factory([] {
        return connected_server(4);
      }));

  Decoded result = decode_checked(server, hex("20 02 00 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

/**
 * ENCODER
 */

TEST_CASE("v3.1.1 CONNACK: the server encodes a CONNACK that accepts the connection [MQTT-3.1.4-4] [MQTT-3.2.2-1]",
    "[v311][connack][encoder]") {
  EndpointPtr server = server_after(connect_v311());

  Encoded encoded = encode(*server, message_of(connack_message()));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("20 02 00 00"));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 CONNACK: the server encodes Session Present 1 after Clean Session 0", "[v311][connack][encoder]") {
  EndpointPtr server = server_after(connect_v311(0x00));

  Encoded encoded = encode(*server, message_of(connack_with(1, 0x00)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("20 02 01 00"));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 CONNACK: the server cannot encode Session Present 1 after Clean Session 1 [MQTT-3.2.2-1]",
    "[v311][connack][encoder]") {
  EndpointPtr server = server_after(connect_v311(0x02));

  Encoded encoded = encode(*server, message_of(connack_with(1, 0x00)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v3.1.1 CONNACK: the server encodes a refusing return code and closes the connection [MQTT-3.2.2-5]",
    "[v311][connack][encoder]") {
  uint8_t return_code = GENERATE(0x01, 0x02, 0x03, 0x04, 0x05);
  EndpointPtr server = server_after(connect_v311());

  Encoded encoded = encode(*server, message_of(connack_with(0, return_code)));

  INFO("return code " << int(return_code));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("20 02 00") + u8(return_code));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNACK: the server encodes return code 0x02 to reject a Client Identifier [MQTT-3.1.3-9]",
    "[v311][connack][encoder]") {
  EndpointPtr server = server_after(connect_v311(0x02, str("not-allowed")));

  Encoded encoded = encode(*server, message_of(connack_with(0, MQTT_CONNECT_RETURN_CODE_IDENTIFIER_REJECTED)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("20 02 00 02"));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 CONNACK: the server processes nothing after a refusing CONNACK [MQTT-3.1.4-5]", "[v311][connack][encoder]") {
  EndpointPtr server = server_after(connect_v311());
  Encoded refused = encode(*server, message_of(connack_with(0, 0x05)));

  Decoded after = decode(*server, hex("c0 00"));
  Encoded more = encode(*server, message_of(MQTT_PACKET_TYPE_PINGRESP));

  REQUIRE(refused.result == MQTT_RESULT_DONE);
  REQUIRE(after.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(after.consumed == 0);
  REQUIRE(after.events.empty());
  REQUIRE(more.result == MQTT_RESULT_ERROR);
  REQUIRE(more.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 CONNACK: the server cannot encode Session Present 1 with a non-zero return code [MQTT-3.2.2-4]",
    "[v311][connack][encoder]") {
  uint8_t return_code = GENERATE(0x01, 0x02, 0x03, 0x04, 0x05);
  EndpointPtr server = server_after(connect_v311(0x00));

  Encoded encoded = encode(*server, message_of(connack_with(1, return_code)));

  INFO("return code " << int(return_code));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v3.1.1 CONNACK: the server cannot encode a reserved return code [MQTT-3.2.2-6]", "[v311][connack][encoder]") {
  uint8_t return_code = GENERATE(0x06, 0x7F, 0x80, 0x84, 0x85, 0x87, 0xFF);
  EndpointPtr server = server_after(connect_v311());

  Encoded encoded = encode(*server, message_of(connack_with(0, return_code)));

  INFO("return code " << int(return_code));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v3.1.1 CONNACK: the server cannot encode CONNACK properties", "[v311][connack][encoder]") {
  static const mqtt_properties empty{};
  mqtt_connack_message connack = connack_message();
  connack.properties = &empty;
  EndpointPtr server = server_after(connect_v311());

  Encoded encoded = encode(*server, message_of(connack));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v3.1.1 CONNACK: the client cannot encode a CONNACK", "[v311][connack][encoder]") {
  int state = GENERATE(0, 1);
  EndpointPtr client = state == 0 ? client_after(connect_message(4)) : connected_client(4);

  Encoded encoded = encode(*client, message_of(connack_message()));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE(
    "v3.1.1 CONNACK: the server cannot encode a CONNACK before it receives CONNECT [MQTT-3.2.0-1]", "[v311][connack][encoder]") {
  EndpointPtr server = new_server();

  Encoded encoded = encode(*server, message_of(connack_message()));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
}

TEST_CASE("v3.1.1 CONNACK: the server cannot encode another packet before CONNACK [MQTT-3.2.0-1]", "[v311][connack][encoder]") {
  mqtt_publish_message publish{};
  publish.topic_name = utf8("a");
  mqtt_ack_message ack{};
  ack.packet_identifier = 1;
  mqtt_message message =
      GENERATE_COPY(message_of(publish), message_of(MQTT_PACKET_TYPE_PUBACK, ack), message_of(MQTT_PACKET_TYPE_PINGRESP));
  EndpointPtr server = server_after(connect_v311());

  Encoded encoded = encode(*server, message);

  INFO("packet type " << message.type);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v3.1.1 CONNACK: the server cannot encode a second CONNACK", "[v311][connack][encoder]") {
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(connack_message()));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 CONNACK: a client decodes what a server encodes", "[v311][connack][encoder][decoder]") {
  mqtt_connect_message connect = connect_message(4);
  connect.clean_start = 0;
  EndpointPtr client = client_after(connect);
  EndpointPtr server = server_after(connect_v311(0x00));

  Decoded result = send(*server, *client, message_of(connack_with(1, 0x00)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connack_begin", connack_end(1, "0x00") });
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

/**
 * REASON CODE TO CONNECT RETURN CODE
 */

TEST_CASE("v3.1.1 CONNACK: a Reason Code converts to the Connect Return Code with the same meaning [MQTT-3.1.2-2] "
          "[MQTT-3.1.3-8]",
    "[v311][connack]") {
  auto row = GENERATE(table<mqtt_reason_code, mqtt_connect_return_code>({
      { MQTT_REASON_CODE_SUCCESS, MQTT_CONNECT_RETURN_CODE_ACCEPTED },
      { MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION, MQTT_CONNECT_RETURN_CODE_UNACCEPTABLE_PROTOCOL_VERSION },
      { MQTT_REASON_CODE_CLIENT_IDENTIFIER_NOT_VALID, MQTT_CONNECT_RETURN_CODE_IDENTIFIER_REJECTED },
      { MQTT_REASON_CODE_SERVER_UNAVAILABLE, MQTT_CONNECT_RETURN_CODE_SERVER_UNAVAILABLE },
      { MQTT_REASON_CODE_BAD_USERNAME_OR_PASSWORD, MQTT_CONNECT_RETURN_CODE_BAD_USERNAME_OR_PASSWORD },
      { MQTT_REASON_CODE_NOT_AUTHORIZED, MQTT_CONNECT_RETURN_CODE_NOT_AUTHORIZED },
      { MQTT_REASON_CODE_SERVER_BUSY, MQTT_CONNECT_RETURN_CODE_SERVER_UNAVAILABLE },
      { MQTT_REASON_CODE_BANNED, MQTT_CONNECT_RETURN_CODE_NOT_AUTHORIZED },
      { MQTT_REASON_CODE_BAD_AUTHENTICATION_METHOD, MQTT_CONNECT_RETURN_CODE_BAD_USERNAME_OR_PASSWORD },
  }));

  INFO("reason code " << reason_hex(std::get<0>(row)));
  REQUIRE(mqtt_reason_code_to_connect_return_code(std::get<0>(row)) == std::get<1>(row));
}

TEST_CASE("v3.1.1 CONNACK: a Reason Code with no equivalent converts to Server unavailable", "[v311][connack]") {
  mqtt_reason_code reason_code = GENERATE(MQTT_REASON_CODE_UNSPECIFIED_ERROR,
      MQTT_REASON_CODE_MALFORMED_PACKET,
      MQTT_REASON_CODE_PROTOCOL_ERROR,
      MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR,
      MQTT_REASON_CODE_PACKET_TOO_LARGE);

  INFO("reason code " << reason_hex(reason_code));
  REQUIRE(mqtt_reason_code_to_connect_return_code(reason_code) == MQTT_CONNECT_RETURN_CODE_SERVER_UNAVAILABLE);
}
