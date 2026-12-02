#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

using Events = std::vector<std::string>;

namespace {

const Factory a_connected_server = [] { return connected_server(4); };

const Events DISCONNECT_EVENTS = { "disconnect_begin", "disconnect_end reason_code=0x00" };

mqtt_reason_message disconnect_of(uint8_t reason_code = 0) {
  mqtt_reason_message disconnect{};
  disconnect.reason_code = reason_code;
  return disconnect;
}

} // namespace

/**
 * DECODER
 */

TEST_CASE("v3.1.1 DISCONNECT: the server decodes a DISCONNECT and closes the connection [MQTT-3.14.1-1]",
    "[v311][disconnect][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("e0 00"));

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == DISCONNECT_EVENTS);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 DISCONNECT: the server ignores the bytes after a DISCONNECT", "[v311][disconnect][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("e0 00 c0 00 30 03 00 01 61"));

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == DISCONNECT_EVENTS);
}

TEST_CASE("v3.1.1 DISCONNECT: the server decodes nothing and encodes nothing after a DISCONNECT",
    "[v311][disconnect][decoder]") {
  EndpointPtr server = connected_server(4);
  Decoded disconnected = decode(*server, hex("e0 00"));

  Decoded after = decode(*server, hex("c0 00"));
  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_PINGRESP));

  REQUIRE(disconnected.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(after.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(after.consumed == 0);
  REQUIRE(after.events.empty());
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 DISCONNECT: the server decodes a DISCONNECT before it sends CONNACK", "[v311][disconnect][decoder]") {
  Factory connecting = [] { return server_after(connect_v311()); };

  Decoded result = decode_checked(connecting, hex("e0 00"));

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == DISCONNECT_EVENTS);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 DISCONNECT: the server rejects set reserved bits [MQTT-3.14.1-1] [MQTT-2.2.2-2]",
    "[v311][disconnect][decoder]") {
  uint8_t first_byte = GENERATE(0xE1, 0xE2, 0xE4, 0xE8, 0xEF);

  Decoded result = decode_checked(a_connected_server, u8(first_byte) + hex("00"));

  INFO("first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 DISCONNECT: the server rejects a Remaining Length other than 0, including an MQTT 5.0 Reason Code",
    "[v311][disconnect][decoder]") {
  std::string bytes = GENERATE("e0 01 00", "e0 01 04", "e0 02 00 00");

  Decoded result = decode_checked(a_connected_server, hex(bytes));

  INFO("bytes " << bytes);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE((result.events.empty() || result.events == Events{ "disconnect_begin" }));
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 DISCONNECT: the client rejects a DISCONNECT from the server", "[v311][disconnect][decoder]") {
  Factory client = GENERATE(Factory([] { return connected_client(4); }),
      Factory([] { return client_after(connect_message(4)); }));

  Decoded result = decode_checked(client, hex("e0 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

/**
 * ENCODER
 */

TEST_CASE("v3.1.1 DISCONNECT: the client encodes a DISCONNECT and closes the connection [MQTT-3.14.4-1]",
    "[v311][disconnect][encoder]") {
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_DISCONNECT, disconnect_of()));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("e0 00"));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 DISCONNECT: the client encodes a DISCONNECT before CONNACK", "[v311][disconnect][encoder]") {
  EndpointPtr client = client_after(connect_message(4));

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_DISCONNECT, disconnect_of()));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("e0 00"));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 DISCONNECT: the client cannot encode any packet after a DISCONNECT [MQTT-3.14.4-2]",
    "[v311][disconnect][encoder]") {
  mqtt_publish_message publish{};
  publish.topic_name = utf8("a");
  mqtt_message message = GENERATE_COPY(message_of(MQTT_PACKET_TYPE_PINGREQ),
      message_of(publish),
      message_of(MQTT_PACKET_TYPE_DISCONNECT, disconnect_of()));
  EndpointPtr client = connected_client(4);
  Encoded disconnected = encode(*client, message_of(MQTT_PACKET_TYPE_DISCONNECT, disconnect_of()));

  Encoded encoded = encode(*client, message);

  INFO("packet type " << message.type);
  REQUIRE(disconnected.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 DISCONNECT: the client cannot encode a Reason Code", "[v311][disconnect][encoder]") {
  uint8_t reason_code = GENERATE(0x04, 0x80, 0x8E);
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_DISCONNECT, disconnect_of(reason_code)));

  INFO("reason code " << reason_hex(reason_code));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 DISCONNECT: the client cannot encode DISCONNECT properties", "[v311][disconnect][encoder]") {
  static const mqtt_properties empty{};
  mqtt_reason_message disconnect = disconnect_of();
  disconnect.properties = &empty;
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_DISCONNECT, disconnect));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 DISCONNECT: the server cannot encode a DISCONNECT", "[v311][disconnect][encoder]") {
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_DISCONNECT, disconnect_of()));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 DISCONNECT: a server decodes what a client encodes", "[v311][disconnect][encoder][decoder]") {
  Pair pair = connected_pair(4);

  Decoded result = send(*pair.client, *pair.server, message_of(MQTT_PACKET_TYPE_DISCONNECT, disconnect_of()));

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.events == DISCONNECT_EVENTS);
  REQUIRE(pair.client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(pair.server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}
