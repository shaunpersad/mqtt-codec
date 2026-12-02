#include "../../_support/harness.h"

#include <catch_amalgamated.hpp>

using Events = std::vector<std::string>;

namespace {

const Factory a_connected_server = [] {
  return connected_server(5);
};
const Factory a_connected_client = [] {
  return connected_client(5);
};

} // namespace

/**
 * DECODER
 */

TEST_CASE("v5 PINGREQ: the server decodes a PINGREQ", "[v5][ping][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("c0 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "pingreq" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 PINGREQ: the server decodes several PINGREQ packets in a row", "[v5][ping][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("c0 00 c0 00 c0 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 6);
  REQUIRE(result.events == Events{ "pingreq", "pingreq", "pingreq" });
}

TEST_CASE("v5 PINGREQ: the server decodes a PINGREQ before it sends CONNACK", "[v5][ping][decoder]") {
  Factory connecting = [] {
    return server_after(connect_v5());
  };

  Decoded result = decode_checked(connecting, hex("c0 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "pingreq" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 PINGREQ: the client rejects a PINGREQ from the server", "[v5][ping][decoder]") {
  Decoded result = decode_checked(a_connected_client, hex("c0 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 PINGREQ: the server rejects a PINGREQ with a Remaining Length other than 0", "[v5][ping][decoder]") {
  Bytes bytes = GENERATE(hex("c0 01 00"), hex("c0 02 00 00"), hex("c0 7f") + repeat(0, 127), hex("c0 80 01") + repeat(0, 128));

  Decoded result = decode_checked(a_connected_server, bytes);

  /* The specification does not fix the byte where the decoder notices, so the offset is not checked. */
  INFO("Remaining Length " << to_hex(Bytes(bytes.begin() + 1, bytes.begin() + 2)));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 PINGRESP: the client decodes a PINGRESP", "[v5][ping][decoder]") {
  Decoded result = decode_checked(a_connected_client, hex("d0 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "pingresp" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 PINGRESP: the server rejects a PINGRESP from the client", "[v5][ping][decoder]") {
  bool connecting = GENERATE(false, true);
  Factory make = connecting ? Factory([] {
    return server_after(connect_v5());
  })
                            : a_connected_server;

  Decoded result = decode_checked(make, hex("d0 00"));

  INFO((connecting ? "before CONNACK" : "after CONNACK"));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 PINGRESP: the client rejects a PINGRESP before CONNACK", "[v5][ping][decoder]") {
  Factory waiting = [] {
    return client_after(connect_message(5));
  };

  Decoded result = decode_checked(waiting, hex("d0 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 PINGRESP: the client rejects a PINGRESP with a Remaining Length other than 0", "[v5][ping][decoder]") {
  Bytes bytes = GENERATE(hex("d0 01 00"), hex("d0 03 00 00 00"));

  Decoded result = decode_checked(a_connected_client, bytes);

  /* The specification does not fix the byte where the decoder notices, so the offset is not checked. */
  INFO(to_hex(bytes));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

/**
 * ENCODER
 */

TEST_CASE("v5 PINGREQ: the client encodes a PINGREQ", "[v5][ping][encoder]") {
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_PINGREQ));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("c0 00"));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 PINGREQ: the server cannot encode a PINGREQ", "[v5][ping][encoder]") {
  EndpointPtr server = connected_server(5);

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_PINGREQ));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 PINGRESP: the server encodes a PINGRESP", "[v5][ping][encoder]") {
  EndpointPtr server = connected_server(5);

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_PINGRESP));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("d0 00"));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 PINGRESP: the client cannot encode a PINGRESP", "[v5][ping][encoder]") {
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_PINGRESP));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 PINGRESP: the server cannot encode a PINGRESP before it sends CONNACK", "[v5][ping][encoder]") {
  EndpointPtr server = server_after(connect_v5());

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_PINGRESP));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 PINGREQ: the client cannot encode a PINGREQ after a DISCONNECT", "[v5][ping][encoder]") {
  EndpointPtr client = connected_client(5);
  Encoded disconnect = encode(*client, message_of(MQTT_PACKET_TYPE_DISCONNECT, mqtt_reason_message{}));

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_PINGREQ));

  REQUIRE(disconnect.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 PINGREQ: a client and a server exchange PINGREQ and PINGRESP", "[v5][ping][encoder][decoder]") {
  Pair pair = connected_pair(5);

  Decoded request = send(*pair.client, *pair.server, message_of(MQTT_PACKET_TYPE_PINGREQ));
  Decoded response = send(*pair.server, *pair.client, message_of(MQTT_PACKET_TYPE_PINGRESP));

  REQUIRE(request.result == MQTT_RESULT_DONE);
  REQUIRE(request.events == Events{ "pingreq" });
  REQUIRE(response.result == MQTT_RESULT_DONE);
  REQUIRE(response.events == Events{ "pingresp" });
}
