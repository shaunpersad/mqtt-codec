#include "../../_support/harness.h"

#include <catch_amalgamated.hpp>

using Events = std::vector<std::string>;

namespace {

const Bytes METHOD = prop_str(0x15, "SCRAM");
const std::string METHOD_EVENT = "property authentication_method=\"SCRAM\"";

/* Methods that differ from "SCRAM" in content, case, or length. */
const std::vector<std::string> OTHER_METHODS = { "OTHER", "scram", "SCRAM-SHA-1", "SCRA", "" };

mqtt_properties method_properties(const char *name) {
  mqtt_properties p{};
  p.present = MQTT_PROPERTY(0x15);
  p.authentication_method = utf8(name);
  return p;
}

/* The method "SCRAM" with this Authentication Data. */
mqtt_properties scram_with_data(const char *data) {
  mqtt_properties p = method_properties("SCRAM");
  p.present |= MQTT_PROPERTY(0x16);
  p.authentication_data = binary(data);
  return p;
}

const mqtt_properties SCRAM = method_properties("SCRAM");

const Bytes ENHANCED_CONNECT = connect_v5(props(METHOD));

mqtt_connect_message enhanced_connect(const mqtt_properties *properties = &SCRAM) {
  mqtt_connect_message connect = connect_message(5);
  connect.properties = properties;
  return connect;
}

mqtt_connack_message connack_with(const mqtt_properties *properties, uint8_t reason_code = 0x00) {
  mqtt_connack_message connack = connack_message();
  connack.reason_code = reason_code;
  connack.properties = properties;
  return connack;
}

Bytes auth(uint8_t reason_code, const Bytes &properties) {
  return packet(0xF0, u8(reason_code) + props(properties));
}

mqtt_message auth_message(uint8_t reason_code, const mqtt_properties *properties) {
  return message_of(MQTT_PACKET_TYPE_AUTH, mqtt_reason_message{ reason_code, properties });
}

std::string length_event(const std::string &name, const Bytes &properties) {
  return name + "_properties_begin length=" + std::to_string(properties.size());
}

const Factory a_connecting_client = [] {
  return client_after(enhanced_connect());
};
const Factory a_connecting_server = [] {
  return server_after(ENHANCED_CONNECT);
};

/* A server that answered the CONNECT with AUTH 0x18. */
const Factory a_challenging_server = [] {
  EndpointPtr server = a_connecting_server();
  REQUIRE(encode(*server, auth_message(0x18, &SCRAM)).result == MQTT_RESULT_DONE);
  return server;
};

/* A client that received AUTH 0x18 after its CONNECT. */
const Factory a_challenged_client = [] {
  EndpointPtr client = a_connecting_client();
  REQUIRE(decode(*client, auth(0x18, METHOD)).result == MQTT_RESULT_DONE);
  client->recorder.events.clear();
  return client;
};

const Factory a_connected_client = [] {
  return connected_client(enhanced_connect(), connack_v5(props(METHOD)));
};
const Factory a_connected_server = [] {
  return connected_server(ENHANCED_CONNECT, connack_with(&SCRAM));
};

Pair enhanced_pair() {
  return connected_pair(enhanced_connect(), connack_with(&SCRAM));
}

} // namespace

TEST_CASE("v5 enhanced authentication: a client and a server complete a challenge and response [MQTT-4.12.0-2] "
          "[MQTT-4.12.0-3] [MQTT-4.12.0-5]",
    "[v5][enhanced_authentication][encoder][decoder]") {
  EndpointPtr client = new_client();
  EndpointPtr server = new_server();
  mqtt_properties client_first = scram_with_data("client-first");
  mqtt_properties server_first = scram_with_data("server-first");
  mqtt_properties client_final = scram_with_data("client-final");
  mqtt_properties server_final = scram_with_data("server-final");
  Bytes client_first_properties = METHOD + prop_bin(0x16, raw("client-first"));
  Bytes server_first_properties = METHOD + prop_bin(0x16, raw("server-first"));
  Bytes client_final_properties = METHOD + prop_bin(0x16, raw("client-final"));
  Bytes server_final_properties = METHOD + prop_bin(0x16, raw("server-final"));

  Encoded connect = encode(*client, message_of(enhanced_connect(&client_first)));
  Decoded connect_received = decode(*server, connect.bytes);
  Encoded challenge = encode(*server, auth_message(0x18, &server_first));
  Decoded challenge_received = decode(*client, challenge.bytes);
  Encoded response = encode(*client, auth_message(0x18, &client_final));
  Decoded response_received = decode(*server, response.bytes);
  Encoded connack = encode(*server, message_of(connack_with(&server_final)));
  Decoded connack_received = decode(*client, connack.bytes);

  REQUIRE(connect.bytes == connect_v5(props(client_first_properties)));
  REQUIRE(connect_received.result == MQTT_RESULT_DONE);
  REQUIRE(connect_received.events == Events{ "connect_begin",
                                         length_event("connect", client_first_properties),
                                         METHOD_EVENT,
                                         "property authentication_data=\"client-first\"",
                                         "client_identifier=\"client\"",
                                         "connect_end protocol_version=5 clean_start=1 will=0 will_qos=0 "
                                         "will_retain=0 username=0 password=0 keep_alive=60" });
  REQUIRE(challenge.bytes == auth(0x18, server_first_properties));
  REQUIRE(challenge_received.result == MQTT_RESULT_DONE);
  REQUIRE(challenge_received.events == Events{ "auth_begin",
                                           length_event("auth", server_first_properties),
                                           METHOD_EVENT,
                                           "property authentication_data=\"server-first\"",
                                           "auth_end reason_code=0x18" });
  REQUIRE(response.bytes == auth(0x18, client_final_properties));
  REQUIRE(response_received.result == MQTT_RESULT_DONE);
  REQUIRE(response_received.events == Events{ "auth_begin",
                                          length_event("auth", client_final_properties),
                                          METHOD_EVENT,
                                          "property authentication_data=\"client-final\"",
                                          "auth_end reason_code=0x18" });
  REQUIRE(connack.bytes == connack_v5(props(server_final_properties)));
  REQUIRE(connack_received.result == MQTT_RESULT_DONE);
  REQUIRE(connack_received.events == Events{ "connack_begin",
                                         length_event("connack", server_final_properties),
                                         METHOD_EVENT,
                                         "property authentication_data=\"server-final\"",
                                         "connack_end session_present=0 reason_code=0x00" });
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 enhanced authentication: the sides exchange several AUTH packets before CONNACK [MQTT-4.12.0-2] "
          "[MQTT-4.12.0-3]",
    "[v5][enhanced_authentication][encoder][decoder]") {
  EndpointPtr client = new_client();
  EndpointPtr server = new_server();
  mqtt_properties token = scram_with_data("token");

  Decoded connect = send(*client, *server, message_of(enhanced_connect()));
  Decoded first_challenge = send(*server, *client, auth_message(0x18, &SCRAM));
  Decoded first_response = send(*client, *server, auth_message(0x18, &token));
  Decoded second_challenge = send(*server, *client, auth_message(0x18, &token));
  Decoded second_response = send(*client, *server, auth_message(0x18, &SCRAM));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
  Decoded connack = send(*server, *client, message_of(connack_with(&SCRAM)));

  REQUIRE(connect.result == MQTT_RESULT_DONE);
  REQUIRE(
      first_challenge.events == Events{ "auth_begin", length_event("auth", METHOD), METHOD_EVENT, "auth_end reason_code=0x18" });
  REQUIRE(first_response.result == MQTT_RESULT_DONE);
  REQUIRE(second_challenge.events.back() == "auth_end reason_code=0x18");
  REQUIRE(
      second_response.events == Events{ "auth_begin", length_event("auth", METHOD), METHOD_EVENT, "auth_end reason_code=0x18" });
  REQUIRE(connack.result == MQTT_RESULT_DONE);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 enhanced authentication: the server cannot encode AUTH Success before CONNACK [MQTT-4.12.0-2]",
    "[v5][enhanced_authentication][encoder]") {
  EndpointPtr server = a_connecting_server();

  Encoded encoded = encode(*server, auth_message(0x00, &SCRAM));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 enhanced authentication: the client rejects AUTH Success before CONNACK [MQTT-4.12.0-2]",
    "[v5][enhanced_authentication][decoder]") {
  Decoded result = decode_checked(a_connecting_client, auth(0x00, METHOD));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "auth_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 enhanced authentication: the client cannot encode Re-authenticate before CONNACK [MQTT-4.12.0-3]",
    "[v5][enhanced_authentication][encoder]") {
  EndpointPtr client = a_challenged_client();

  Encoded encoded = encode(*client, auth_message(0x19, &SCRAM));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 enhanced authentication: the server rejects Re-authenticate before CONNACK [MQTT-4.12.0-3]",
    "[v5][enhanced_authentication][decoder]") {
  Factory server = GENERATE(a_connecting_server, a_challenging_server);

  Decoded result = decode_checked(server, auth(0x19, METHOD));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "auth_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 enhanced authentication: the client rejects an AUTH with a different Authentication Method "
          "[MQTT-4.12.0-5]",
    "[v5][enhanced_authentication][decoder]") {
  std::string method = GENERATE(from_range(OTHER_METHODS));

  Decoded result = decode_checked(a_connecting_client, auth(0x18, prop_str(0x15, method)));

  INFO("method \"" << method << "\"");
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_BAD_AUTHENTICATION_METHOD);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 enhanced authentication: the server rejects an AUTH with a different Authentication Method "
          "[MQTT-4.12.0-5]",
    "[v5][enhanced_authentication][decoder]") {
  std::string method = GENERATE(from_range(OTHER_METHODS));

  Decoded result = decode_checked(a_challenging_server, auth(0x18, prop_str(0x15, method)));

  INFO("method \"" << method << "\"");
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_BAD_AUTHENTICATION_METHOD);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 enhanced authentication: the client and the server cannot encode an AUTH with a different "
          "Authentication Method [MQTT-4.12.0-5]",
    "[v5][enhanced_authentication][encoder]") {
  bool client = GENERATE(false, true);
  std::string method = GENERATE(from_range(OTHER_METHODS));
  mqtt_properties properties = method_properties("");
  properties.authentication_method = utf8(method);
  EndpointPtr endpoint = client ? a_challenged_client() : a_connecting_server();

  Encoded encoded = encode(*endpoint, auth_message(0x18, &properties));

  INFO((client ? "client" : "server") << ", method \"" << method << "\"");
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_BAD_AUTHENTICATION_METHOD);
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 enhanced authentication: the client rejects a successful CONNACK with a different Authentication "
          "Method [MQTT-4.12.0-5]",
    "[v5][enhanced_authentication][decoder]") {
  std::string method = GENERATE(from_range(OTHER_METHODS));

  Decoded result = decode_checked(a_challenged_client, connack_v5(props(prop_str(0x15, method))));

  INFO("method \"" << method << "\"");
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_BAD_AUTHENTICATION_METHOD);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 enhanced authentication: the server cannot encode a successful CONNACK with a different "
          "Authentication Method [MQTT-4.12.0-5]",
    "[v5][enhanced_authentication][encoder]") {
  std::string method = GENERATE(from_range(OTHER_METHODS));
  mqtt_properties properties = method_properties("");
  properties.authentication_method = utf8(method);
  EndpointPtr server = a_challenging_server();

  Encoded encoded = encode(*server, message_of(connack_with(&properties)));

  INFO("method \"" << method << "\"");
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_BAD_AUTHENTICATION_METHOD);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 enhanced authentication: the client rejects a successful CONNACK without the Authentication Method "
          "[MQTT-4.12.0-5]",
    "[v5][enhanced_authentication][decoder]") {
  Bytes properties;
  Events property_events;
  std::tie(properties, property_events) = GENERATE(table<Bytes, Events>({
      { {}, {} },
      { prop_bin(0x16, raw("server-final")), { "property authentication_data=\"server-final\"" } },
      { prop_str(0x1F, "ok"), { "property reason_string=\"ok\"" } },
  }));

  Decoded result = decode_checked(a_challenged_client, connack_v5(props(properties)));

  Events expected = { "connack_begin", length_event("connack", properties) };
  expected.insert(expected.end(), property_events.begin(), property_events.end());
  INFO("properties " << to_hex(properties));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == expected);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 enhanced authentication: the server cannot encode a successful CONNACK without the Authentication "
          "Method [MQTT-4.12.0-5]",
    "[v5][enhanced_authentication][encoder]") {
  mqtt_properties empty{};
  mqtt_properties data_only{};
  data_only.present = MQTT_PROPERTY(0x16);
  data_only.authentication_data = binary("server-final");
  int which = GENERATE(0, 1, 2);
  const mqtt_properties *properties = which == 0 ? nullptr : which == 1 ? &empty : &data_only;
  EndpointPtr server = a_challenging_server();

  Encoded encoded = encode(*server, message_of(connack_with(properties)));

  INFO("case " << which);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 enhanced authentication: the server refuses an unsupported Authentication Method and closes the "
          "connection [MQTT-4.12.0-1]",
    "[v5][enhanced_authentication][encoder][decoder]") {
  uint8_t code = GENERATE(0x8C, 0x87);
  EndpointPtr client = a_connecting_client();
  EndpointPtr server = a_connecting_server();

  Encoded connack = encode(*server, message_of(connack_with(nullptr, code)));
  Decoded received = decode(*client, connack.bytes);

  INFO("reason code " << int(code));
  REQUIRE(connack.result == MQTT_RESULT_DONE);
  REQUIRE(connack.bytes == connack_v5(props(), 0, code));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(received.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(received.events == Events{ "connack_begin",
                                 "connack_properties_begin length=0",
                                 "connack_end session_present=0 reason_code=" + reason_hex(code) });
  REQUIRE(received.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 enhanced authentication: the server rejects the authentication during the exchange and closes the "
          "connection [MQTT-4.12.0-4]",
    "[v5][enhanced_authentication][encoder][decoder]") {
  uint8_t code = GENERATE(0x80, 0x86, 0x87, 0x8C);
  bool with_method = GENERATE(false, true);
  EndpointPtr client = a_challenged_client();
  EndpointPtr server = a_challenging_server();
  REQUIRE(send(*client, *server, auth_message(0x18, &SCRAM)).result == MQTT_RESULT_DONE);

  Encoded connack = encode(*server, message_of(connack_with(with_method ? &SCRAM : nullptr, code)));
  Decoded received = decode(*client, connack.bytes);

  INFO("reason code " << int(code) << (with_method ? ", with the method" : ", without the method"));
  REQUIRE(connack.result == MQTT_RESULT_DONE);
  REQUIRE(connack.bytes == connack_v5(props(with_method ? METHOD : Bytes{}), 0, code));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(received.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(received.events.back() == "connack_end session_present=0 reason_code=" + reason_hex(code));
  REQUIRE(received.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 enhanced authentication: the client rejects an Authentication Method in the CONNACK when its "
          "CONNECT had none [MQTT-4.12.0-6]",
    "[v5][enhanced_authentication][decoder]") {
  Factory client = [] {
    return client_after(connect_message(5));
  };
  Bytes properties = GENERATE(as<Bytes>{}, METHOD, prop_bin(0x16, raw("d")));

  Decoded result = decode_checked(client, connack_v5(props(properties)));

  INFO("properties " << to_hex(properties));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "connack_begin", length_event("connack", properties) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 enhanced authentication: the server cannot encode an Authentication Method in the CONNACK when the "
          "CONNECT had none [MQTT-4.12.0-6]",
    "[v5][enhanced_authentication][encoder]") {
  mqtt_properties data_only{};
  data_only.present = MQTT_PROPERTY(0x16);
  data_only.authentication_data = binary("d");
  bool method = GENERATE(true, false);
  EndpointPtr server = server_after(connect_v5());

  Encoded encoded = encode(*server, message_of(connack_with(method ? &SCRAM : &data_only)));

  INFO((method ? "Authentication Method" : "Authentication Data"));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

/**
 * TURNS
 */

namespace {

/* A server that answered the CONNECT with AUTH 0x18 and received the client's AUTH 0x18, so it is its turn. */
const Factory an_answered_server = [] {
  EndpointPtr server = a_challenging_server();
  REQUIRE(decode(*server, auth(0x18, METHOD)).result == MQTT_RESULT_DONE);
  server->recorder.events.clear();
  return server;
};

/* A connected server that received Re-authenticate, so it is its turn. */
const Factory a_reauthenticated_server = [] {
  EndpointPtr server = a_connected_server();
  REQUIRE(decode(*server, auth(0x19, METHOD)).result == MQTT_RESULT_DONE);
  server->recorder.events.clear();
  return server;
};

/* Requires the decoder to reject the AUTH at its Reason Code. */
void require_out_of_turn(const Decoded &result) {
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "auth_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

} // namespace

TEST_CASE("v5 enhanced authentication: the server rejects a client AUTH that does not answer a server AUTH "
          "[MQTT-4.12.0-3]",
    "[v5][enhanced_authentication][decoder]") {
  Factory server = GENERATE(a_connecting_server, an_answered_server, a_connected_server, a_reauthenticated_server);

  require_out_of_turn(decode_checked(server, auth(0x18, METHOD)));
}

TEST_CASE("v5 enhanced authentication: the client rejects a server AUTH before the client answers the last one "
          "[MQTT-4.12.0-3]",
    "[v5][enhanced_authentication][decoder]") {
  require_out_of_turn(decode_checked(a_challenged_client, auth(0x18, METHOD)));
}

TEST_CASE("v5 enhanced authentication: the client rejects a server AUTH after CONNACK that no Re-authenticate "
          "started [MQTT-4.12.1-1]",
    "[v5][enhanced_authentication][decoder]") {
  uint8_t reason_code = GENERATE(0x00, 0x18);

  INFO("Reason Code " << reason_hex(reason_code));
  require_out_of_turn(decode_checked(a_connected_client, auth(reason_code, METHOD)));
}

TEST_CASE("v5 enhanced authentication: the server rejects a second Re-authenticate before it answers [MQTT-4.12.1-1]",
    "[v5][enhanced_authentication][decoder]") {
  require_out_of_turn(decode_checked(a_reauthenticated_server, auth(0x19, METHOD)));
}

TEST_CASE("v5 enhanced authentication: the client cannot encode an AUTH that does not answer a server AUTH "
          "[MQTT-4.12.0-3]",
    "[v5][enhanced_authentication][encoder]") {
  EndpointPtr client = GENERATE(as<Factory>{}, a_connecting_client, a_connected_client)();
  mqtt_codec_connection_state state = client->codec.connection_state;

  Encoded encoded = encode(*client, auth_message(0x18, &SCRAM));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == state);
}

TEST_CASE("v5 enhanced authentication: the server cannot encode an AUTH when it is the client's turn, or after "
          "CONNACK with no Re-authenticate [MQTT-4.12.0-3] [MQTT-4.12.1-1]",
    "[v5][enhanced_authentication][encoder]") {
  auto row = GENERATE(table<int, uint8_t>({ { 0, 0x18 }, { 1, 0x18 }, { 1, 0x00 } }));
  EndpointPtr server = std::get<0>(row) == 0 ? a_challenging_server() : a_connected_server();
  mqtt_codec_connection_state state = server->codec.connection_state;

  Encoded encoded = encode(*server, auth_message(std::get<1>(row), &SCRAM));

  INFO((std::get<0>(row) == 0 ? "after its own AUTH" : "after CONNACK") << ", Reason Code " << reason_hex(std::get<1>(row)));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == state);
}

TEST_CASE("v5 enhanced authentication: a client can start a new re-authentication after the last one ends "
          "[MQTT-4.12.1-1]",
    "[v5][enhanced_authentication][encoder][decoder]") {
  Pair pair = enhanced_pair();
  Decoded first = send(*pair.client, *pair.server, auth_message(0x19, &SCRAM));
  Decoded first_success = send(*pair.server, *pair.client, auth_message(0x00, &SCRAM));
  Encoded late_continue = encode(*pair.client, auth_message(0x18, &SCRAM));

  Decoded second = send(*pair.client, *pair.server, auth_message(0x19, &SCRAM));

  REQUIRE(first.result == MQTT_RESULT_DONE);
  REQUIRE(first_success.result == MQTT_RESULT_DONE);
  REQUIRE(late_continue.result == MQTT_RESULT_ERROR);
  REQUIRE(second.result == MQTT_RESULT_DONE);
  REQUIRE(second.events.back() == "auth_end reason_code=0x19");
}

TEST_CASE("v5 enhanced authentication: a client and a server complete a re-authentication [MQTT-4.12.1-1]",
    "[v5][enhanced_authentication][encoder][decoder]") {
  Pair pair = enhanced_pair();
  mqtt_properties client_first = scram_with_data("client-first");
  mqtt_properties server_first = scram_with_data("server-first");
  mqtt_properties client_final = scram_with_data("client-final");
  mqtt_properties server_final = scram_with_data("server-final");
  Bytes client_first_properties = METHOD + prop_bin(0x16, raw("client-first"));
  Bytes server_final_properties = METHOD + prop_bin(0x16, raw("server-final"));

  Encoded reauthenticate = encode(*pair.client, auth_message(0x19, &client_first));
  Decoded reauthenticate_received = decode(*pair.server, reauthenticate.bytes);
  Decoded challenge = send(*pair.server, *pair.client, auth_message(0x18, &server_first));
  Decoded response = send(*pair.client, *pair.server, auth_message(0x18, &client_final));
  Encoded success = encode(*pair.server, auth_message(0x00, &server_final));
  Decoded success_received = decode(*pair.client, success.bytes);

  REQUIRE(reauthenticate.bytes == auth(0x19, client_first_properties));
  REQUIRE(reauthenticate_received.result == MQTT_RESULT_DONE);
  REQUIRE(reauthenticate_received.events == Events{ "auth_begin",
                                                length_event("auth", client_first_properties),
                                                METHOD_EVENT,
                                                "property authentication_data=\"client-first\"",
                                                "auth_end reason_code=0x19" });
  REQUIRE(challenge.result == MQTT_RESULT_DONE);
  REQUIRE(challenge.events.back() == "auth_end reason_code=0x18");
  REQUIRE(response.result == MQTT_RESULT_DONE);
  REQUIRE(response.events.back() == "auth_end reason_code=0x18");
  REQUIRE(success.bytes == auth(0x00, server_final_properties));
  REQUIRE(success_received.result == MQTT_RESULT_DONE);
  REQUIRE(success_received.events == Events{ "auth_begin",
                                         length_event("auth", server_final_properties),
                                         METHOD_EVENT,
                                         "property authentication_data=\"server-final\"",
                                         "auth_end reason_code=0x00" });
  REQUIRE(pair.client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
  REQUIRE(pair.server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 enhanced authentication: the client cannot start a re-authentication with a different "
          "Authentication Method [MQTT-4.12.1-1]",
    "[v5][enhanced_authentication][encoder]") {
  std::string method = GENERATE(from_range(OTHER_METHODS));
  mqtt_properties properties = method_properties("");
  properties.authentication_method = utf8(method);
  EndpointPtr client = a_connected_client();

  Encoded encoded = encode(*client, auth_message(0x19, &properties));

  INFO("method \"" << method << "\"");
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_BAD_AUTHENTICATION_METHOD);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 enhanced authentication: the server rejects a re-authentication with a different Authentication "
          "Method [MQTT-4.12.1-1]",
    "[v5][enhanced_authentication][decoder]") {
  std::string method = GENERATE(from_range(OTHER_METHODS));

  Decoded result = decode_checked(a_connected_server, auth(0x19, prop_str(0x15, method)));

  INFO("method \"" << method << "\"");
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_BAD_AUTHENTICATION_METHOD);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 enhanced authentication: the server rejects a re-authentication without an Authentication Method "
          "[MQTT-4.12.1-1]",
    "[v5][enhanced_authentication][decoder]") {
  Bytes properties = GENERATE(Bytes{}, prop_bin(0x16, raw("d")));

  Decoded result = decode_checked(a_connected_server, auth(0x19, properties));

  INFO("properties " << to_hex(properties));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 enhanced authentication: other packets flow during a re-authentication",
    "[v5][enhanced_authentication][encoder][decoder]") {
  Pair pair = enhanced_pair();
  mqtt_publish_message publish{};
  publish.topic_name = utf8("t");
  publish.payload = payload_of("x");
  REQUIRE(send(*pair.client, *pair.server, auth_message(0x19, &SCRAM)).result == MQTT_RESULT_DONE);

  Decoded to_server = send(*pair.client, *pair.server, message_of(publish));
  Decoded to_client = send(*pair.server, *pair.client, message_of(publish));
  Decoded challenge = send(*pair.server, *pair.client, auth_message(0x18, &SCRAM));

  Events publish_events = { "publish_begin",
    "topic_name=\"t\"",
    "publish_properties_begin length=0",
    "payload=\"x\"",
    "publish_end dup=0 qos=0 retain=0 packet_identifier=0" };
  REQUIRE(to_server.result == MQTT_RESULT_DONE);
  REQUIRE(to_server.events == publish_events);
  REQUIRE(to_client.result == MQTT_RESULT_DONE);
  REQUIRE(to_client.events == publish_events);
  REQUIRE(challenge.result == MQTT_RESULT_DONE);
  REQUIRE(challenge.events.back() == "auth_end reason_code=0x18");
}

TEST_CASE("v5 enhanced authentication: the server ends a failed re-authentication with a DISCONNECT "
          "[MQTT-4.12.1-2]",
    "[v5][enhanced_authentication][encoder][decoder]") {
  Pair pair = enhanced_pair();
  REQUIRE(send(*pair.client, *pair.server, auth_message(0x19, &SCRAM)).result == MQTT_RESULT_DONE);

  Encoded disconnect = encode(*pair.server, message_of(MQTT_PACKET_TYPE_DISCONNECT, mqtt_reason_message{ 0x87, nullptr }));
  Decoded received = decode(*pair.client, disconnect.bytes);
  Encoded after = encode(*pair.server, auth_message(0x18, &SCRAM));

  REQUIRE(disconnect.result == MQTT_RESULT_DONE);
  REQUIRE(disconnect.bytes == hex("e0 01 87"));
  REQUIRE(pair.server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(received.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(received.events == Events{ "disconnect_begin", "disconnect_end reason_code=0x87" });
  REQUIRE(received.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(after.result == MQTT_RESULT_ERROR);
  REQUIRE(after.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 enhanced authentication: the client ends a failed re-authentication with a DISCONNECT "
          "[MQTT-4.12.1-2]",
    "[v5][enhanced_authentication][encoder][decoder]") {
  Pair pair = enhanced_pair();
  REQUIRE(send(*pair.client, *pair.server, auth_message(0x19, &SCRAM)).result == MQTT_RESULT_DONE);
  REQUIRE(send(*pair.server, *pair.client, auth_message(0x18, &SCRAM)).result == MQTT_RESULT_DONE);

  Encoded disconnect = encode(*pair.client, message_of(MQTT_PACKET_TYPE_DISCONNECT, mqtt_reason_message{ 0x80, nullptr }));
  Decoded received = decode(*pair.server, disconnect.bytes);
  Encoded after = encode(*pair.client, auth_message(0x18, &SCRAM));

  REQUIRE(disconnect.result == MQTT_RESULT_DONE);
  REQUIRE(disconnect.bytes == hex("e0 01 80"));
  REQUIRE(pair.client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(received.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(received.events == Events{ "disconnect_begin", "disconnect_end reason_code=0x80" });
  REQUIRE(received.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(after.result == MQTT_RESULT_ERROR);
  REQUIRE(after.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 enhanced authentication: a server that refused the CONNECT decodes nothing more [MQTT-3.1.4-6]",
    "[v5][enhanced_authentication][decoder]") {
  Bytes connect = GENERATE(connect_v5(), ENHANCED_CONNECT);
  Bytes incoming = GENERATE(auth(0x18, METHOD), hex("c0 00"), hex("e0 00"));
  EndpointPtr server = server_after(connect);
  REQUIRE(encode(*server, message_of(connack_with(nullptr, 0x87))).result == MQTT_RESULT_DONE);

  Decoded result = decode(*server, incoming);

  INFO("connect " << to_hex(connect) << ", incoming " << to_hex(incoming));
  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}
