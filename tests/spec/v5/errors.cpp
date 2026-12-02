#include "../../_support/harness.h"

#include <catch_amalgamated.hpp>

using Events = std::vector<std::string>;

namespace {

const Factory a_new_server = [] {
  return new_server();
};

/* Decodes bytes that must fail, and requires the error. */
void must_fail(Endpoint &endpoint, const Bytes &bytes) {
  Decoded decoded = decode(endpoint, bytes);
  INFO("setup: decode " << decoded);
  REQUIRE(decoded.result == MQTT_RESULT_ERROR);
}

mqtt_message connack_with(uint8_t reason_code) {
  mqtt_connack_message connack = connack_message();
  connack.reason_code = reason_code;
  return message_of(connack);
}

mqtt_message disconnect_with(uint8_t reason_code) {
  return message_of(MQTT_PACKET_TYPE_DISCONNECT, mqtt_reason_message{ reason_code, nullptr });
}

/* A QoS 1 PUBLISH with Packet Identifier 0, which is a Protocol Error. */
const Bytes BAD_PUBLISH = hex("32 07 00 01 74 00 00 00 78");

} // namespace

/**
 * CLOSING THE CONNECTION
 */

TEST_CASE("v5 errors: the server closes the connection after a Malformed Packet or a Protocol Error "
          "[MQTT-4.13.1-1]",
    "[v5][errors][decoder]") {
  auto c = GENERATE(values<std::tuple<const char *, Bytes, int>>({
      { "reserved flags", hex("c1 00"), MQTT_REASON_CODE_MALFORMED_PACKET },
      { "ill-formed UTF-8", hex("30 05 00 01 ff 00 78"), MQTT_REASON_CODE_MALFORMED_PACKET },
      { "a PINGRESP from the client", hex("d0 00"), MQTT_REASON_CODE_PROTOCOL_ERROR },
      { "a QoS 1 PUBLISH with Packet Identifier 0", hex("32 07 00 01 74 00 00 00 78"), MQTT_REASON_CODE_PROTOCOL_ERROR },
  }));
  EndpointPtr server = connected_server(5);
  Bytes more = hex("c0 00");

  Decoded first = decode(*server, std::get<1>(c));
  mqtt_result again = mqtt_codec_decode(&server->codec, more.data(), more.size());
  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_PINGRESP));

  INFO(std::get<0>(c));
  REQUIRE(first.result == MQTT_RESULT_ERROR);
  REQUIRE(first.reason_code == std::get<2>(c));
  REQUIRE(first.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(again == MQTT_RESULT_ERROR);
  REQUIRE(server->codec.decoder.data_parsed == 0);
  REQUIRE(server->codec.decoder.reason_code == std::get<2>(c));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 errors: the server closes the connection after an error in the CONNECT [MQTT-4.13.1-1]", "[v5][errors][decoder]") {
  Bytes bytes = connect_v5(props(), 0x03) + hex("c0 00");

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 9);
  REQUIRE(result.events == Events{ "connect_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 errors: the client closes the connection after a CONNACK with a Reason Code of 0x80 or more "
          "[MQTT-4.13.2-1]",
    "[v5][errors][decoder]") {
  uint8_t reason_code = static_cast<uint8_t>(GENERATE(0x80, 0x81, 0x87, 0x9F));
  Factory waiting = [] {
    return client_after(connect_message(5));
  };
  Bytes bytes = packet(0x20, u8(0) + u8(reason_code) + props()) + hex("d0 00");

  Decoded result = decode_checked(waiting, bytes);

  INFO("Reason Code " << reason_hex(reason_code));
  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 5);
  REQUIRE(result.events == Events{ "connack_begin",
                               "connack_properties_begin length=0",
                               "connack_end session_present=0 reason_code=" + reason_hex(reason_code) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 errors: the server closes the connection after it sends a CONNACK with a Reason Code of 0x80 or more "
          "[MQTT-4.13.2-1]",
    "[v5][errors][encoder]") {
  uint8_t reason_code = static_cast<uint8_t>(GENERATE(0x80, 0x85, 0x9F));
  mqtt_connack_message connack = connack_message();
  connack.reason_code = reason_code;
  EndpointPtr server = server_after(connect_v5());

  Encoded encoded = encode(*server, message_of(connack));

  INFO("Reason Code " << reason_hex(reason_code));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("20 03 00") + u8(reason_code) + hex("00"));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 errors: each side closes the connection after a DISCONNECT with a Reason Code of 0x80 or more "
          "[MQTT-4.13.2-1]",
    "[v5][errors][decoder][encoder]") {
  /* 0x80 (Unspecified error) is valid from both sides. 0x8B (Server shutting down) is valid from the server. */
  auto c = GENERATE(values<std::pair<bool, uint8_t>>({ { true, 0x80 }, { false, 0x80 }, { false, 0x8B } }));
  bool from_client = c.first;
  Pair pair = connected_pair(5);
  Endpoint &sender = from_client ? *pair.client : *pair.server;
  Endpoint &receiver = from_client ? *pair.server : *pair.client;

  Encoded encoded = encode(sender, message_of(MQTT_PACKET_TYPE_DISCONNECT, mqtt_reason_message{ c.second, nullptr }));
  Decoded decoded = decode(receiver, encoded.bytes);

  INFO((from_client ? "client" : "server") << " sends " << reason_hex(c.second));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("e0 01") + u8(c.second));
  REQUIRE(sender.codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(decoded.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(decoded.events == Events{ "disconnect_begin", "disconnect_end reason_code=" + reason_hex(c.second) });
  REQUIRE(decoded.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

/**
 * REPORTING THE ERROR TO THE PEER
 */

TEST_CASE("v5 errors: the server can refuse a CONNECT that it rejected with a CONNACK that carries the Reason Code "
          "[MQTT-4.13.1-1]",
    "[v5][errors][encoder]") {
  EndpointPtr server = new_server();
  must_fail(*server, connect_v5(props(hex("80 01"))));

  Encoded encoded = encode(*server, connack_with(MQTT_REASON_CODE_MALFORMED_PACKET));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("20 03 00 81 00"));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 errors: the server can refuse a bad packet that arrives before its CONNACK with a CONNACK "
          "[MQTT-4.13.1-1]",
    "[v5][errors][encoder]") {
  EndpointPtr server = server_after(connect_v5());
  must_fail(*server, BAD_PUBLISH);

  Encoded encoded = encode(*server, connack_with(MQTT_REASON_CODE_PROTOCOL_ERROR));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("20 03 00 82 00"));
}

TEST_CASE("v5 errors: the server answers an unsupported Protocol Version with an MQTT 3.1.1 CONNACK", "[v5][errors][encoder]") {
  EndpointPtr server = new_server();
  must_fail(*server, packet(0x10, str("MQTT") + u8(6) + u8(0x02) + u16(60) + props() + str("c")));

  Encoded encoded = encode(*server, connack_with(MQTT_CONNECT_RETURN_CODE_UNACCEPTABLE_PROTOCOL_VERSION));

  REQUIRE(server->codec.decoder.reason_code == MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("20 02 00 01"));
}

TEST_CASE("v5 errors: the server cannot accept a CONNECT that it rejected", "[v5][errors][encoder]") {
  EndpointPtr server = new_server();
  must_fail(*server, connect_v5(props(), 0x03));

  Encoded encoded = encode(*server, connack_with(MQTT_REASON_CODE_SUCCESS));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 errors: each side can send a DISCONNECT with the Reason Code after a bad packet [MQTT-4.13.1-1]",
    "[v5][errors][encoder]") {
  bool client = GENERATE(false, true);
  EndpointPtr endpoint = client ? connected_client(5) : connected_server(5);
  must_fail(*endpoint, BAD_PUBLISH);

  Encoded encoded = encode(*endpoint, disconnect_with(MQTT_REASON_CODE_PROTOCOL_ERROR));

  INFO((client ? "client" : "server"));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("e0 01 82"));
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 errors: the client can send a DISCONNECT with the Reason Code after a bad CONNACK [MQTT-4.13.1-1]",
    "[v5][errors][encoder]") {
  EndpointPtr client = client_after(connect_message(5));
  must_fail(*client, connack_v5(props(), 0x02));

  Encoded encoded = encode(*client, disconnect_with(MQTT_REASON_CODE_MALFORMED_PACKET));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("e0 01 81"));
}

TEST_CASE("v5 errors: the encoder sends only one packet after an error", "[v5][errors][encoder]") {
  EndpointPtr server = connected_server(5);
  must_fail(*server, BAD_PUBLISH);
  Encoded first = encode(*server, disconnect_with(MQTT_REASON_CODE_PROTOCOL_ERROR));

  Encoded second = encode(*server, disconnect_with(MQTT_REASON_CODE_PROTOCOL_ERROR));

  REQUIRE(first.result == MQTT_RESULT_DONE);
  REQUIRE(second.result == MQTT_RESULT_ERROR);
  REQUIRE(second.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 errors: after an error, the encoder refuses a packet that does not report it", "[v5][errors][encoder]") {
  auto c = GENERATE(values<std::pair<const char *, mqtt_message>>({
      { "DISCONNECT 0x00", disconnect_with(MQTT_REASON_CODE_NORMAL_DISCONNECTION) },
      { "DISCONNECT 0x04", disconnect_with(MQTT_REASON_CODE_DISCONNECT_WITH_WILL_MESSAGE) },
      { "CONNACK 0x82 after the CONNACK", connack_with(MQTT_REASON_CODE_PROTOCOL_ERROR) },
      { "PINGRESP", message_of(MQTT_PACKET_TYPE_PINGRESP) },
  }));
  EndpointPtr server = connected_server(5);
  must_fail(*server, BAD_PUBLISH);

  Encoded encoded = encode(*server, c.second);

  INFO(c.first);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 errors: the encoder sends nothing after the peer closes the connection", "[v5][errors][encoder]") {
  EndpointPtr server = connected_server(5);
  Decoded closed = decode(*server, hex("e0 00"));

  Encoded encoded = encode(*server, disconnect_with(MQTT_REASON_CODE_UNSPECIFIED_ERROR));

  REQUIRE(closed.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

/**
 * THE ERROR REPLY HELPER
 */

namespace {

/* Builds the reply with mqtt_codec_error_reply, then encodes it. */
Encoded encode_error_reply(Endpoint &endpoint) {
  mqtt_message reply{};
  INFO("setup: mqtt_codec_error_reply returns 1");
  REQUIRE(mqtt_codec_error_reply(&endpoint.codec, &reply) == 1);
  return encode(endpoint, reply);
}

/* A PUBLISH that uses Topic Alias 1, which is not valid when the receiver announced no Topic Alias Maximum. */
const Bytes ALIAS_PUBLISH = hex("30 07 00 01 74 03 23 00 01 78");

} // namespace

TEST_CASE("v5 errors: the error reply before the CONNACK is a CONNACK that carries the Reason Code", "[v5][errors][encoder]") {
  EndpointPtr server = new_server();
  must_fail(*server, connect_v5(props(), 0x03));

  Encoded reply = encode_error_reply(*server);

  REQUIRE(server->codec.decoder.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(reply.result == MQTT_RESULT_DONE);
  REQUIRE(reply.bytes == hex("20 03 00 81 00"));
}

TEST_CASE("v5 errors: the error reply before the CONNACK carries 0x82 for an error that a CONNACK cannot carry",
    "[v5][errors][encoder]") {
  // A client can send packets before the CONNACK arrives. 0x94 (Topic Alias invalid) is not a CONNACK Reason Code.
  EndpointPtr server = server_after(connect_v5());
  must_fail(*server, ALIAS_PUBLISH);

  Encoded reply = encode_error_reply(*server);

  REQUIRE(server->codec.decoder.reason_code == MQTT_REASON_CODE_TOPIC_ALIAS_INVALID);
  REQUIRE(reply.result == MQTT_RESULT_DONE);
  REQUIRE(reply.bytes == hex("20 03 00 82 00"));
}

TEST_CASE("v5 errors: the error reply to an unsupported Protocol Version is an MQTT 3.1.1 CONNACK with return code 1",
    "[v5][errors][encoder]") {
  EndpointPtr server = new_server();
  must_fail(*server, packet(0x10, str("MQTT") + u8(3) + u8(0x02) + u16(60) + str("c")));

  Encoded reply = encode_error_reply(*server);

  REQUIRE(reply.result == MQTT_RESULT_DONE);
  REQUIRE(reply.bytes == hex("20 02 00 01"));
}

TEST_CASE("v5 errors: the error reply after the CONNACK is a DISCONNECT that carries the Reason Code", "[v5][errors][encoder]") {
  SECTION("server") {
    EndpointPtr server = connected_server(5);
    must_fail(*server, BAD_PUBLISH);

    Encoded reply = encode_error_reply(*server);

    REQUIRE(reply.bytes == hex("e0 01 82"));
  }
  SECTION("client") {
    EndpointPtr client = connected_client(5);
    must_fail(*client, ALIAS_PUBLISH);

    Encoded reply = encode_error_reply(*client);

    REQUIRE(reply.bytes == hex("e0 01 94"));
  }
}

TEST_CASE(
    "v5 errors: the error reply carries 0x80 for a callback error that the DISCONNECT cannot carry", "[v5][errors][encoder]") {
  // 0x9E (Shared Subscriptions not supported) is a DISCONNECT Reason Code that only a server sends.
  EndpointPtr client = connected_client(5, [](mqtt_codec_settings &settings) {
    settings.on_pingresp = [](mqtt_codec *codec) {
      return mqtt_codec_fail(codec, static_cast<mqtt_reason_code>(0x9E), "test");
    };
  });
  must_fail(*client, hex("d0 00"));

  Encoded reply = encode_error_reply(*client);

  REQUIRE(client->codec.decoder.reason_code == 0x9E);
  REQUIRE(reply.bytes == hex("e0 01 80"));
}

TEST_CASE("v5 errors: there is no error reply on an MQTT 3.1.1 connection after the CONNACK", "[v5][errors][encoder]") {
  EndpointPtr endpoint = GENERATE(
      as<std::function<EndpointPtr()>>{},
      [] {
        return connected_server(4);
      },
      [] {
        return connected_client(4);
      })();
  mqtt_message reply{};
  must_fail(*endpoint, hex("f0 00"));

  int has_reply = mqtt_codec_error_reply(&endpoint->codec, &reply);

  REQUIRE(has_reply == 0);
}

TEST_CASE("v5 errors: there is no error reply when the CONNACK is larger than the client's Maximum Packet Size "
          "[MQTT-3.1.2-24]",
    "[v5][errors][encoder]") {
  /* The reply is the 5-byte CONNACK 20 03 00 81 00. The CONNECT ends with an extra byte, which is a Malformed Packet. */
  auto row = GENERATE(table<uint32_t, int>({ { 4, 0 }, { 5, 1 } }));
  EndpointPtr server = new_server();
  must_fail(*server, connect_v5(props(prop_u32(0x27, std::get<0>(row))), 0x02, str("client") + u8(0)));
  mqtt_message reply{};

  int has_reply = mqtt_codec_error_reply(&server->codec, &reply);

  INFO("Maximum Packet Size " << std::get<0>(row));
  REQUIRE(has_reply == std::get<1>(row));
}

TEST_CASE("v5 errors: there is no error reply when the DISCONNECT is larger than the server's Maximum Packet Size "
          "[MQTT-3.2.2-15]",
    "[v5][errors][encoder]") {
  /* The reply is the 3-byte DISCONNECT e0 01 94. */
  auto row = GENERATE(table<uint32_t, int>({ { 2, 0 }, { 3, 1 } }));
  EndpointPtr client = connected_client(connect_message(5), connack_v5(props(prop_u32(0x27, std::get<0>(row)))));
  must_fail(*client, ALIAS_PUBLISH);
  mqtt_message reply{};

  int has_reply = mqtt_codec_error_reply(&client->codec, &reply);

  INFO("Maximum Packet Size " << std::get<0>(row));
  REQUIRE(has_reply == std::get<1>(row));
}
