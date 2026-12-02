#include "../../_support/harness.h"

#include <catch_amalgamated.hpp>

using Events = std::vector<std::string>;

namespace {

const Factory a_connected_server = [] {
  return connected_server(4);
};
const Factory a_connected_client = [] {
  return connected_client(4);
};

} // namespace

/**
 * DECODER
 */

TEST_CASE("v3.1.1 PINGREQ: the server decodes a PINGREQ", "[v311][ping][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("c0 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "pingreq" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 PINGREQ: the server decodes several PINGREQ packets in one input", "[v311][ping][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("c0 00 c0 00 c0 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 6);
  REQUIRE(result.events == Events{ "pingreq", "pingreq", "pingreq" });
}

TEST_CASE("v3.1.1 PINGREQ: the server decodes a PINGREQ before it sends CONNACK", "[v311][ping][decoder]") {
  Factory connecting = [] {
    return server_after(connect_v311());
  };

  Decoded result = decode_checked(connecting, hex("c0 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "pingreq" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v3.1.1 PINGRESP: the client decodes a PINGRESP", "[v311][ping][decoder]") {
  Decoded result = decode_checked(a_connected_client, hex("d0 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "pingresp" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 PINGREQ, PINGRESP: the decoder rejects a Remaining Length other than 0", "[v311][ping][decoder]") {
  auto row =
      GENERATE(table<int, std::string>({ { 0, "c0 01 00" }, { 0, "c0 02 00 00" }, { 1, "d0 01 00" }, { 1, "d0 02 00 00" } }));
  const Factory &receiver = std::get<0>(row) == 0 ? a_connected_server : a_connected_client;

  Decoded result = decode_checked(receiver, hex(std::get<1>(row)));

  INFO("bytes " << std::get<1>(row));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 PINGREQ, PINGRESP: the decoder rejects set fixed header flags [MQTT-2.2.2-1] [MQTT-2.2.2-2]",
    "[v311][ping][decoder]") {
  int side = GENERATE(0, 1);
  uint8_t flag = GENERATE(0x01, 0x02, 0x04, 0x08, 0x0F);
  uint8_t first_byte = static_cast<uint8_t>((side == 0 ? 0xC0 : 0xD0) | flag);
  const Factory &receiver = side == 0 ? a_connected_server : a_connected_client;

  Decoded result = decode_checked(receiver, u8(first_byte) + hex("00"));

  INFO("first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
}

TEST_CASE("v3.1.1 PINGREQ: the client rejects a PINGREQ from the server", "[v311][ping][decoder]") {
  Decoded result = decode_checked(a_connected_client, hex("c0 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 PINGRESP: the server rejects a PINGRESP from the client", "[v311][ping][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("d0 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

/**
 * ENCODER
 */

TEST_CASE("v3.1.1 PINGREQ: the client encodes a PINGREQ", "[v311][ping][encoder]") {
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_PINGREQ));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("c0 00"));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 PINGRESP: the server encodes a PINGRESP", "[v311][ping][encoder]") {
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_PINGRESP));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("d0 00"));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 PINGREQ: the server cannot encode a PINGREQ", "[v311][ping][encoder]") {
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_PINGREQ));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 PINGRESP: the client cannot encode a PINGRESP", "[v311][ping][encoder]") {
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_PINGRESP));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE(
    "v3.1.1 PINGREQ, PINGRESP: a PINGREQ and its PINGRESP pass between client and server", "[v311][ping][encoder][decoder]") {
  Pair pair = connected_pair(4);

  Decoded request = send(*pair.client, *pair.server, message_of(MQTT_PACKET_TYPE_PINGREQ));
  Decoded response = send(*pair.server, *pair.client, message_of(MQTT_PACKET_TYPE_PINGRESP));

  REQUIRE(request.result == MQTT_RESULT_DONE);
  REQUIRE(request.events == Events{ "pingreq" });
  REQUIRE(response.result == MQTT_RESULT_DONE);
  REQUIRE(response.events == Events{ "pingresp" });
}
