#include "../_support/harness.h"

#include <catch_amalgamated.hpp>

using Events = std::vector<std::string>;

/**
 * The API contract from src/mqtt_codec.h and tests/spec/README.md, where the specifications say nothing.
 */

namespace {

const Factory a_new_server = [] {
  return new_server();
};
const Factory a_connected_server = [] {
  return connected_server(5);
};

const std::string PUBLISH_END = "publish_end dup=0 qos=0 retain=0 packet_identifier=0";

void must_encode(Endpoint &endpoint, const mqtt_message &message) {
  Encoded encoded = encode(endpoint, message);
  INFO("setup: encode " << encoded);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
}

/* Clears every callback that the Endpoint installed. */
void no_callbacks(mqtt_codec_settings &settings) {
  mqtt_codec_settings_init(&settings);
}

/* A connected server whose recorder fails on the first event that starts with `prefix`. */
Factory server_failing_on(const std::string &prefix, int reason_code = 0) {
  return [prefix, reason_code] {
    EndpointPtr server = connected_server(5);
    server->recorder.fail_on = prefix;
    server->recorder.fail_reason_code = reason_code;
    return server;
  };
}

mqtt_publish_message publish_of(unsigned qos, mqtt_int2 packet_identifier) {
  mqtt_publish_message publish{};
  publish.qos = qos & 3u;
  publish.topic_name = utf8("t");
  publish.packet_identifier = packet_identifier;
  publish.payload = payload_of("x");
  return publish;
}

/* State for the hand-written callbacks below. */
mqtt_result g_return_value = MQTT_RESULT_DONE;
mqtt_result g_fail_result = MQTT_RESULT_DONE;
std::vector<std::string> g_chunks;
std::vector<size_t> g_totals;

mqtt_result return_configured_value(mqtt_codec *codec) {
  (void)codec;
  return g_return_value;
}

mqtt_result fail_with_administrative_action(mqtt_codec *codec) {
  g_fail_result = mqtt_codec_fail(codec, MQTT_REASON_CODE_ADMINISTRATIVE_ACTION, "stop");
  return g_fail_result;
}

mqtt_result fail_on_first_chunk(mqtt_codec *codec, const mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  (void)codec;
  g_chunks.emplace_back(reinterpret_cast<const char *>(at), length);
  g_totals.push_back(total_length);
  return MQTT_RESULT_ERROR;
}

mqtt_reason_code g_fail_code = MQTT_REASON_CODE_UNSPECIFIED_ERROR;

mqtt_result fail_with_configured_code(mqtt_codec *codec) {
  return mqtt_codec_fail(codec, g_fail_code, "test");
}

/* What a callback saw in the codec when it ran. */
mqtt_codec_connection_state g_state = MQTT_CODEC_CONNECTION_STATE_NEW;
mqtt_byte g_protocol_version = 0;
mqtt_int2 g_send_quota = 0;

mqtt_result record_state(mqtt_codec *codec) {
  g_state = codec->connection_state;
  g_protocol_version = codec->protocol_version;
  g_send_quota = codec->send_quota;
  return MQTT_RESULT_DONE;
}

/* The result of the last encode in a callback. */
mqtt_result g_encode_result = MQTT_RESULT_DONE;

void encode_in_callback(mqtt_codec *codec, const mqtt_message &message) {
  mqtt_byte out[16];
  size_t length = 0;
  g_encode_result = mqtt_codec_encode(codec, &message, out, sizeof out, &length);
}

mqtt_message server_shutting_down() {
  mqtt_reason_message disconnect{};
  disconnect.reason_code = MQTT_REASON_CODE_SERVER_SHUTTING_DOWN;
  return message_of(MQTT_PACKET_TYPE_DISCONNECT, disconnect);
}

mqtt_result encode_disconnect(mqtt_codec *codec) {
  encode_in_callback(codec, server_shutting_down());
  return MQTT_RESULT_DONE;
}

mqtt_result encode_disconnect_on_chunk(mqtt_codec *codec, const mqtt_byte *at, mqtt_int2 length, mqtt_int2 total) {
  (void)at;
  (void)length;
  (void)total;
  return encode_disconnect(codec);
}

mqtt_result encode_disconnect_then_fail(mqtt_codec *codec) {
  encode_in_callback(codec, server_shutting_down());
  return MQTT_RESULT_ERROR;
}

mqtt_result encode_connack(mqtt_codec *codec) {
  encode_in_callback(codec, message_of(connack_message()));
  return MQTT_RESULT_DONE;
}

std::string reason_string(const mqtt_utf8_string &reason) {
  return reason.data ? std::string(reinterpret_cast<const char *>(reason.data), reason.length) : std::string();
}

} // namespace

/**
 * DECODING
 */

TEST_CASE("codec: decoding 0 bytes returns MQTT_RESULT_DONE and changes nothing", "[codec][api][decoder]") {
  EndpointPtr server = new_server();
  const mqtt_byte none[1] = { 0 };

  mqtt_result result = mqtt_codec_decode(&server->codec, none, 0);

  REQUIRE(result == MQTT_RESULT_DONE);
  REQUIRE(server->codec.decoder.data_parsed == 0);
  REQUIRE(server->recorder.events.empty());
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
}

TEST_CASE("codec: decoding 0 bytes inside a packet keeps the decoder's place", "[codec][api][decoder]") {
  EndpointPtr server = connected_server(5);
  Bytes start = hex("30 05 00");
  Bytes end = hex("01 74 00 78");

  mqtt_result first = mqtt_codec_decode(&server->codec, start.data(), start.size());
  mqtt_result empty = mqtt_codec_decode(&server->codec, end.data(), 0);
  size_t parsed_empty = server->codec.decoder.data_parsed;
  mqtt_result last = mqtt_codec_decode(&server->codec, end.data(), end.size());

  REQUIRE(first == MQTT_RESULT_DONE);
  REQUIRE(empty == MQTT_RESULT_DONE);
  REQUIRE(parsed_empty == 0);
  REQUIRE(last == MQTT_RESULT_DONE);
  REQUIRE(server->codec.decoder.data_parsed == 4);
  REQUIRE(server->recorder.events ==
          Events{ "publish_begin", "topic_name=\"t\"", "publish_properties_begin length=0", "payload=\"x\"", PUBLISH_END });
}

TEST_CASE("codec: after MQTT_RESULT_ERROR, every later call returns it and consumes nothing", "[codec][api][decoder]") {
  EndpointPtr server = connected_server(5);
  Bytes bad = hex("c1 00");
  Bytes good = hex("c0 00");

  mqtt_result first = mqtt_codec_decode(&server->codec, bad.data(), bad.size());
  mqtt_result second = mqtt_codec_decode(&server->codec, good.data(), good.size());
  size_t parsed_second = server->codec.decoder.data_parsed;
  mqtt_result third = mqtt_codec_decode(&server->codec, good.data(), 0);
  size_t parsed_third = server->codec.decoder.data_parsed;

  REQUIRE(first == MQTT_RESULT_ERROR);
  REQUIRE(second == MQTT_RESULT_ERROR);
  REQUIRE(parsed_second == 0);
  REQUIRE(third == MQTT_RESULT_ERROR);
  REQUIRE(parsed_third == 0);
  REQUIRE(server->codec.decoder.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(server->recorder.events.empty());
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "codec: after MQTT_RESULT_CLOSE_CONNECTION, every later call returns it and consumes nothing", "[codec][api][decoder]") {
  EndpointPtr server = connected_server(5);
  Bytes bytes = hex("e0 00 c0 00");
  Bytes more = hex("c0 00");

  mqtt_result first = mqtt_codec_decode(&server->codec, bytes.data(), bytes.size());
  size_t parsed_first = server->codec.decoder.data_parsed;
  mqtt_result second = mqtt_codec_decode(&server->codec, more.data(), more.size());
  size_t parsed_second = server->codec.decoder.data_parsed;

  REQUIRE(first == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(parsed_first == 2);
  REQUIRE(second == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(parsed_second == 0);
  REQUIRE(server->recorder.events == Events{ "disconnect_begin", "disconnect_end reason_code=0x00" });
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("codec: data_parsed is the offset of the failing byte within the current call", "[codec][api][decoder]") {
  auto c = GENERATE(values<std::tuple<const char *, const char *, size_t>>({
      { "30 05 00 01", "ff 00 78", 0 },
      { "30 05 00", "01 74 00 78 c1 00", 4 },
      { "c0", "00 c0 00 30 05 00 01 74 00 78 00 00", 10 },
  }));
  EndpointPtr server = connected_server(5);
  Bytes first = hex(std::get<0>(c));
  Bytes second = hex(std::get<1>(c));

  mqtt_result result_1 = mqtt_codec_decode(&server->codec, first.data(), first.size());
  size_t parsed_1 = server->codec.decoder.data_parsed;
  mqtt_result result_2 = mqtt_codec_decode(&server->codec, second.data(), second.size());
  size_t parsed_2 = server->codec.decoder.data_parsed;

  INFO(std::get<0>(c) << " | " << std::get<1>(c));
  REQUIRE(result_1 == MQTT_RESULT_DONE);
  REQUIRE(parsed_1 == first.size());
  REQUIRE(result_2 == MQTT_RESULT_ERROR);
  REQUIRE(parsed_2 == std::get<2>(c));
}

TEST_CASE("codec: data_parsed after MQTT_RESULT_CLOSE_CONNECTION is the offset after the packet", "[codec][api][decoder]") {
  EndpointPtr server = connected_server(5);
  Bytes bytes = hex("c0 00 e0 01 04 c0 00 ff ff");

  mqtt_result result = mqtt_codec_decode(&server->codec, bytes.data(), bytes.size());

  REQUIRE(result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(server->codec.decoder.data_parsed == 5);
  REQUIRE(server->recorder.events == Events{ "pingreq", "disconnect_begin", "disconnect_end reason_code=0x04" });
}

/**
 * CONNECTION STATE
 */

TEST_CASE("codec: the server moves from NEW to CONNECTING to CONNECTED, then to CLOSED on a decoder error",
    "[codec][api][decoder][encoder]") {
  EndpointPtr server = new_server();
  mqtt_codec_connection_state at_start = server->codec.connection_state;
  Decoded connect = decode(*server, connect_v5());
  Encoded connack = encode(*server, message_of(connack_message()));
  mqtt_codec_connection_state after_connack = server->codec.connection_state;

  Decoded error = decode(*server, hex("c1 00"));

  REQUIRE(at_start == MQTT_CODEC_CONNECTION_STATE_NEW);
  REQUIRE(connect.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
  REQUIRE(connack.result == MQTT_RESULT_DONE);
  REQUIRE(after_connack == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
  REQUIRE(error.result == MQTT_RESULT_ERROR);
  REQUIRE(error.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("codec: the client moves from NEW to CONNECTING to CONNECTED, then to CLOSED on a decoder error",
    "[codec][api][decoder][encoder]") {
  EndpointPtr client = new_client();
  mqtt_codec_connection_state at_start = client->codec.connection_state;
  Encoded connect = encode(*client, message_of(connect_message(5)));
  mqtt_codec_connection_state after_connect = client->codec.connection_state;
  Decoded connack = decode(*client, connack_v5());

  Decoded error = decode(*client, hex("c0 00"));

  REQUIRE(at_start == MQTT_CODEC_CONNECTION_STATE_NEW);
  REQUIRE(connect.result == MQTT_RESULT_DONE);
  REQUIRE(after_connect == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
  REQUIRE(connack.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
  REQUIRE(error.result == MQTT_RESULT_ERROR);
  REQUIRE(error.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(error.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("codec: a decoder error closes the connection in every state", "[codec][api][decoder]") {
  auto c = GENERATE_COPY(values<std::pair<const char *, Factory>>({
      { "a new server", a_new_server },
      { "a connecting server",
          [] {
            return server_after(connect_v5());
          } },
      { "a connecting client",
          [] {
            return client_after(connect_message(5));
          } },
      { "a connected server", a_connected_server },
      { "a connected client",
          [] {
            return connected_client(5);
          } },
  }));

  Decoded result = decode_checked(c.second, hex("00 00"));

  INFO(c.first);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("codec: the decoder sets a reason string with every error", "[codec][api][decoder]") {
  EndpointPtr server = connected_server(5);

  Decoded result = decode(*server, hex("c1 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(server->codec.decoder.reason_string.data != nullptr);
  REQUIRE(server->codec.decoder.reason_string.length > 0);
}

TEST_CASE("codec: mqtt_codec_init returns a used codec to the NEW state", "[codec][api]") {
  EndpointPtr server = connected_server(5);
  decode(*server, hex("c1 00"));

  mqtt_codec_init(&server->codec, MQTT_CODEC_MODE_SERVER, &server->settings, &server->recorder);
  Decoded result = decode(*server, connect_v5());

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
  REQUIRE(server->codec.protocol_version == 5);
  REQUIRE(server->codec.mode == MQTT_CODEC_MODE_SERVER);
  REQUIRE(server->codec.settings == &server->settings);
  REQUIRE(server->codec.context == &server->recorder);
}

TEST_CASE("codec: mqtt_codec_settings_init sets every setting to 0 and every callback to NULL", "[codec][api]") {
  mqtt_codec_settings settings;
  std::memset(&settings, 0xA5, sizeof(settings));

  mqtt_codec_settings_init(&settings);

  REQUIRE(settings.maximum_packet_size == 0);
  REQUIRE(settings.reject_utf8_control_characters == 0);
  REQUIRE(settings.validate_utf8_payloads == 0);
  REQUIRE(settings.on_property_payload_format_indicator == nullptr);
  REQUIRE(settings.on_property_user_property_name == nullptr);
  REQUIRE(settings.on_connect_begin == nullptr);
  REQUIRE(settings.on_connect_client_identifier == nullptr);
  REQUIRE(settings.on_publish_payload == nullptr);
  REQUIRE(settings.on_subscribe_subscription_options == nullptr);
  REQUIRE(settings.on_pingreq == nullptr);
  REQUIRE(settings.on_auth_end == nullptr);
}

/**
 * CALLBACKS
 */

TEST_CASE("codec: a callback that returns MQTT_RESULT_ERROR stops the decoder with Reason Code 0x83", "[codec][api][decoder]") {
  auto c = GENERATE(values<std::tuple<const char *, Bytes, size_t, Events>>({
      { "pingreq", hex("c0 00 c0 00"), 1, { "pingreq" } },
      { "publish_begin", hex("30 05 00 01 74 00 78"), 1, { "publish_begin" } },
      { "topic_name", hex("30 05 00 01 74 00 78"), 4, { "publish_begin", "topic_name=\"t\"" } },
      { "publish_properties_begin",
          hex("30 05 00 01 74 00 78"),
          5,
          { "publish_begin", "topic_name=\"t\"", "publish_properties_begin length=0" } },
      { "publish_end",
          hex("30 05 00 01 74 00 78"),
          6,
          { "publish_begin", "topic_name=\"t\"", "publish_properties_begin length=0", "payload=\"x\"", PUBLISH_END } },
  }));

  Decoded result = decode_checked(server_failing_on(std::get<0>(c)), std::get<1>(c));

  INFO("fails on " << std::get<0>(c));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  REQUIRE(result.consumed == std::get<2>(c));
  REQUIRE(result.events == std::get<3>(c));
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("codec: a callback that returns a result other than DONE or ERROR stops the decoder with Reason Code 0x83",
    "[codec][api][decoder]") {
  g_return_value = GENERATE(MQTT_RESULT_CONTINUE, MQTT_RESULT_IGNORE, MQTT_RESULT_CLOSE_CONNECTION, MQTT_RESULT_BUFFER_TOO_SMALL);
  EndpointPtr server = connected_server(5, [](mqtt_codec_settings &s) {
    s.on_pingreq = return_configured_value;
  });
  Bytes bytes = hex("c0 00");

  mqtt_result result = mqtt_codec_decode(&server->codec, bytes.data(), bytes.size());

  INFO("callback returns " << g_return_value);
  REQUIRE(result == MQTT_RESULT_ERROR);
  REQUIRE(server->codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  REQUIRE(server->codec.decoder.data_parsed == 1);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("codec: mqtt_codec_fail in a callback sets the Reason Code and reason string", "[codec][api][decoder]") {
  auto c = GENERATE(values<std::tuple<const char *, Bytes, int, size_t>>({
      { "pingreq", hex("c0 00"), MQTT_REASON_CODE_QUOTA_EXCEEDED, 1 },
      { "property user_property", hex("30 0c 00 01 74 07 26 00 01 61 00 01 62 78"), MQTT_REASON_CODE_NOT_AUTHORIZED, 12 },
      { "topic_name", hex("30 05 00 01 74 00 78"), MQTT_REASON_CODE_TOPIC_NAME_INVALID, 4 },
  }));

  Decoded result = decode_checked(server_failing_on(std::get<0>(c), std::get<2>(c)), std::get<1>(c));

  INFO("fails on " << std::get<0>(c));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == std::get<2>(c));
  REQUIRE(result.reason_string == "recorder failure");
  REQUIRE(result.consumed == std::get<3>(c));
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("codec: mqtt_codec_fail returns MQTT_RESULT_ERROR, so a callback can return its result", "[codec][api][decoder]") {
  g_fail_result = MQTT_RESULT_DONE;
  EndpointPtr server = connected_server(5, [](mqtt_codec_settings &s) {
    s.on_pingreq = fail_with_administrative_action;
  });
  Bytes bytes = hex("c0 00");

  mqtt_result result = mqtt_codec_decode(&server->codec, bytes.data(), bytes.size());

  REQUIRE(g_fail_result == MQTT_RESULT_ERROR);
  REQUIRE(result == MQTT_RESULT_ERROR);
  REQUIRE(server->codec.decoder.reason_code == MQTT_REASON_CODE_ADMINISTRATIVE_ACTION);
  REQUIRE(reason_string(server->codec.decoder.reason_string) == "stop");
}

TEST_CASE(
    "codec: a callback that fails on the first chunk of a string stops the decoder at that chunk", "[codec][api][decoder]") {
  g_chunks.clear();
  g_totals.clear();
  EndpointPtr server = new_server([](mqtt_codec_settings &s) {
    s.on_connect_client_identifier = fail_on_first_chunk;
  });
  Bytes bytes = connect_v5();
  /* The Client Identifier "client" starts at offset 15. The first call ends after "cl". */
  Bytes first(bytes.begin(), bytes.begin() + 17);
  Bytes rest(bytes.begin() + 17, bytes.end());

  mqtt_result result_1 = mqtt_codec_decode(&server->codec, first.data(), first.size());
  size_t parsed_1 = server->codec.decoder.data_parsed;
  mqtt_result result_2 = mqtt_codec_decode(&server->codec, rest.data(), rest.size());

  REQUIRE(result_1 == MQTT_RESULT_ERROR);
  REQUIRE(parsed_1 == 16);
  REQUIRE(server->codec.decoder.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  REQUIRE(g_chunks == std::vector<std::string>{ "cl" });
  REQUIRE(g_totals == std::vector<size_t>{ 6 });
  REQUIRE(result_2 == MQTT_RESULT_ERROR);
  REQUIRE(g_chunks.size() == 1);
}

TEST_CASE("codec: a callback that fails on a whole string reports the last byte of the string", "[codec][api][decoder]") {
  Factory failing = [] {
    EndpointPtr server = new_server();
    server->recorder.fail_on = "client_identifier";
    return server;
  };

  Decoded result = decode_checked(failing, connect_v5());

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
  REQUIRE(result.consumed == 20);
  REQUIRE(result.events == Events{ "connect_begin", "connect_properties_begin length=0", "client_identifier=\"client\"" });
}

TEST_CASE("codec: mqtt_codec_fail stores Reason Code 0x80 for a code below 0x80", "[codec][api][decoder]") {
  g_fail_code = static_cast<mqtt_reason_code>(GENERATE(0x00, 0x01, 0x7F));
  EndpointPtr server = connected_server(5, [](mqtt_codec_settings &s) {
    s.on_pingreq = fail_with_configured_code;
  });
  Bytes bytes = hex("c0 00");

  mqtt_result result = mqtt_codec_decode(&server->codec, bytes.data(), bytes.size());

  INFO("mqtt_codec_fail with " << reason_hex(g_fail_code));
  REQUIRE(result == MQTT_RESULT_ERROR);
  REQUIRE(server->codec.decoder.reason_code == MQTT_REASON_CODE_UNSPECIFIED_ERROR);
}

TEST_CASE("codec: a callback that encodes a DISCONNECT stops the decoder after that callback", "[codec][api][decoder]") {
  g_encode_result = MQTT_RESULT_ERROR;
  EndpointPtr server = connected_server(5, [](mqtt_codec_settings &s) {
    s.on_publish_end = encode_disconnect;
  });
  Bytes two = hex("30 05 00 01 74 00 78") + hex("30 05 00 01 74 00 79");
  mqtt_message reply{};

  mqtt_result result = mqtt_codec_decode(&server->codec, two.data(), two.size());

  REQUIRE(g_encode_result == MQTT_RESULT_DONE);
  REQUIRE(result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(server->codec.decoder.data_parsed == 7);
  REQUIRE(server->recorder.events ==
          Events{ "publish_begin", "topic_name=\"t\"", "publish_properties_begin length=0", "payload=\"x\"" });
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(mqtt_codec_error_reply(&server->codec, &reply) == 0);
}

TEST_CASE("codec: a callback that encodes a DISCONNECT inside a packet stops the decoder after the byte it read last",
    "[codec][api][decoder]") {
  g_encode_result = MQTT_RESULT_ERROR;
  EndpointPtr server = connected_server(5, [](mqtt_codec_settings &s) {
    s.on_publish_topic_name = encode_disconnect_on_chunk;
  });
  Bytes bytes = hex("30 05 00 01 74 00 78");

  mqtt_result result = mqtt_codec_decode(&server->codec, bytes.data(), bytes.size());

  REQUIRE(g_encode_result == MQTT_RESULT_DONE);
  REQUIRE(result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(server->codec.decoder.data_parsed == 5);
  REQUIRE(server->recorder.events == Events{ "publish_begin" });
}

TEST_CASE("codec: a callback that encodes a DISCONNECT and then fails leaves no error reply", "[codec][api][decoder]") {
  g_encode_result = MQTT_RESULT_ERROR;
  EndpointPtr server = connected_server(5, [](mqtt_codec_settings &s) {
    s.on_pingreq = encode_disconnect_then_fail;
  });
  Bytes bytes = hex("c0 00");
  mqtt_message reply{};

  mqtt_result result = mqtt_codec_decode(&server->codec, bytes.data(), bytes.size());

  REQUIRE(g_encode_result == MQTT_RESULT_DONE);
  REQUIRE(result == MQTT_RESULT_ERROR);
  REQUIRE(mqtt_codec_error_reply(&server->codec, &reply) == 0);
}

TEST_CASE("codec: on_connect_end sees the CONNECTING state and the Protocol Version of the CONNECT", "[codec][api][decoder]") {
  uint8_t version = GENERATE(4, 5);
  g_state = MQTT_CODEC_CONNECTION_STATE_NEW;
  g_protocol_version = 0;
  EndpointPtr server = new_server([](mqtt_codec_settings &s) {
    s.on_connect_end = record_state;
  });
  Bytes bytes = version == 5 ? connect_v5() : connect_v311();

  mqtt_result result = mqtt_codec_decode(&server->codec, bytes.data(), bytes.size());

  INFO("version " << int(version));
  REQUIRE(result == MQTT_RESULT_DONE);
  REQUIRE(g_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
  REQUIRE(g_protocol_version == version);
}

TEST_CASE("codec: a server can encode its CONNACK in on_connect_end", "[codec][api][decoder]") {
  g_encode_result = MQTT_RESULT_ERROR;
  EndpointPtr server = new_server([](mqtt_codec_settings &s) {
    s.on_connect_end = encode_connack;
  });
  Bytes bytes = connect_v5();

  mqtt_result result = mqtt_codec_decode(&server->codec, bytes.data(), bytes.size());

  REQUIRE(g_encode_result == MQTT_RESULT_DONE);
  REQUIRE(result == MQTT_RESULT_DONE);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("codec: on_connack_end sees the CONNECTED state and the send quota from the CONNACK", "[codec][api][decoder]") {
  g_state = MQTT_CODEC_CONNECTION_STATE_NEW;
  g_send_quota = 99;
  EndpointPtr client = client_after(connect_message(5), [](mqtt_codec_settings &s) {
    s.on_connack_end = record_state;
  });
  must_encode(*client, message_of(publish_of(1, 1)));
  must_encode(*client, message_of(publish_of(1, 2)));
  must_encode(*client, message_of(publish_of(1, 3)));
  /* Receive Maximum 2, with 3 QoS 1 messages in flight. */
  Bytes connack = connack_v5(props(prop_u16(0x21, 2)));

  mqtt_result result = mqtt_codec_decode(&client->codec, connack.data(), connack.size());

  REQUIRE(result == MQTT_RESULT_DONE);
  REQUIRE(g_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
  REQUIRE(g_send_quota == 0);
}

TEST_CASE("codec: on_connack_end sees the CLOSED state after a CONNACK that refuses", "[codec][api][decoder]") {
  g_state = MQTT_CODEC_CONNECTION_STATE_NEW;
  EndpointPtr client = client_after(connect_message(5), [](mqtt_codec_settings &s) {
    s.on_connack_end = record_state;
  });
  Bytes connack = connack_v5(props(), 0, MQTT_REASON_CODE_NOT_AUTHORIZED);

  mqtt_result result = mqtt_codec_decode(&client->codec, connack.data(), connack.size());

  REQUIRE(result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(g_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("codec: on_puback_end sees the send quota that the PUBACK released", "[codec][api][decoder]") {
  g_send_quota = 0;
  EndpointPtr client = connected_client(5, [](mqtt_codec_settings &s) {
    s.on_puback_end = record_state;
  });
  must_encode(*client, message_of(publish_of(1, 1)));
  Bytes puback = hex("40 02 00 01");

  mqtt_result result = mqtt_codec_decode(&client->codec, puback.data(), puback.size());

  REQUIRE(result == MQTT_RESULT_DONE);
  REQUIRE(g_send_quota == 65535);
}

TEST_CASE("codec: on_disconnect_end sees the CLOSED state", "[codec][api][decoder]") {
  g_state = MQTT_CODEC_CONNECTION_STATE_NEW;
  EndpointPtr server = connected_server(5, [](mqtt_codec_settings &s) {
    s.on_disconnect_end = record_state;
  });
  Bytes disconnect = hex("e0 00");

  mqtt_result result = mqtt_codec_decode(&server->codec, disconnect.data(), disconnect.size());

  REQUIRE(result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(g_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("codec: a server with no callbacks decodes every client packet", "[codec][api][decoder]") {
  Factory quiet = [] {
    return connected_server(5, no_callbacks);
  };
  Bytes bytes = packet(0x30, str("t") + props(prop_byte(0x01, 1) + prop_user("a", "b")) + raw("x")) +
                packet(0x32, str("t") + u16(1) + props() + raw("payload")) +
                packet(0x82, u16(2) + props(prop_vbi(0x0B, 3)) + str("a/+") + u8(1)) +
                packet(0xA2, u16(3) + props() + str("a/+")) + hex("c0 00") + hex("e0 00");

  Decoded result = decode_checked(quiet, bytes);

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("codec: a server with no callbacks decodes a CONNECT with every field", "[codec][api][decoder]") {
  Factory quiet = [] {
    return new_server(no_callbacks);
  };
  Bytes bytes = connect_v5(props(prop_u32(0x11, 30) + prop_u16(0x21, 10) + prop_user("k", "v")),
      0xEE,
      str("client") + props(prop_byte(0x01, 1) + prop_u32(0x18, 5)) + str("will/topic") + bin(raw("bye")) + str("user") +
          bin(raw("pass")));

  Decoded result = decode_checked(quiet, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("codec: a client with no callbacks decodes every server packet", "[codec][api][decoder]") {
  Factory quiet = [] {
    EndpointPtr client = new_client(no_callbacks);
    must_encode(*client, message_of(connect_message(5)));
    return client;
  };
  Bytes bytes = connack_v5(props(prop_u16(0x21, 5) + prop_u16(0x22, 5))) +
                packet(0x30, str("t") + props(prop_vbi(0x0B, 7)) + raw("x")) +
                packet(0x34, str("t") + u16(1) + props() + raw("x")) + hex("d0 00") + hex("e0 01 8b");

  Decoded result = decode_checked(quiet, bytes);

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events.empty());
}

/**
 * SETTINGS
 */

TEST_CASE("codec: settings.maximum_packet_size 0 allows the largest packet MQTT allows", "[codec][api][decoder]") {
  mqtt_int4 maximum = GENERATE(0u, MQTT_MAX_PACKET_SIZE);
  Factory server = [maximum] {
    return connected_server(5, [maximum](mqtt_codec_settings &s) {
      s.maximum_packet_size = maximum;
    });
  };
  /* Only the start of a packet with Remaining Length 268,435,455. */
  Bytes bytes = hex("30 ff ff ff 7f 00 01 74 00 78");

  Decoded result = decode_checked(server, bytes);

  INFO("maximum_packet_size " << maximum);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"t\"", "publish_properties_begin length=0" });
}

TEST_CASE(
    "codec: settings.maximum_packet_size one below the largest packet rejects the largest packet", "[codec][api][decoder]") {
  Factory server = [] {
    return connected_server(5, [](mqtt_codec_settings &s) {
      s.maximum_packet_size = MQTT_MAX_PACKET_SIZE - 1;
    });
  };

  Decoded result = decode_checked(server, hex("30 ff ff ff 7f 00 01 74 00 78"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(result.consumed == 4);
  REQUIRE(result.events.empty());
}

/**
 * ENCODING
 */

TEST_CASE("codec: the encoder reports the size for a NULL buffer and changes nothing", "[codec][api][encoder]") {
  EndpointPtr client = new_client();
  mqtt_message message = message_of(connect_message(5));
  size_t length = 0;

  mqtt_result result = mqtt_codec_encode(&client->codec, &message, nullptr, 0, &length);

  REQUIRE(result == MQTT_RESULT_BUFFER_TOO_SMALL);
  REQUIRE(length == 21);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
  REQUIRE(client->codec.protocol_version == 0);
}

TEST_CASE("codec: the encoder writes nothing into a buffer that is too small", "[codec][api][encoder]") {
  size_t capacity = GENERATE(size_t{ 0 }, size_t{ 1 }, size_t{ 20 });
  EndpointPtr client = new_client();
  mqtt_message message = message_of(connect_message(5));
  Bytes buffer = repeat(0xAA, 32);
  size_t length = 0;

  mqtt_result result = mqtt_codec_encode(&client->codec, &message, buffer.data(), capacity, &length);

  INFO("capacity " << capacity);
  REQUIRE(result == MQTT_RESULT_BUFFER_TOO_SMALL);
  REQUIRE(length == 21);
  REQUIRE(buffer == repeat(0xAA, 32));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
  REQUIRE(client->codec.protocol_version == 0);
}

TEST_CASE("codec: the encoder writes exactly *length bytes into a large enough buffer", "[codec][api][encoder]") {
  size_t capacity = GENERATE(size_t{ 21 }, size_t{ 32 });
  EndpointPtr client = new_client();
  mqtt_message message = message_of(connect_message(5));
  Bytes buffer = repeat(0xAA, 32);
  size_t length = 0;

  mqtt_result result = mqtt_codec_encode(&client->codec, &message, buffer.data(), capacity, &length);

  INFO("capacity " << capacity);
  REQUIRE(result == MQTT_RESULT_DONE);
  REQUIRE(length == 21);
  REQUIRE(buffer == hex("10 13 00 04 4d 51 54 54 05 02 00 3c 00 00 06 63 6c 69 65 6e 74") + repeat(0xAA, 11));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("codec: a size query for a QoS 1 PUBLISH does not use the send quota", "[codec][api][encoder]") {
  EndpointPtr client = connected_client(5);
  mqtt_message message = message_of(publish_of(1, 1));
  mqtt_byte small[4];
  size_t length = 0;

  mqtt_result query = mqtt_codec_encode(&client->codec, &message, nullptr, 0, &length);
  mqtt_result too_small = mqtt_codec_encode(&client->codec, &message, small, sizeof(small), &length);
  mqtt_int2 quota_before = client->codec.send_quota;
  Encoded encoded = encode(*client, message);

  REQUIRE(query == MQTT_RESULT_BUFFER_TOO_SMALL);
  REQUIRE(too_small == MQTT_RESULT_BUFFER_TOO_SMALL);
  REQUIRE(length == 9);
  REQUIRE(quota_before == 65535);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(client->codec.send_quota == 65534);
}

TEST_CASE("codec: an encoder error takes precedence over a buffer that is too small", "[codec][api][encoder]") {
  bool null_buffer = GENERATE(true, false);
  EndpointPtr client = new_client();
  mqtt_message message = message_of(connect_message(3));
  mqtt_byte small[1] = { 0xAA };
  size_t length = 0;

  mqtt_result result = mqtt_codec_encode(&client->codec, &message, null_buffer ? nullptr : small, null_buffer ? 0 : 1, &length);

  INFO((null_buffer ? "NULL buffer" : "1-byte buffer"));
  REQUIRE(result == MQTT_RESULT_ERROR);
  REQUIRE(client->codec.encoder.reason_code == MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION);
  REQUIRE(small[0] == 0xAA);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
}

TEST_CASE("codec: the encoder sets a reason string with every error", "[codec][api][encoder]") {
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_PINGREQ));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(client->codec.encoder.reason_string.data != nullptr);
  REQUIRE(client->codec.encoder.reason_string.length > 0);
}

TEST_CASE("codec: an encoder error sets *length to 0", "[codec][api][encoder]") {
  EndpointPtr server = connected_server(5);
  mqtt_message subscribe = message_of(mqtt_subscribe_message{});
  mqtt_byte out[64];
  size_t length = 777;

  mqtt_result result = mqtt_codec_encode(&server->codec, &subscribe, out, sizeof out, &length);

  REQUIRE(result == MQTT_RESULT_ERROR);
  REQUIRE(length == 0);
}

TEST_CASE("codec: an encoder error changes no state", "[codec][api][encoder]") {
  mqtt_connect_message bad = connect_message(5);
  bad.will_qos = 3;
  EndpointPtr client = new_client();

  Encoded refused = encode(*client, message_of(bad));
  mqtt_codec_connection_state after_refused = client->codec.connection_state;
  mqtt_byte version_after_refused = client->codec.protocol_version;
  Encoded accepted = encode(*client, message_of(connect_message(5)));

  REQUIRE(refused.result == MQTT_RESULT_ERROR);
  REQUIRE(after_refused == MQTT_CODEC_CONNECTION_STATE_NEW);
  REQUIRE(version_after_refused == 0);
  REQUIRE(accepted.result == MQTT_RESULT_DONE);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("codec: an encoder error keeps the send quota and the decoder", "[codec][api][encoder]") {
  EndpointPtr server = connected_server(5);

  Encoded refused = encode(*server, message_of(publish_of(1, 0)));
  mqtt_int2 quota_after_refused = server->codec.send_quota;
  Decoded decoded = decode(*server, hex("c0 00"));
  Encoded accepted = encode(*server, message_of(publish_of(1, 1)));

  REQUIRE(refused.result == MQTT_RESULT_ERROR);
  REQUIRE(refused.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(quota_after_refused == 65535);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
  REQUIRE(decoded.result == MQTT_RESULT_DONE);
  REQUIRE(decoded.events == Events{ "pingreq" });
  REQUIRE(accepted.result == MQTT_RESULT_DONE);
  REQUIRE(server->codec.send_quota == 65534);
}

TEST_CASE("codec: a PUBLISH with NULL payload data encodes everything except the payload", "[codec][api][encoder]") {
  mqtt_publish_message publish = publish_of(0, 0);
  publish.payload = mqtt_payload{ 5, nullptr };
  EndpointPtr client = connected_client(5);
  mqtt_message message = message_of(publish);
  size_t length = 0;

  mqtt_result query = mqtt_codec_encode(&client->codec, &message, nullptr, 0, &length);
  Encoded encoded = encode(*client, message);

  /* The Remaining Length counts the 5 payload bytes that the caller sends itself. */
  REQUIRE(query == MQTT_RESULT_BUFFER_TOO_SMALL);
  REQUIRE(length == 6);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("30 09 00 01 74 00"));
}

/**
 * CONNECT RETURN CODES
 */

TEST_CASE("codec: mqtt_reason_code_to_connect_return_code maps each Reason Code", "[codec][api]") {
  auto c = GENERATE(values<std::pair<int, int>>({
      { 0x00, 0x00 },
      { 0x84, 0x01 },
      { 0x85, 0x02 },
      { 0x88, 0x03 },
      { 0x89, 0x03 },
      { 0x86, 0x04 },
      { 0x87, 0x05 },
      { 0x80, 0x03 },
      { 0x81, 0x03 },
      { 0x82, 0x03 },
      { 0x83, 0x03 },
      { 0x8A, 0x05 },
      { 0x8C, 0x04 },
      { 0x90, 0x03 },
      { 0x95, 0x03 },
      { 0x97, 0x03 },
      { 0x99, 0x03 },
      { 0x9A, 0x03 },
      { 0x9B, 0x03 },
      { 0x9C, 0x03 },
      { 0x9D, 0x03 },
      { 0x9F, 0x03 },
  }));

  mqtt_connect_return_code code = mqtt_reason_code_to_connect_return_code(static_cast<mqtt_reason_code>(c.first));

  INFO("Reason Code " << reason_hex(c.first));
  REQUIRE(static_cast<int>(code) == c.second);
}
