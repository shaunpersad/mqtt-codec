#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

using Events = std::vector<std::string>;

namespace {

/* Disconnect Reason Codes by the "Sent by" column of the Disconnect Reason Code table. */
const std::vector<int> SENT_BY_BOTH = { 0x00, 0x80, 0x81, 0x82, 0x83, 0x90, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98,
  0x99 };
const std::vector<int> SENT_BY_CLIENT_ONLY = { 0x04 };
const std::vector<int> SENT_BY_SERVER_ONLY = { 0x87, 0x89, 0x8B, 0x8D, 0x8E, 0x8F, 0x9A, 0x9B, 0x9C, 0x9D, 0x9E,
  0x9F, 0xA0, 0xA1, 0xA2 };

/* Values that the Disconnect Reason Code table does not list. */
const std::vector<int> INVALID_CODES = { 0x01, 0x02, 0x05, 0x10, 0x11, 0x18, 0x19, 0x7F, 0x84, 0x85, 0x86, 0x88,
  0x8A, 0x8C, 0x91, 0x92, 0xA3, 0xFF };

std::vector<int> joined(std::vector<int> left, const std::vector<int> &right) {
  left.insert(left.end(), right.begin(), right.end());
  return left;
}

std::string disconnect_end(int reason_code) {
  return "disconnect_end reason_code=" + reason_hex(reason_code);
}

const Factory a_connected_server = [] { return connected_server(5); };
const Factory a_connected_client = [] { return connected_client(5); };

/* A side of a connection that receives DISCONNECT. The client receives it from the server. */
Factory receiver(bool client) {
  return client ? a_connected_client : a_connected_server;
}

/* A client connected after a CONNECT with these properties and this CONNACK. */
EndpointPtr client_connected_with(const mqtt_properties *properties, const Bytes &connack = connack_v5()) {
  mqtt_connect_message connect = connect_message(5);
  connect.properties = properties;
  return connected_client(connect, connack);
}

mqtt_properties session_expiry(mqtt_int4 seconds) {
  mqtt_properties p{};
  p.present = MQTT_PROPERTY(0x11);
  p.session_expiry_interval = seconds;
  return p;
}

mqtt_message disconnect(uint8_t reason_code, const mqtt_properties *properties = nullptr) {
  return message_of(MQTT_PACKET_TYPE_DISCONNECT, mqtt_reason_message{ reason_code, properties });
}

/* A client and a server that both completed CONNECT and CONNACK, chosen by `client`. */
EndpointPtr sender(bool client) {
  return client ? connected_client(5) : connected_server(5);
}

} // namespace

/**
 * DECODER
 */

TEST_CASE("v5 DISCONNECT: the server decodes a DISCONNECT with Remaining Length 0 as Reason Code 0x00",
    "[v5][disconnect][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("e0 00"));

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "disconnect_begin", disconnect_end(0x00) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the client decodes a DISCONNECT with Remaining Length 0 as Reason Code 0x00",
    "[v5][disconnect][decoder]") {
  Decoded result = decode_checked(a_connected_client, hex("e0 00"));

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "disconnect_begin", disconnect_end(0x00) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the server decodes each Reason Code that a client can send [MQTT-3.14.2-1]",
    "[v5][disconnect][decoder]") {
  int code = GENERATE(from_range(joined(SENT_BY_BOTH, SENT_BY_CLIENT_ONLY)));

  Decoded result = decode_checked(a_connected_server, packet(0xE0, u8(code)));

  INFO("reason code " << reason_hex(code));
  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "disconnect_begin", disconnect_end(code) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the client decodes each Reason Code that a server can send [MQTT-3.14.2-1]",
    "[v5][disconnect][decoder]") {
  int code = GENERATE(from_range(joined(SENT_BY_BOTH, SENT_BY_SERVER_ONLY)));

  Decoded result = decode_checked(a_connected_client, packet(0xE0, u8(code)));

  INFO("reason code " << reason_hex(code));
  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "disconnect_begin", disconnect_end(code) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the server rejects a Reason Code that only a server sends [MQTT-3.14.2-1]",
    "[v5][disconnect][decoder]") {
  int code = GENERATE(from_range(SENT_BY_SERVER_ONLY));

  Decoded result = decode_checked(a_connected_server, packet(0xE0, u8(code)));

  INFO("reason code " << reason_hex(code));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "disconnect_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the client rejects Disconnect with Will Message, which only a client sends "
          "[MQTT-3.14.2-1]",
    "[v5][disconnect][decoder]") {
  Decoded result = decode_checked(a_connected_client, hex("e0 01 04"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "disconnect_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the client and the server reject a Reason Code that DISCONNECT does not allow "
          "[MQTT-3.14.2-1]",
    "[v5][disconnect][decoder]") {
  bool client = GENERATE(false, true);
  int code = GENERATE(from_range(INVALID_CODES));

  Decoded result = decode_checked(receiver(client), packet(0xE0, u8(code)));

  INFO((client ? "client" : "server") << ", reason code " << reason_hex(code));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "disconnect_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the client and the server reject set fixed header flags [MQTT-3.14.1-1]",
    "[v5][disconnect][decoder]") {
  bool client = GENERATE(false, true);
  uint8_t first_byte = GENERATE(0xE1, 0xE2, 0xE4, 0xE8, 0xEF);

  Decoded result = decode_checked(receiver(client), packet(first_byte, {}));

  INFO((client ? "client" : "server") << ", first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the server decodes a Property Length of 0", "[v5][disconnect][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("e0 02 00 00"));

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 4);
  REQUIRE(result.events ==
          Events{ "disconnect_begin", "disconnect_properties_begin length=0", disconnect_end(0x00) });
}

TEST_CASE("v5 DISCONNECT: the server decodes a Reason String and User Properties from the client",
    "[v5][disconnect][decoder]") {
  Bytes properties = prop_str(0x1F, "done") + prop_user("a", "1") + prop_user("a", "2");

  Decoded result = decode_checked(a_connected_server, packet(0xE0, u8(0x80) + props(properties)));

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == properties.size() + 4);
  REQUIRE(result.events == Events{ "disconnect_begin",
                               "disconnect_properties_begin length=" + std::to_string(properties.size()),
                               "property reason_string=\"done\"",
                               "property user_property=\"a\"=\"1\"",
                               "property user_property=\"a\"=\"2\"",
                               disconnect_end(0x80) });
}

TEST_CASE("v5 DISCONNECT: the client decodes every property that a server can send", "[v5][disconnect][decoder]") {
  uint8_t code = GENERATE(0x9C, 0x9D);
  Bytes properties = prop_str(0x1C, "other:1883") + prop_str(0x1F, "moved") + prop_user("k", "v");

  Decoded result = decode_checked(a_connected_client, packet(0xE0, u8(code) + props(properties)));

  INFO("reason code " << int(code));
  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == properties.size() + 4);
  REQUIRE(result.events == Events{ "disconnect_begin",
                               "disconnect_properties_begin length=" + std::to_string(properties.size()),
                               "property server_reference=\"other:1883\"",
                               "property reason_string=\"moved\"",
                               "property user_property=\"k\"=\"v\"",
                               disconnect_end(code) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the server decodes a Session Expiry Interval after a CONNECT with a non-zero one",
    "[v5][disconnect][decoder]") {
  uint32_t seconds = GENERATE(0u, 1u, 30u, 0xFFFFFFFFu);
  Factory server = [] { return connected_server(connect_v5(props(prop_u32(0x11, 30))), connack_message()); };
  Bytes properties = prop_u32(0x11, seconds);

  Decoded result = decode_checked(server, packet(0xE0, u8(0x00) + props(properties)));

  INFO("seconds " << seconds);
  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.events == Events{ "disconnect_begin",
                               "disconnect_properties_begin length=5",
                               "property session_expiry_interval=" + std::to_string(seconds),
                               disconnect_end(0x00) });
}

TEST_CASE("v5 DISCONNECT: the server accepts a Session Expiry Interval of 0 after a CONNECT without one",
    "[v5][disconnect][decoder]") {
  Bytes connect = GENERATE(connect_v5(), connect_v5(props(prop_u32(0x11, 0))));
  Factory server = [connect] { return connected_server(connect, connack_message()); };

  Decoded result = decode_checked(server, packet(0xE0, u8(0x00) + props(prop_u32(0x11, 0))));

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.events == Events{ "disconnect_begin",
                               "disconnect_properties_begin length=5",
                               "property session_expiry_interval=0",
                               disconnect_end(0x00) });
}

TEST_CASE("v5 DISCONNECT: the server rejects a non-zero Session Expiry Interval after a CONNECT without one",
    "[v5][disconnect][decoder]") {
  Bytes connect = GENERATE(connect_v5(), connect_v5(props(prop_u32(0x11, 0))));
  uint32_t seconds = GENERATE(1u, 0xFFFFFFFFu);
  Factory server = [connect] { return connected_server(connect, connack_message()); };

  Decoded result = decode_checked(server, packet(0xE0, u8(0x00) + props(prop_u32(0x11, seconds))));

  INFO("connect " << to_hex(connect) << ", seconds " << seconds);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "disconnect_begin", "disconnect_properties_begin length=5" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the client rejects a Session Expiry Interval from the server [MQTT-3.14.2-2]",
    "[v5][disconnect][decoder]") {
  uint32_t seconds = GENERATE(0u, 30u);
  Factory client = [] {
    mqtt_properties p = session_expiry(30);
    return client_connected_with(&p);
  };

  Decoded result = decode_checked(client, packet(0xE0, u8(0x00) + props(prop_u32(0x11, seconds))));

  INFO("seconds " << seconds);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "disconnect_begin", "disconnect_properties_begin length=5" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the client and the server reject a DISCONNECT property repeated",
    "[v5][disconnect][decoder]") {
  /* Only a server sends a Server Reference, so only the client receives one. */
  bool client;
  Bytes property;
  std::string first_event;
  std::tie(client, property, first_event) = GENERATE(table<bool, Bytes, std::string>({
      { false, prop_str(0x1F, "r"), "property reason_string=\"r\"" },
      { true, prop_str(0x1F, "r"), "property reason_string=\"r\"" },
      { true, prop_str(0x1C, "s"), "property server_reference=\"s\"" },
  }));
  Bytes properties = property + property;
  uint8_t code = client ? 0x9C : 0x80;

  Decoded result = decode_checked(receiver(client), packet(0xE0, u8(code) + props(properties)));

  INFO((client ? "client" : "server") << ", property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "disconnect_begin",
                               "disconnect_properties_begin length=" + std::to_string(properties.size()),
                               first_event });
}

TEST_CASE("v5 DISCONNECT: the server rejects a Session Expiry Interval repeated", "[v5][disconnect][decoder]") {
  Factory server = [] { return connected_server(connect_v5(props(prop_u32(0x11, 30))), connack_message()); };
  Bytes properties = prop_u32(0x11, 10) + prop_u32(0x11, 10);

  Decoded result = decode_checked(server, packet(0xE0, u8(0x00) + props(properties)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "disconnect_begin",
                               "disconnect_properties_begin length=10",
                               "property session_expiry_interval=10" });
}

TEST_CASE("v5 DISCONNECT: the client and the server reject a property that DISCONNECT does not allow",
    "[v5][disconnect][decoder]") {
  bool client = GENERATE(false, true);
  Bytes property = GENERATE(prop_byte(0x01, 0),
      prop_u32(0x02, 1),
      prop_str(0x03, "t"),
      prop_str(0x08, "t"),
      prop_bin(0x09, raw("c")),
      prop_vbi(0x0B, 1),
      prop_str(0x12, "id"),
      prop_u16(0x13, 1),
      prop_str(0x15, "m"),
      prop_bin(0x16, raw("d")),
      prop_byte(0x17, 1),
      prop_u32(0x18, 1),
      prop_byte(0x19, 1),
      prop_str(0x1A, "r"),
      prop_u16(0x21, 1),
      prop_u16(0x22, 1),
      prop_u16(0x23, 1),
      prop_byte(0x24, 1),
      prop_byte(0x25, 1),
      prop_u32(0x27, 100),
      prop_byte(0x28, 1),
      prop_byte(0x29, 1),
      prop_byte(0x2A, 1));

  Decoded result = decode_checked(receiver(client), packet(0xE0, u8(0x80) + props(property)));

  INFO((client ? "client" : "server") << ", property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events ==
          Events{ "disconnect_begin", "disconnect_properties_begin length=" + std::to_string(property.size()) });
}

TEST_CASE("v5 DISCONNECT: the server rejects a Property Length that does not match the packet",
    "[v5][disconnect][decoder]") {
  Bytes bytes = GENERATE(hex("e0 02 00 05"), hex("e0 03 00 00 00"), hex("e0 04 00 05 11 00"));

  Decoded result = decode_checked(a_connected_server, bytes);

  INFO("bytes " << to_hex(bytes));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the decoder ignores the bytes after a DISCONNECT", "[v5][disconnect][decoder]") {
  bool client = GENERATE(false, true);
  Bytes after = client ? hex("d0 00") : hex("c0 00");

  Decoded result = decode_checked(receiver(client), hex("e0 01 80") + after + hex("ff ff"));

  INFO((client ? "client" : "server"));
  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "disconnect_begin", disconnect_end(0x80) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the decoder consumes nothing in later calls", "[v5][disconnect][decoder]") {
  EndpointPtr server = connected_server(5);
  REQUIRE(decode(*server, hex("e0 00")).result == MQTT_RESULT_CLOSE_CONNECTION);
  Bytes more = hex("c0 00");

  mqtt_result first = mqtt_codec_decode(&server->codec, more.data(), more.size());
  size_t first_parsed = server->codec.decoder.data_parsed;
  mqtt_result second = mqtt_codec_decode(&server->codec, more.data(), more.size());

  REQUIRE(first == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(first_parsed == 0);
  REQUIRE(second == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(server->codec.decoder.data_parsed == 0);
  REQUIRE(server->recorder.events == Events{ "disconnect_begin", disconnect_end(0x00) });
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the client rejects a DISCONNECT before CONNACK [MQTT-3.14.0-1]",
    "[v5][disconnect][decoder]") {
  Factory client = GENERATE(Factory([] { return client_after(connect_message(5)); }), Factory([] {
    mqtt_properties p{};
    p.present = MQTT_PROPERTY(0x15);
    p.authentication_method = utf8("SCRAM");
    mqtt_connect_message connect = connect_message(5);
    connect.properties = &p;
    return client_after(connect);
  }));
  Bytes bytes = GENERATE(hex("e0 00"), hex("e0 01 80"), hex("e0 01 87"));

  Decoded result = decode_checked(client, bytes);

  INFO("bytes " << to_hex(bytes));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the server decodes a DISCONNECT before it sends CONNACK", "[v5][disconnect][decoder]") {
  Bytes connect = GENERATE(connect_v5(), connect_v5(props(prop_str(0x15, "SCRAM"))));
  Factory server = [connect] { return server_after(connect); };

  Decoded result = decode_checked(server, hex("e0 01 80"));

  INFO("connect " << to_hex(connect));
  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "disconnect_begin", disconnect_end(0x80) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

/**
 * ENCODER
 */

TEST_CASE("v5 DISCONNECT: the encoder writes Reason Code 0x00 with no properties as Remaining Length 0",
    "[v5][disconnect][encoder]") {
  bool client = GENERATE(false, true);
  mqtt_properties empty{};
  bool with_empty_properties = GENERATE(false, true);
  EndpointPtr endpoint = sender(client);

  Encoded encoded = encode(*endpoint, disconnect(0x00, with_empty_properties ? &empty : nullptr));

  INFO((client ? "client" : "server") << (with_empty_properties ? ", empty properties" : ", NULL properties"));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("e0 00"));
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the client encodes each Reason Code that a client can send with Remaining Length 1 "
          "[MQTT-3.14.2-1]",
    "[v5][disconnect][encoder]") {
  int code = GENERATE(0x04, 0x80, 0x81, 0x82, 0x83, 0x90, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99);
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, disconnect(static_cast<uint8_t>(code)));

  INFO("reason code " << reason_hex(code));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0xE0, u8(code)));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the server encodes each Reason Code that a server can send with Remaining Length 1 "
          "[MQTT-3.14.2-1]",
    "[v5][disconnect][encoder]") {
  int code = GENERATE(from_range(joined({ 0x80, 0x81, 0x82, 0x83, 0x90, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99 },
      SENT_BY_SERVER_ONLY)));
  EndpointPtr server = connected_server(5);

  Encoded encoded = encode(*server, disconnect(static_cast<uint8_t>(code)));

  INFO("reason code " << reason_hex(code));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0xE0, u8(code)));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the client cannot encode a Reason Code that a client cannot send [MQTT-3.14.2-1]",
    "[v5][disconnect][encoder]") {
  int code = GENERATE(from_range(joined(SENT_BY_SERVER_ONLY, INVALID_CODES)));
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, disconnect(static_cast<uint8_t>(code)));

  INFO("reason code " << reason_hex(code));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 DISCONNECT: the server cannot encode a Reason Code that a server cannot send [MQTT-3.14.2-1]",
    "[v5][disconnect][encoder]") {
  int code = GENERATE(from_range(joined(SENT_BY_CLIENT_ONLY, INVALID_CODES)));
  EndpointPtr server = connected_server(5);

  Encoded encoded = encode(*server, disconnect(static_cast<uint8_t>(code)));

  INFO("reason code " << reason_hex(code));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 DISCONNECT: the encoder writes a non-zero Reason Code with empty properties as Remaining Length 1",
    "[v5][disconnect][encoder]") {
  mqtt_properties empty{};
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, disconnect(0x80, &empty));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("e0 01 80"));
}

TEST_CASE("v5 DISCONNECT: the client encodes a Reason String and User Properties", "[v5][disconnect][encoder]") {
  const mqtt_user_property users[] = { { utf8("b"), utf8("1") }, { utf8("a"), utf8("2") } };
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("done");
  properties.user_properties = users;
  properties.user_properties_count = 2;
  uint8_t code = GENERATE(0x00, 0x80);
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, disconnect(code, &properties));

  INFO("reason code " << int(code));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes ==
          packet(0xE0, u8(code) + props(prop_str(0x1F, "done") + prop_user("b", "1") + prop_user("a", "2"))));
}

TEST_CASE("v5 DISCONNECT: the server encodes a Server Reference", "[v5][disconnect][encoder]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1C) | MQTT_PROPERTY(0x1F);
  properties.server_reference = utf8("other:1883");
  properties.reason_string = utf8("moved");
  EndpointPtr server = connected_server(5);

  Encoded encoded = encode(*server, disconnect(0x9D, &properties));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0xE0, u8(0x9D) + props(prop_str(0x1C, "other:1883") + prop_str(0x1F, "moved"))));
}

TEST_CASE("v5 DISCONNECT: a server decodes what a client encodes", "[v5][disconnect][encoder][decoder]") {
  const mqtt_user_property users[] = { { utf8("k"), utf8("v") } };
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("bye");
  properties.user_properties = users;
  properties.user_properties_count = 1;
  Pair pair = connected_pair(5);

  Decoded result = send(*pair.client, *pair.server, disconnect(0x04, &properties));

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.events == Events{ "disconnect_begin",
                               "disconnect_properties_begin length=13",
                               "property reason_string=\"bye\"",
                               "property user_property=\"k\"=\"v\"",
                               disconnect_end(0x04) });
  REQUIRE(pair.client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(pair.server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the client encodes a Session Expiry Interval of 0 after a CONNECT with a non-zero one",
    "[v5][disconnect][encoder]") {
  mqtt_properties connect_properties = session_expiry(30);
  mqtt_properties properties = session_expiry(0);
  EndpointPtr client = client_connected_with(&connect_properties);

  Encoded encoded = encode(*client, disconnect(0x00, &properties));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("e0 07 00 05 11 00 00 00 00"));
}

TEST_CASE("v5 DISCONNECT: the client encodes a non-zero Session Expiry Interval after a CONNECT with a non-zero one",
    "[v5][disconnect][encoder]") {
  mqtt_properties connect_properties = session_expiry(30);
  mqtt_properties properties = session_expiry(600);
  EndpointPtr client = client_connected_with(&connect_properties);

  Encoded encoded = encode(*client, disconnect(0x00, &properties));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("e0 07 00 05 11 00 00 02 58"));
}

TEST_CASE("v5 DISCONNECT: the client cannot encode a non-zero Session Expiry Interval after a CONNECT without one",
    "[v5][disconnect][encoder]") {
  mqtt_properties zero = session_expiry(0);
  bool explicit_zero = GENERATE(false, true);
  mqtt_properties properties = session_expiry(10);
  EndpointPtr client = client_connected_with(explicit_zero ? &zero : nullptr);

  Encoded encoded = encode(*client, disconnect(0x00, &properties));

  INFO((explicit_zero ? "CONNECT with 0" : "CONNECT without one"));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 DISCONNECT: the server cannot encode a Session Expiry Interval [MQTT-3.14.2-2]",
    "[v5][disconnect][encoder]") {
  mqtt_int4 seconds = GENERATE(0u, 30u);
  mqtt_properties properties = session_expiry(seconds);
  EndpointPtr server = connected_server(connect_v5(props(prop_u32(0x11, 30))), connack_message());

  Encoded encoded = encode(*server, disconnect(0x00, &properties));

  INFO("seconds " << seconds);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 DISCONNECT: the encoder cannot encode a property that DISCONNECT does not allow",
    "[v5][disconnect][encoder]") {
  bool client = GENERATE(false, true);
  mqtt_properties properties{};
  uint64_t present = GENERATE(MQTT_PROPERTY(0x01),
      MQTT_PROPERTY(0x02),
      MQTT_PROPERTY(0x12),
      MQTT_PROPERTY(0x13),
      MQTT_PROPERTY(0x15),
      MQTT_PROPERTY(0x21),
      MQTT_PROPERTY(0x23),
      MQTT_PROPERTY(0x24),
      MQTT_PROPERTY(0x27));
  properties.present = present;
  properties.payload_format_indicator = 1;
  properties.message_expiry_interval = 1;
  properties.assigned_client_identifier = utf8("id");
  properties.server_keep_alive = 1;
  properties.authentication_method = utf8("m");
  properties.receive_maximum = 1;
  properties.topic_alias = 1;
  properties.maximum_qos = 1;
  properties.maximum_packet_size = 100;
  EndpointPtr endpoint = sender(client);

  Encoded encoded = encode(*endpoint, disconnect(0x80, &properties));

  INFO((client ? "client" : "server") << ", present " << present);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 DISCONNECT: the sender cannot encode anything after a DISCONNECT [MQTT-3.14.4-1]",
    "[v5][disconnect][encoder]") {
  bool client = GENERATE(false, true);
  EndpointPtr endpoint = sender(client);
  REQUIRE(encode(*endpoint, disconnect(0x00)).result == MQTT_RESULT_DONE);
  int which = GENERATE(0, 1, 2);
  mqtt_publish_message publish{};
  publish.topic_name = utf8("t");
  publish.payload = payload_of("x");
  mqtt_message ping = message_of(client ? MQTT_PACKET_TYPE_PINGREQ : MQTT_PACKET_TYPE_PINGRESP);
  mqtt_message next = which == 0 ? message_of(publish) : which == 1 ? disconnect(0x00) : ping;

  Encoded encoded = encode(*endpoint, next);

  INFO((client ? "client" : "server") << ", packet type " << next.type);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the sender closes the connection and decodes nothing after a DISCONNECT "
          "[MQTT-3.14.4-2]",
    "[v5][disconnect][encoder]") {
  bool client = GENERATE(false, true);
  EndpointPtr endpoint = sender(client);
  Bytes incoming = client ? hex("d0 00") : hex("c0 00");

  Encoded encoded = encode(*endpoint, disconnect(0x00));
  Decoded decoded = decode(*endpoint, incoming);

  INFO((client ? "client" : "server"));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(decoded.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(decoded.consumed == 0);
  REQUIRE(decoded.events.empty());
}

TEST_CASE("v5 DISCONNECT: the server cannot encode a DISCONNECT before CONNACK [MQTT-3.14.0-1]",
    "[v5][disconnect][encoder]") {
  Bytes connect = GENERATE(connect_v5(), connect_v5(props(prop_str(0x15, "SCRAM"))));
  uint8_t code = GENERATE(0x00, 0x80, 0x87);
  EndpointPtr server = server_after(connect);

  Encoded encoded = encode(*server, disconnect(code));

  INFO("connect " << to_hex(connect) << ", reason code " << int(code));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 DISCONNECT: the server cannot encode a DISCONNECT after a refusing CONNACK [MQTT-3.14.0-1]",
    "[v5][disconnect][encoder]") {
  mqtt_connack_message connack = connack_message();
  connack.reason_code = 0x80;
  EndpointPtr server = server_after(connect_v5());
  REQUIRE(encode(*server, message_of(connack)).result == MQTT_RESULT_DONE);

  Encoded encoded = encode(*server, disconnect(0x80));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the client encodes a DISCONNECT before CONNACK", "[v5][disconnect][encoder]") {
  EndpointPtr client = client_after(connect_message(5));

  Encoded encoded = encode(*client, disconnect(0x00));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("e0 00"));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 DISCONNECT: the server cannot encode a Reason String that makes the DISCONNECT larger than the "
          "client's Maximum Packet Size [MQTT-3.14.2-3]",
    "[v5][disconnect][encoder]") {
  /* With the Reason String, the DISCONNECT is 10 bytes. */
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("abc");
  EndpointPtr server = connected_server(connect_v5(props(prop_u32(0x27, 9))), connack_message());

  Encoded encoded = encode(*server, disconnect(0x80, &properties));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 DISCONNECT: the server encodes a Reason String when the DISCONNECT equals the client's Maximum "
          "Packet Size [MQTT-3.14.2-3]",
    "[v5][disconnect][encoder]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("abc");
  EndpointPtr server = connected_server(connect_v5(props(prop_u32(0x27, 10))), connack_message());

  Encoded encoded = encode(*server, disconnect(0x80, &properties));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("e0 08 80 06 1f 00 03 61 62 63"));
}

TEST_CASE("v5 DISCONNECT: the server cannot encode a User Property that makes the DISCONNECT larger than the "
          "client's Maximum Packet Size [MQTT-3.14.2-4]",
    "[v5][disconnect][encoder]") {
  /* With the User Property, the DISCONNECT is 11 bytes. */
  const mqtt_user_property users[] = { { utf8("k"), utf8("v") } };
  mqtt_properties properties{};
  properties.user_properties = users;
  properties.user_properties_count = 1;
  EndpointPtr server = connected_server(connect_v5(props(prop_u32(0x27, 10))), connack_message());

  Encoded encoded = encode(*server, disconnect(0x80, &properties));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 DISCONNECT: the server encodes a User Property when the DISCONNECT equals the client's Maximum "
          "Packet Size [MQTT-3.14.2-4]",
    "[v5][disconnect][encoder]") {
  const mqtt_user_property users[] = { { utf8("k"), utf8("v") } };
  mqtt_properties properties{};
  properties.user_properties = users;
  properties.user_properties_count = 1;
  EndpointPtr server = connected_server(connect_v5(props(prop_u32(0x27, 11))), connack_message());

  Encoded encoded = encode(*server, disconnect(0x80, &properties));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("e0 09 80 07 26 00 01 6b 00 01 76"));
}

TEST_CASE("v5 DISCONNECT: the client cannot encode a Reason String or User Property that makes the DISCONNECT "
          "larger than the server's Maximum Packet Size [MQTT-3.14.2-3] [MQTT-3.14.2-4]",
    "[v5][disconnect][encoder]") {
  const mqtt_user_property users[] = { { utf8("k"), utf8("v") } };
  mqtt_properties reason{};
  reason.present = MQTT_PROPERTY(0x1F);
  reason.reason_string = utf8("abc");
  mqtt_properties user{};
  user.user_properties = users;
  user.user_properties_count = 1;
  bool reason_string = GENERATE(true, false);
  /* The DISCONNECT is 10 bytes with the Reason String and 11 bytes with the User Property. */
  uint32_t maximum = reason_string ? 9 : 10;
  EndpointPtr client = client_connected_with(nullptr, connack_v5(props(prop_u32(0x27, maximum))));

  Encoded encoded = encode(*client, disconnect(0x80, reason_string ? &reason : &user));

  INFO((reason_string ? "Reason String" : "User Property"));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 DISCONNECT: the client encodes a DISCONNECT equal to the server's Maximum Packet Size "
          "[MQTT-3.14.2-3]",
    "[v5][disconnect][encoder]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("abc");
  EndpointPtr client = client_connected_with(nullptr, connack_v5(props(prop_u32(0x27, 10))));

  Encoded encoded = encode(*client, disconnect(0x80, &properties));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("e0 08 80 06 1f 00 03 61 62 63"));
}
