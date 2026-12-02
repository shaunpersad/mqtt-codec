#include "../../_support/harness.h"

#include <catch_amalgamated.hpp>

using Events = std::vector<std::string>;

namespace {

const Bytes METHOD = prop_str(0x15, "SCRAM");
const std::string METHOD_EVENT = "property authentication_method=\"SCRAM\"";

/* Values that the Authenticate Reason Code table does not list. */
const std::vector<int> INVALID_CODES = { 0x01, 0x04, 0x10, 0x17, 0x1A, 0x80, 0x82, 0x87, 0x8C, 0xFF };

mqtt_properties method_properties(const char *name) {
  mqtt_properties p{};
  p.present = MQTT_PROPERTY(0x15);
  p.authentication_method = utf8(name);
  return p;
}

const mqtt_properties SCRAM = method_properties("SCRAM");

/* A CONNECT with the Authentication Method "SCRAM". */
const Bytes ENHANCED_CONNECT = connect_v5(props(METHOD));

mqtt_connect_message enhanced_connect() {
  mqtt_connect_message connect = connect_message(5);
  connect.properties = &SCRAM;
  return connect;
}

mqtt_connack_message enhanced_connack() {
  mqtt_connack_message connack = connack_message();
  connack.properties = &SCRAM;
  return connack;
}

Bytes auth(uint8_t reason_code, const Bytes &properties) {
  return packet(0xF0, u8(reason_code) + props(properties));
}

mqtt_message auth_message(uint8_t reason_code, const mqtt_properties *properties) {
  return message_of(MQTT_PACKET_TYPE_AUTH, mqtt_reason_message{ reason_code, properties });
}

std::string auth_end(int reason_code) {
  return "auth_end reason_code=" + reason_hex(reason_code);
}

std::string properties_begin(const Bytes &properties) {
  return "auth_properties_begin length=" + std::to_string(properties.size());
}

/* Each side, after a CONNECT with an Authentication Method and before the CONNACK. */
const Factory a_connecting_client = [] {
  return client_after(enhanced_connect());
};
const Factory a_connecting_server = [] {
  return server_after(ENHANCED_CONNECT);
};

/* Each side, after a CONNECT and a CONNACK with the same Authentication Method. */
const Factory a_connected_client = [] {
  return connected_client(enhanced_connect(), connack_v5(props(METHOD)));
};
const Factory a_connected_server = [] {
  return connected_server(ENHANCED_CONNECT, enhanced_connack());
};

/* A client that started a re-authentication, so the server can answer with AUTH 0x00 or 0x18. */
const Factory a_reauthenticating_client = [] {
  EndpointPtr client = a_connected_client();
  REQUIRE(encode(*client, auth_message(0x19, &SCRAM)).result == MQTT_RESULT_DONE);
  return client;
};

/* A server that answered the CONNECT with AUTH 0x18, so the client can answer with AUTH 0x18. */
const Factory a_challenging_server = [] {
  EndpointPtr server = a_connecting_server();
  REQUIRE(encode(*server, auth_message(0x18, &SCRAM)).result == MQTT_RESULT_DONE);
  return server;
};

/* A connected server that received Re-authenticate and answered with AUTH 0x18, so the client can answer. */
const Factory a_reauthenticating_server = [] {
  EndpointPtr server = a_connected_server();
  REQUIRE(decode(*server, auth(0x19, METHOD)).result == MQTT_RESULT_DONE);
  REQUIRE(encode(*server, auth_message(0x18, &SCRAM)).result == MQTT_RESULT_DONE);
  server->recorder.events.clear();
  return server;
};

/* A client that received AUTH 0x18 after its CONNECT, so it can answer with AUTH 0x18. */
const Factory a_challenged_client = [] {
  EndpointPtr client = a_connecting_client();
  REQUIRE(decode(*client, auth(0x18, METHOD)).result == MQTT_RESULT_DONE);
  client->recorder.events.clear();
  return client;
};

/* Each side, in the state where the peer can send AUTH 0x18. */
Factory receiver(bool client) {
  return client ? a_connecting_client : a_challenging_server;
}

/* Each side, in the state where it can send AUTH 0x18. */
EndpointPtr sender(bool client) {
  return client ? a_challenged_client() : a_connecting_server();
}

/* A connected side whose peer announced this Maximum Packet Size. The server has received a Re-authenticate, so
 * it can answer with AUTH 0x18. */
EndpointPtr connected_with_peer_maximum(bool client, uint32_t maximum) {
  if (client) {
    return connected_client(enhanced_connect(), connack_v5(props(METHOD + prop_u32(0x27, maximum))));
  }
  EndpointPtr server = connected_server(connect_v5(props(METHOD + prop_u32(0x27, maximum))), enhanced_connack());
  REQUIRE(decode(*server, auth(0x19, METHOD)).result == MQTT_RESULT_DONE);
  return server;
}

} // namespace

/**
 * DECODER
 */

TEST_CASE(
    "v5 AUTH: the server decodes an AUTH with Continue authentication from the client [MQTT-3.15.2-1]", "[v5][auth][decoder]") {
  Bytes properties = METHOD + prop_bin(0x16, raw("client-final"));

  Decoded result = decode_checked(a_challenging_server, auth(0x18, properties));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == properties.size() + 4);
  REQUIRE(result.events == Events{ "auth_begin",
                               properties_begin(properties),
                               METHOD_EVENT,
                               "property authentication_data=\"client-final\"",
                               auth_end(0x18) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE(
    "v5 AUTH: the client decodes an AUTH with Continue authentication from the server [MQTT-3.15.2-1]", "[v5][auth][decoder]") {
  Bytes properties = METHOD + prop_bin(0x16, hex("00 01 ff"));

  Decoded result = decode_checked(a_connecting_client, auth(0x18, properties));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == properties.size() + 4);
  REQUIRE(result.events == Events{ "auth_begin",
                               properties_begin(properties),
                               METHOD_EVENT,
                               "property authentication_data=\"\\x00\\x01\\xff\"",
                               auth_end(0x18) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 AUTH: the server decodes an AUTH with Re-authenticate from the client [MQTT-3.15.2-1]", "[v5][auth][decoder]") {
  Decoded result = decode_checked(a_connected_server, auth(0x19, METHOD));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "auth_begin", properties_begin(METHOD), METHOD_EVENT, auth_end(0x19) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 AUTH: the client decodes an AUTH with Success from the server [MQTT-3.15.2-1]", "[v5][auth][decoder]") {
  Decoded result = decode_checked(a_reauthenticating_client, auth(0x00, METHOD));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "auth_begin", properties_begin(METHOD), METHOD_EVENT, auth_end(0x00) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 AUTH: the client rejects an AUTH with Remaining Length 0, which has no Authentication Method "
          "[MQTT-4.12.0-5]",
    "[v5][auth][decoder]") {
  Decoded result = decode_checked(a_reauthenticating_client, hex("f0 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "auth_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 AUTH: the server rejects an AUTH with Remaining Length 0 [MQTT-4.12.0-5]", "[v5][auth][decoder]") {
  Factory server = GENERATE(a_challenging_server, a_reauthenticating_server);

  Decoded result = decode_checked(server, hex("f0 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "auth_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 AUTH: the client and the server reject set fixed header flags [MQTT-3.15.1-1]", "[v5][auth][decoder]") {
  bool client = GENERATE(false, true);
  uint8_t first_byte = GENERATE(0xF1, 0xF2, 0xF4, 0xF8, 0xFF);
  Bytes bytes = auth(0x18, METHOD);
  bytes[0] = first_byte;

  Decoded result = decode_checked(receiver(client), bytes);

  INFO((client ? "client" : "server") << ", first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 AUTH: the server rejects Success, which only a server sends [MQTT-3.15.2-1]", "[v5][auth][decoder]") {
  Factory server = GENERATE(a_challenging_server, a_reauthenticating_server);

  Decoded result = decode_checked(server, auth(0x00, METHOD));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "auth_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 AUTH: the client rejects Re-authenticate, which only a client sends [MQTT-3.15.2-1]", "[v5][auth][decoder]") {
  Factory client = GENERATE(a_connecting_client, a_reauthenticating_client);

  Decoded result = decode_checked(client, auth(0x19, METHOD));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "auth_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "v5 AUTH: the client and the server reject a Reason Code that AUTH does not allow [MQTT-3.15.2-1]", "[v5][auth][decoder]") {
  bool client = GENERATE(false, true);
  int code = GENERATE(from_range(INVALID_CODES));

  Decoded result = decode_checked(receiver(client), auth(static_cast<uint8_t>(code), METHOD));

  INFO((client ? "client" : "server") << ", reason code " << reason_hex(code));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "auth_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 AUTH: the client and the server reject an AUTH with properties but no Authentication Method "
          "[MQTT-4.12.0-5]",
    "[v5][auth][decoder]") {
  bool client = GENERATE(false, true);
  Bytes properties;
  Events property_events;
  std::tie(properties, property_events) = GENERATE(table<Bytes, Events>({
      { {}, {} },
      { prop_bin(0x16, raw("d")), { "property authentication_data=\"d\"" } },
      { prop_str(0x1F, "why"), { "property reason_string=\"why\"" } },
      { prop_user("k", "v"), { "property user_property=\"k\"=\"v\"" } },
  }));

  Decoded result = decode_checked(receiver(client), auth(0x18, properties));

  Events expected = { "auth_begin", properties_begin(properties) };
  expected.insert(expected.end(), property_events.begin(), property_events.end());
  INFO((client ? "client" : "server") << ", properties " << to_hex(properties));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == expected);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 AUTH: the server accepts Authentication Data before the Authentication Method", "[v5][auth][decoder]") {
  Bytes properties = prop_bin(0x16, raw("d")) + METHOD;

  Decoded result = decode_checked(a_challenging_server, auth(0x18, properties));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(
      result.events ==
      Events{ "auth_begin", properties_begin(properties), "property authentication_data=\"d\"", METHOD_EVENT, auth_end(0x18) });
}

TEST_CASE("v5 AUTH: the client and the server reject the Authentication Method repeated", "[v5][auth][decoder]") {
  bool client = GENERATE(false, true);
  Bytes properties = METHOD + METHOD;

  Decoded result = decode_checked(receiver(client), auth(0x18, properties));

  INFO((client ? "client" : "server"));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "auth_begin", properties_begin(properties), METHOD_EVENT });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 AUTH: the client and the server reject Authentication Data or a Reason String repeated", "[v5][auth][decoder]") {
  bool client = GENERATE(false, true);
  Bytes property;
  std::string first_event;
  std::tie(property, first_event) = GENERATE(table<Bytes, std::string>({
      { prop_bin(0x16, raw("d")), "property authentication_data=\"d\"" },
      { prop_str(0x1F, "r"), "property reason_string=\"r\"" },
  }));
  Bytes properties = METHOD + property + property;

  Decoded result = decode_checked(receiver(client), auth(0x18, properties));

  INFO((client ? "client" : "server") << ", property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "auth_begin", properties_begin(properties), METHOD_EVENT, first_event });
}

TEST_CASE("v5 AUTH: the client and the server decode a Reason String and User Properties in order", "[v5][auth][decoder]") {
  bool client = GENERATE(false, true);
  Bytes properties = METHOD + prop_str(0x1F, "step 2") + prop_user("a", "1") + prop_user("a", "2");

  Decoded result = decode_checked(receiver(client), auth(0x18, properties));

  INFO((client ? "client" : "server"));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "auth_begin",
                               properties_begin(properties),
                               METHOD_EVENT,
                               "property reason_string=\"step 2\"",
                               "property user_property=\"a\"=\"1\"",
                               "property user_property=\"a\"=\"2\"",
                               auth_end(0x18) });
}

TEST_CASE("v5 AUTH: the client and the server reject a property that AUTH does not allow", "[v5][auth][decoder]") {
  bool client = GENERATE(false, true);
  Bytes property = GENERATE(prop_byte(0x01, 0),
      prop_u32(0x02, 1),
      prop_str(0x03, "t"),
      prop_str(0x08, "t"),
      prop_bin(0x09, raw("c")),
      prop_vbi(0x0B, 1),
      prop_u32(0x11, 1),
      prop_str(0x12, "id"),
      prop_u16(0x13, 1),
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
  Bytes properties = METHOD + property;

  Decoded result = decode_checked(receiver(client), auth(0x18, properties));

  INFO((client ? "client" : "server") << ", property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "auth_begin", properties_begin(properties), METHOD_EVENT });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 AUTH: the server rejects a Property Length that does not match the packet", "[v5][auth][decoder]") {
  Bytes bytes = GENERATE(hex("f0 02 18 09 15 00 05 53 43 52 41 4d"), packet(0xF0, u8(0x18) + props(METHOD) + hex("00")));

  Decoded result = decode_checked(a_challenging_server, bytes);

  INFO("bytes " << to_hex(bytes));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "v5 AUTH: the client rejects an AUTH when its CONNECT had no Authentication Method [MQTT-4.12.0-6]", "[v5][auth][decoder]") {
  Factory client = GENERATE(Factory([] {
    return client_after(connect_message(5));
  }),
      Factory([] {
        return connected_client(5);
      }));
  Bytes properties = GENERATE(as<Bytes>{}, METHOD, Bytes{});

  Decoded result = decode_checked(client, auth(0x18, properties));

  INFO("properties " << to_hex(properties));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "v5 AUTH: the server rejects an AUTH when the CONNECT had no Authentication Method [MQTT-4.12.0-7]", "[v5][auth][decoder]") {
  Factory server = GENERATE(Factory([] {
    return server_after(connect_v5());
  }),
      Factory([] {
        return connected_server(5);
      }));
  uint8_t code = GENERATE(0x18, 0x19);

  Decoded result = decode_checked(server, auth(code, METHOD));

  INFO("reason code " << int(code));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

/**
 * ENCODER
 */

TEST_CASE("v5 AUTH: the client encodes an AUTH with Continue authentication [MQTT-3.15.2-1]", "[v5][auth][encoder]") {
  mqtt_properties properties = SCRAM;
  properties.present |= MQTT_PROPERTY(0x16);
  properties.authentication_data = binary("client-final");
  EndpointPtr client = a_challenged_client();

  Encoded encoded = encode(*client, auth_message(0x18, &properties));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("f0 19 18 17 15 00 05 53 43 52 41 4d 16 00 0c") + raw("client-final"));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 AUTH: the server encodes an AUTH with Continue authentication [MQTT-3.15.2-1]", "[v5][auth][encoder]") {
  mqtt_properties properties = SCRAM;
  properties.present |= MQTT_PROPERTY(0x16);
  properties.authentication_data = binary("server-first");
  EndpointPtr server = a_connecting_server();

  Encoded encoded = encode(*server, auth_message(0x18, &properties));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == auth(0x18, METHOD + prop_bin(0x16, raw("server-first"))));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 AUTH: the client encodes Re-authenticate and the server encodes Success after CONNACK "
          "[MQTT-3.15.2-1]",
    "[v5][auth][encoder]") {
  EndpointPtr client = a_connected_client();
  EndpointPtr server = a_connected_server();

  Encoded reauthenticate = encode(*client, auth_message(0x19, &SCRAM));
  Decoded received = decode(*server, reauthenticate.bytes);
  Encoded success = encode(*server, auth_message(0x00, &SCRAM));

  REQUIRE(reauthenticate.result == MQTT_RESULT_DONE);
  REQUIRE(reauthenticate.bytes == auth(0x19, METHOD));
  REQUIRE(received.result == MQTT_RESULT_DONE);
  REQUIRE(received.events == Events{ "auth_begin", properties_begin(METHOD), METHOD_EVENT, auth_end(0x19) });
  REQUIRE(success.result == MQTT_RESULT_DONE);
  REQUIRE(success.bytes == auth(0x00, METHOD));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 AUTH: the encoder cannot encode an AUTH without an Authentication Method [MQTT-4.12.0-5]", "[v5][auth][encoder]") {
  bool client = GENERATE(false, true);
  mqtt_properties empty{};
  mqtt_properties data_only{};
  data_only.present = MQTT_PROPERTY(0x16);
  data_only.authentication_data = binary("d");
  int which = GENERATE(0, 1, 2);
  const mqtt_properties *properties = which == 0 ? nullptr : which == 1 ? &empty : &data_only;
  EndpointPtr endpoint = sender(client);

  Encoded encoded = encode(*endpoint, auth_message(0x18, properties));

  INFO((client ? "client" : "server") << ", case " << which);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 AUTH: the server cannot encode Success with no properties [MQTT-4.12.0-5]", "[v5][auth][encoder]") {
  EndpointPtr server = a_connected_server();
  REQUIRE(decode(*server, auth(0x19, METHOD)).result == MQTT_RESULT_DONE);

  Encoded encoded = encode(*server, auth_message(0x00, nullptr));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 AUTH: the client cannot encode Success, which only a server sends [MQTT-3.15.2-1]", "[v5][auth][encoder]") {
  Factory client = GENERATE(a_connecting_client, a_connected_client);
  EndpointPtr endpoint = client();
  mqtt_codec_connection_state before = endpoint->codec.connection_state;

  Encoded encoded = encode(*endpoint, auth_message(0x00, &SCRAM));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(endpoint->codec.connection_state == before);
}

TEST_CASE("v5 AUTH: the server cannot encode Re-authenticate, which only a client sends [MQTT-3.15.2-1]", "[v5][auth][encoder]") {
  Factory server = GENERATE(a_connecting_server, a_connected_server);
  EndpointPtr endpoint = server();
  mqtt_codec_connection_state before = endpoint->codec.connection_state;

  Encoded encoded = encode(*endpoint, auth_message(0x19, &SCRAM));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(endpoint->codec.connection_state == before);
}

TEST_CASE("v5 AUTH: the encoder cannot encode a Reason Code that AUTH does not allow [MQTT-3.15.2-1]", "[v5][auth][encoder]") {
  bool client = GENERATE(false, true);
  int code = GENERATE(from_range(INVALID_CODES));
  EndpointPtr endpoint = sender(client);

  Encoded encoded = encode(*endpoint, auth_message(static_cast<uint8_t>(code), &SCRAM));

  INFO((client ? "client" : "server") << ", reason code " << reason_hex(code));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 AUTH: the encoder cannot encode a property that AUTH does not allow", "[v5][auth][encoder]") {
  bool client = GENERATE(false, true);
  uint64_t extra = GENERATE(MQTT_PROPERTY(0x01),
      MQTT_PROPERTY(0x11),
      MQTT_PROPERTY(0x12),
      MQTT_PROPERTY(0x1C),
      MQTT_PROPERTY(0x21),
      MQTT_PROPERTY(0x23),
      MQTT_PROPERTY(0x27));
  mqtt_properties properties = SCRAM;
  properties.present |= extra;
  properties.payload_format_indicator = 1;
  properties.session_expiry_interval = 1;
  properties.assigned_client_identifier = utf8("id");
  properties.server_reference = utf8("s");
  properties.receive_maximum = 1;
  properties.topic_alias = 1;
  properties.maximum_packet_size = 100;
  EndpointPtr endpoint = sender(client);

  Encoded encoded = encode(*endpoint, auth_message(0x18, &properties));

  INFO((client ? "client" : "server") << ", extra " << extra);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 AUTH: the encoder writes a Reason String and User Properties in order", "[v5][auth][encoder]") {
  bool client = GENERATE(false, true);
  const mqtt_user_property users[] = { { utf8("b"), utf8("1") }, { utf8("a"), utf8("2") } };
  mqtt_properties properties = SCRAM;
  properties.present |= MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("step");
  properties.user_properties = users;
  properties.user_properties_count = 2;
  EndpointPtr endpoint = sender(client);

  Encoded encoded = encode(*endpoint, auth_message(0x18, &properties));

  INFO((client ? "client" : "server"));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == auth(0x18, METHOD + prop_str(0x1F, "step") + prop_user("b", "1") + prop_user("a", "2")));
}

TEST_CASE("v5 AUTH: the server cannot encode an AUTH when the CONNECT had no Authentication Method "
          "[MQTT-4.12.0-6]",
    "[v5][auth][encoder]") {
  Factory server = GENERATE(Factory([] {
    return server_after(connect_v5());
  }),
      Factory([] {
        return connected_server(5);
      }));
  EndpointPtr endpoint = server();
  mqtt_codec_connection_state before = endpoint->codec.connection_state;

  Encoded encoded = encode(*endpoint, auth_message(0x18, &SCRAM));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(endpoint->codec.connection_state == before);
}

TEST_CASE("v5 AUTH: the client cannot encode an AUTH when its CONNECT had no Authentication Method "
          "[MQTT-4.12.0-7]",
    "[v5][auth][encoder]") {
  Factory client = GENERATE(Factory([] {
    return client_after(connect_message(5));
  }),
      Factory([] {
        return connected_client(5);
      }));
  uint8_t code = GENERATE(0x18, 0x19);
  EndpointPtr endpoint = client();
  mqtt_codec_connection_state before = endpoint->codec.connection_state;

  Encoded encoded = encode(*endpoint, auth_message(code, &SCRAM));

  INFO("reason code " << int(code));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(endpoint->codec.connection_state == before);
}

TEST_CASE("v5 AUTH: the encoder cannot encode a Reason String that makes the AUTH larger than the peer's Maximum "
          "Packet Size [MQTT-3.15.2-2]",
    "[v5][auth][encoder]") {
  /* With the Authentication Method and the Reason String, the AUTH is 18 bytes. */
  bool client = GENERATE(false, true);
  mqtt_properties properties = SCRAM;
  properties.present |= MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("abc");
  EndpointPtr endpoint = connected_with_peer_maximum(client, 17);

  Encoded encoded = encode(*endpoint, auth_message(client ? 0x19 : 0x18, &properties));

  INFO((client ? "client" : "server"));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 AUTH: the encoder writes a Reason String when the AUTH equals the peer's Maximum Packet Size "
          "[MQTT-3.15.2-2]",
    "[v5][auth][encoder]") {
  bool client = GENERATE(false, true);
  mqtt_properties properties = SCRAM;
  properties.present |= MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("abc");
  EndpointPtr endpoint = connected_with_peer_maximum(client, 18);
  uint8_t code = client ? 0x19 : 0x18;

  Encoded encoded = encode(*endpoint, auth_message(code, &properties));

  INFO((client ? "client" : "server"));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("f0 10") + u8(code) + hex("0e 15 00 05 53 43 52 41 4d 1f 00 03 61 62 63"));
}

TEST_CASE("v5 AUTH: the encoder cannot encode a User Property that makes the AUTH larger than the peer's Maximum "
          "Packet Size [MQTT-3.15.2-3]",
    "[v5][auth][encoder]") {
  /* With the Authentication Method and the User Property, the AUTH is 19 bytes. */
  bool client = GENERATE(false, true);
  const mqtt_user_property users[] = { { utf8("k"), utf8("v") } };
  mqtt_properties properties = SCRAM;
  properties.user_properties = users;
  properties.user_properties_count = 1;
  EndpointPtr endpoint = connected_with_peer_maximum(client, 18);

  Encoded encoded = encode(*endpoint, auth_message(client ? 0x19 : 0x18, &properties));

  INFO((client ? "client" : "server"));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 AUTH: the encoder writes a User Property when the AUTH equals the peer's Maximum Packet Size "
          "[MQTT-3.15.2-3]",
    "[v5][auth][encoder]") {
  bool client = GENERATE(false, true);
  const mqtt_user_property users[] = { { utf8("k"), utf8("v") } };
  mqtt_properties properties = SCRAM;
  properties.user_properties = users;
  properties.user_properties_count = 1;
  EndpointPtr endpoint = connected_with_peer_maximum(client, 19);
  uint8_t code = client ? 0x19 : 0x18;

  Encoded encoded = encode(*endpoint, auth_message(code, &properties));

  INFO((client ? "client" : "server"));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("f0 11") + u8(code) + hex("0f 15 00 05 53 43 52 41 4d 26 00 01 6b 00 01 76"));
}
