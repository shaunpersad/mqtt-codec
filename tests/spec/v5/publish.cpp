#include "../../_support/harness.h"

#include <catch_amalgamated.hpp>
#include <numeric>
#include <set>
#include <tuple>

using Events = std::vector<std::string>;

namespace {

const Factory a_connected_server = [] {
  return connected_server(5);
};
const Factory a_connected_client = [] {
  return connected_client(5);
};

/* The receiver in a decoder test: a server receives client PUBLISH packets, and a client receives server ones. */
Factory receiver(mqtt_codec_mode mode) {
  return mode == MQTT_CODEC_MODE_SERVER ? a_connected_server : a_connected_client;
}

/* The sender in an encoder test. */
EndpointPtr sender(mqtt_codec_mode mode) {
  return mode == MQTT_CODEC_MODE_SERVER ? connected_server(5) : connected_client(5);
}

const char *role(mqtt_codec_mode mode) {
  return mode == MQTT_CODEC_MODE_SERVER ? "server" : "client";
}

std::string publish_end(int dup, int qos, int retain, int packet_identifier) {
  return "publish_end dup=" + std::to_string(dup) + " qos=" + std::to_string(qos) + " retain=" + std::to_string(retain) +
         " packet_identifier=" + std::to_string(packet_identifier);
}

Events concat(Events left, const Events &right) {
  left.insert(left.end(), right.begin(), right.end());
  return left;
}

std::string payload_event(const Bytes &payload) {
  return "payload=" + quote(std::string(payload.begin(), payload.end()));
}

/* Every byte value once, in increasing order. */
Bytes every_byte() {
  Bytes bytes;
  for (int value = 0; value < 256; value++) {
    bytes.push_back(static_cast<uint8_t>(value));
  }
  return bytes;
}

/* A payload longer than the 65,535 bytes that a length prefix can describe. */
const size_t LARGE = 70000;

Bytes large_payload() {
  Bytes bytes(LARGE);
  for (size_t i = 0; i < LARGE; i++) {
    bytes[i] = static_cast<uint8_t>(i % 251);
  }
  return bytes;
}

/* A CONNECT or CONNACK property list with one numeric property. */
mqtt_properties one_property(uint8_t identifier, uint32_t value) {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(identifier);
  switch (identifier) {
    case 0x21:
      properties.receive_maximum = static_cast<mqtt_int2>(value);
      break;
    case 0x22:
      properties.topic_alias_maximum = static_cast<mqtt_int2>(value);
      break;
    case 0x24:
      properties.maximum_qos = static_cast<mqtt_byte>(value);
      break;
    case 0x25:
      properties.retain_available = static_cast<mqtt_byte>(value);
      break;
    case 0x27:
      properties.maximum_packet_size = value;
      break;
    default:
      break;
  }
  return properties;
}

/* A server that sent a CONNACK with one property, so the server decoder enforces it. */
EndpointPtr server_announcing(uint8_t identifier, uint32_t value, const Configure &configure = {}) {
  mqtt_properties properties = one_property(identifier, value);
  mqtt_connack_message connack = connack_message();
  connack.properties = &properties;
  return connected_server(connect_v5(), connack, configure);
}

/* A client that sent a CONNECT with one property, so the client decoder enforces it. */
EndpointPtr client_announcing(uint8_t identifier, uint32_t value) {
  mqtt_properties properties = one_property(identifier, value);
  mqtt_connect_message connect = connect_message(5);
  connect.properties = &properties;
  return connected_client(connect, connack_v5());
}

/* A server that received a CONNECT with these properties, so the server encoder enforces them. */
EndpointPtr server_told(const Bytes &properties) {
  return connected_server(connect_v5(props(properties)), connack_message());
}

/* A client that received a CONNACK with these properties, so the client encoder enforces them. */
EndpointPtr client_told(const Bytes &properties) {
  return connected_client(connect_message(5), connack_v5(props(properties)));
}

EndpointPtr told(mqtt_codec_mode mode, const Bytes &properties) {
  return mode == MQTT_CODEC_MODE_SERVER ? server_told(properties) : client_told(properties);
}

mqtt_publish_message publish_message(
    const char *topic, unsigned qos = 0, mqtt_int2 packet_identifier = 0, const char *payload = "") {
  mqtt_publish_message message{};
  message.qos = qos & 3u;
  message.topic_name = utf8(topic);
  message.packet_identifier = packet_identifier;
  message.payload = payload_of(payload);
  return message;
}

/* Every property that a client can put in a PUBLISH, in increasing order of identifier. */
const Bytes CLIENT_PROPERTIES = prop_byte(0x01, 1) + prop_u32(0x02, 3600) + prop_str(0x03, "text/plain") +
                                prop_str(0x08, "reply/to") + prop_bin(0x09, hex("00 01 ff")) + prop_u16(0x23, 10) +
                                prop_user("k", "v") + prop_user("k", "w");

/* Every property that a server can put in a PUBLISH, with three Subscription Identifiers. */
const Bytes SERVER_PROPERTIES = prop_byte(0x01, 0) + prop_u32(0x02, 0) + prop_str(0x03, "") + prop_str(0x08, "r") +
                                prop_bin(0x09, {}) + prop_vbi(0x0B, 5) + prop_vbi(0x0B, 268435455) + prop_vbi(0x0B, 5) +
                                prop_u16(0x23, 5) + prop_user("", "");

const Configure validate_payloads = [](mqtt_codec_settings &s) {
  s.validate_utf8_payloads = 1;
};

Factory validating(mqtt_codec_mode mode) {
  if (mode == MQTT_CODEC_MODE_SERVER) {
    return [] {
      return connected_server(5, validate_payloads);
    };
  }
  return [] {
    return connected_client(5, validate_payloads);
  };
}

/* Records the length and total length of every payload chunk. */
std::vector<std::pair<size_t, size_t>> payload_chunks;

mqtt_result record_payload_chunk(mqtt_codec *, const mqtt_byte *, size_t length, size_t total_length) {
  payload_chunks.emplace_back(length, total_length);
  return MQTT_RESULT_DONE;
}

} // namespace

/**
 * DECODER: FIXED HEADER AND VARIABLE HEADER
 */

TEST_CASE(
    "v5 PUBLISH: the receiver decodes a QoS 0 PUBLISH, which has no Packet Identifier [MQTT-3.3.2-1]", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes bytes = hex("30 08 00 03 61 2f 62 00 68 69");

  Decoded result = decode_checked(receiver(mode), bytes);

  INFO("receiver " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 10);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a/b\"",
                               "publish_properties_begin length=0",
                               "payload=\"hi\"",
                               publish_end(0, 0, 0, 0) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE(
    "v5 PUBLISH: the receiver decodes the Packet Identifier of a QoS 1 PUBLISH after the Topic Name", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes bytes = hex("32 0a 00 03 61 2f 62 00 0a 00 68 69");

  Decoded result = decode_checked(receiver(mode), bytes);

  INFO("receiver " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 12);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a/b\"",
                               "publish_properties_begin length=0",
                               "payload=\"hi\"",
                               publish_end(0, 1, 0, 10) });
}

TEST_CASE("v5 PUBLISH: the receiver decodes the RETAIN flag of a QoS 0 PUBLISH", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  int retain = GENERATE(0, 1);
  Bytes bytes = packet(static_cast<uint8_t>(0x30 | retain), str("a") + props() + raw("x"));

  Decoded result = decode_checked(receiver(mode), bytes);

  INFO("receiver " << role(mode) << ", retain " << retain);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == publish_end(0, 0, retain, 0));
}

TEST_CASE(
    "v5 PUBLISH: the receiver decodes the DUP, QoS, and RETAIN flags of a QoS 1 or QoS 2 PUBLISH", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  int first_byte, dup, qos, retain;
  std::tie(first_byte, dup, qos, retain) = GENERATE(table<int, int, int, int>({ { 0x32, 0, 1, 0 },
      { 0x33, 0, 1, 1 },
      { 0x34, 0, 2, 0 },
      { 0x35, 0, 2, 1 },
      { 0x3A, 1, 1, 0 },
      { 0x3B, 1, 1, 1 },
      { 0x3C, 1, 2, 0 },
      { 0x3D, 1, 2, 1 } }));
  Bytes bytes = packet(static_cast<uint8_t>(first_byte), str("a") + u16(0xFFFF) + props() + raw("x"));

  Decoded result = decode_checked(receiver(mode), bytes);

  INFO("receiver " << role(mode) << ", first byte " << first_byte);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a\"",
                               "publish_properties_begin length=0",
                               "payload=\"x\"",
                               publish_end(dup, qos, retain, 65535) });
}

TEST_CASE("v5 PUBLISH: the receiver rejects QoS 3 as a Malformed Packet [MQTT-3.3.1-4]", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  uint8_t first_byte = GENERATE(0x36, 0x37, 0x3E, 0x3F);
  Bytes bytes = packet(first_byte, str("a") + u16(1) + props());

  Decoded result = decode_checked(receiver(mode), bytes);

  INFO("receiver " << role(mode) << ", first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "v5 PUBLISH: the receiver rejects DUP 1 on a QoS 0 PUBLISH as a Malformed Packet [MQTT-3.3.1-2]", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  uint8_t first_byte = GENERATE(0x38, 0x39);
  Bytes bytes = packet(first_byte, str("a") + props());

  Decoded result = decode_checked(receiver(mode), bytes);

  INFO("receiver " << role(mode) << ", first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "v5 PUBLISH: the receiver accepts a Topic Name with any valid UTF-8 characters [MQTT-3.3.2-1]", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes topic = hex("00 0c 2f 61 20 62 2f c3 bc 2f f0 9f 98 80");

  Decoded result = decode_checked(receiver(mode), packet(0x30, topic + props()));

  INFO("receiver " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"/a b/\\xc3\\xbc/\\xf0\\x9f\\x98\\x80\"",
                               "publish_properties_begin length=0",
                               "payload=\"\"",
                               publish_end(0, 0, 0, 0) });
}

TEST_CASE("v5 PUBLISH: the receiver rejects a Topic Name that is not valid UTF-8 [MQTT-3.3.2-1]", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes topic = GENERATE(hex("00 01 ff"),
      hex("00 02 61 80"),
      hex("00 02 c3 28"),
      hex("00 03 ed a0 80"),
      hex("00 02 c0 80"),
      hex("00 01 00"),
      hex("00 02 61 c3"));

  Decoded result = decode_checked(receiver(mode), packet(0x30, topic + props()));

  INFO("receiver " << role(mode) << ", topic " << to_hex(topic));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "publish_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 PUBLISH: the receiver rejects a wildcard in the Topic Name as a Protocol Error [MQTT-3.3.2-2]",
    "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  std::string topic;
  int wildcard_offset;
  std::tie(topic, wildcard_offset) = GENERATE(
      table<std::string, int>({ { "+", 4 }, { "#", 4 }, { "a/+", 6 }, { "a/#", 6 }, { "a/+/b", 6 }, { "+/a", 4 }, { "a#", 5 } }));

  Decoded result = decode_checked(receiver(mode), packet(0x30, str(topic) + props()));

  INFO("receiver " << role(mode) << ", topic " << topic);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == static_cast<size_t>(wildcard_offset));
  REQUIRE(result.events == Events{ "publish_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "v5 PUBLISH: the receiver rejects an empty Topic Name without a Topic Alias as a Protocol Error", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);

  Decoded result = decode_checked(receiver(mode), packet(0x30, str("") + props(prop_u32(0x02, 5)) + raw("x")));

  INFO("receiver " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(
      result.events ==
      Events{ "publish_begin", "topic_name=\"\"", "publish_properties_begin length=5", "property message_expiry_interval=5" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 PUBLISH: the receiver rejects Packet Identifier 0 on a QoS 1 or QoS 2 PUBLISH", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  uint8_t first_byte = GENERATE(0x32, 0x34);
  Bytes bytes = packet(first_byte, str("a") + u16(0) + props());

  Decoded result = decode_checked(receiver(mode), bytes);

  INFO("receiver " << role(mode) << ", first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 6);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"a\"" });
}

TEST_CASE("v5 PUBLISH: the receiver rejects a PUBLISH that ends before its fields", "[v5][publish][decoder]") {
  Bytes bytes = GENERATE(hex("30 00"),
      packet(0x30, u16(3) + raw("ab")),
      packet(0x30, str("a")),
      packet(0x32, str("a")),
      packet(0x32, str("a") + u8(0)),
      packet(0x32, str("a") + u16(1)),
      packet(0x30, str("a") + vbi(4) + prop_byte(0x01, 1)),
      packet(0x30, str("a") + vbi(1) + prop_byte(0x01, 1)),
      packet(0x30, str("a") + vbi(3) + u8(0x08) + u16(5) + raw("ab")));

  Decoded result = decode_checked(a_connected_server, bytes);

  INFO("bytes " << to_hex(bytes));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

/**
 * DECODER: PAYLOAD
 */

TEST_CASE(
    "v5 PUBLISH: the receiver reads the payload as the rest of the packet, with no length prefix", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes bytes = packet(0x30, str("a") + props() + str("hi")) + packet(0x30, str("b") + props() + raw("x"));

  Decoded result = decode_checked(receiver(mode), bytes);

  INFO("receiver " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a\"",
                               "publish_properties_begin length=0",
                               "payload=\"\\x00\\x02hi\"",
                               publish_end(0, 0, 0, 0),
                               "publish_begin",
                               "topic_name=\"b\"",
                               "publish_properties_begin length=0",
                               "payload=\"x\"",
                               publish_end(0, 0, 0, 0) });
}

TEST_CASE("v5 PUBLISH: the receiver reports an empty payload as one empty chunk", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  uint8_t first_byte = GENERATE(0x30, 0x32);
  Bytes variable_header = first_byte == 0x30 ? str("a") + props() : str("a") + u16(1) + props();

  Decoded result = decode_checked(receiver(mode), packet(first_byte, variable_header));

  INFO("receiver " << role(mode) << ", first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a\"",
                               "publish_properties_begin length=0",
                               "payload=\"\"",
                               publish_end(0, first_byte == 0x30 ? 0 : 1, 0, first_byte == 0x30 ? 0 : 1) });
}

TEST_CASE("v5 PUBLISH: the receiver passes every byte value in the payload unchanged", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes payload = every_byte();

  Decoded result = decode_checked(receiver(mode), packet(0x32, str("a") + u16(9) + props() + payload));

  INFO("receiver " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a\"",
                               "publish_properties_begin length=0",
                               payload_event(payload),
                               publish_end(0, 1, 0, 9) });
}

TEST_CASE("v5 PUBLISH: the receiver decodes a payload larger than 65,535 bytes", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes payload = large_payload();
  Bytes bytes = packet(0x30, str("a") + props() + payload);

  Decoded result = decode_checked(receiver(mode), bytes);

  INFO("receiver " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a\"",
                               "publish_properties_begin length=0",
                               payload_event(payload),
                               publish_end(0, 0, 0, 0) });
}

TEST_CASE(
    "v5 PUBLISH: the receiver delivers a large payload in chunks that carry the full size_t length", "[v5][publish][decoder]") {
  payload_chunks.clear();
  EndpointPtr server = connected_server(5, [](mqtt_codec_settings &s) {
    s.on_publish_payload = record_payload_chunk;
  });
  Bytes bytes = packet(0x30, str("a") + props() + large_payload());
  Bytes first(bytes.begin(), bytes.begin() + 30000);
  Bytes second(bytes.begin() + 30000, bytes.begin() + 60000);
  Bytes third(bytes.begin() + 60000, bytes.end());

  REQUIRE(decode(*server, first).result == MQTT_RESULT_DONE);
  REQUIRE(decode(*server, second).result == MQTT_RESULT_DONE);
  REQUIRE(decode(*server, third).result == MQTT_RESULT_DONE);

  std::set<size_t> totals;
  size_t received = 0;
  for (const auto &chunk : payload_chunks) {
    totals.insert(chunk.second);
    received += chunk.first;
  }
  REQUIRE(payload_chunks.size() >= 3);
  REQUIRE(totals == std::set<size_t>{ LARGE });
  REQUIRE(received == LARGE);
}

TEST_CASE("v5 PUBLISH: the receiver rejects a payload that is not UTF-8 when the Payload Format Indicator is 1 and "
          "validation is on",
    "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes payload = GENERATE(hex("ff"), hex("61 80 62"), hex("c0 80"), hex("ed a0 80"), hex("f4 90 80 80"), hex("61 e2 82"));
  Bytes bytes = packet(0x30, str("a") + props(prop_byte(0x01, 1)) + payload);

  Decoded result = decode_checked(validating(mode), bytes);

  INFO("receiver " << role(mode) << ", payload " << to_hex(payload));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PAYLOAD_FORMAT_INVALID);
  REQUIRE(
      result.events ==
      Events{ "publish_begin", "topic_name=\"a\"", "publish_properties_begin length=2", "property payload_format_indicator=1" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "v5 PUBLISH: the receiver reports the offset of the first byte that is not UTF-8 in a payload", "[v5][publish][decoder]") {
  Bytes bytes = packet(0x30, str("a") + props(prop_byte(0x01, 1)) + raw("ok") + hex("ff") + raw("no"));

  Decoded result = decode_checked(validating(MQTT_CODEC_MODE_SERVER), bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PAYLOAD_FORMAT_INVALID);
  REQUIRE(result.consumed == 10);
}

TEST_CASE("v5 PUBLISH: the receiver accepts a UTF-8 payload when the Payload Format Indicator is 1 and validation is "
          "on",
    "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes payload = raw("h") + hex("c3 a9 e2 82 ac f0 9f 98 80");
  Bytes bytes = packet(0x30, str("a") + props(prop_byte(0x01, 1)) + payload);

  Decoded result = decode_checked(validating(mode), bytes);

  INFO("receiver " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a\"",
                               "publish_properties_begin length=2",
                               "property payload_format_indicator=1",
                               payload_event(payload),
                               publish_end(0, 0, 0, 0) });
}

TEST_CASE("v5 PUBLISH: the receiver accepts a payload that is not UTF-8 without a Payload Format Indicator of 1",
    "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes properties;
  Events property_events;
  std::tie(properties, property_events) = GENERATE(table<Bytes, Events>({
      { Bytes{}, Events{ "publish_properties_begin length=0" } },
      { prop_byte(0x01, 0), Events{ "publish_properties_begin length=2", "property payload_format_indicator=0" } },
  }));
  Bytes bytes = packet(0x30, str("a") + props(properties) + hex("ff fe"));

  Decoded result = decode_checked(validating(mode), bytes);

  INFO("receiver " << role(mode) << ", properties " << to_hex(properties));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == concat(concat(Events{ "publish_begin", "topic_name=\"a\"" }, property_events),
                               Events{ "payload=\"\\xff\\xfe\"", publish_end(0, 0, 0, 0) }));
}

TEST_CASE("v5 PUBLISH: the receiver accepts a payload that is not UTF-8 when validation is off", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes bytes = packet(0x30, str("a") + props(prop_byte(0x01, 1)) + hex("ff fe"));

  Decoded result = decode_checked(receiver(mode), bytes);

  INFO("receiver " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a\"",
                               "publish_properties_begin length=2",
                               "property payload_format_indicator=1",
                               "payload=\"\\xff\\xfe\"",
                               publish_end(0, 0, 0, 0) });
}

/**
 * DECODER: PROPERTIES
 */

TEST_CASE(
    "v5 PUBLISH: the server decodes every property a client can send [MQTT-3.3.2-13] [MQTT-3.3.2-19]", "[v5][publish][decoder]") {
  Factory alias_server = [] {
    return server_announcing(0x22, 10);
  };
  Bytes bytes = packet(0x32, str("a/b") + u16(7) + props(CLIENT_PROPERTIES) + raw("hi"));

  Decoded result = decode_checked(alias_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a/b\"",
                               "publish_properties_begin length=" + std::to_string(CLIENT_PROPERTIES.size()),
                               "property payload_format_indicator=1",
                               "property message_expiry_interval=3600",
                               "property content_type=\"text/plain\"",
                               "property response_topic=\"reply/to\"",
                               "property correlation_data=\"\\x00\\x01\\xff\"",
                               "property topic_alias=10",
                               "property user_property=\"k\"=\"v\"",
                               "property user_property=\"k\"=\"w\"",
                               "payload=\"hi\"",
                               publish_end(0, 1, 0, 7) });
}

TEST_CASE("v5 PUBLISH: the client decodes every property a server can send, with repeated Subscription Identifiers",
    "[v5][publish][decoder]") {
  Factory alias_client = [] {
    return client_announcing(0x22, 5);
  };
  Bytes bytes = packet(0x30, str("a") + props(SERVER_PROPERTIES) + raw("x"));

  Decoded result = decode_checked(alias_client, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a\"",
                               "publish_properties_begin length=" + std::to_string(SERVER_PROPERTIES.size()),
                               "property payload_format_indicator=0",
                               "property message_expiry_interval=0",
                               "property content_type=\"\"",
                               "property response_topic=\"r\"",
                               "property correlation_data=\"\"",
                               "property subscription_identifier=5",
                               "property subscription_identifier=268435455",
                               "property subscription_identifier=5",
                               "property topic_alias=5",
                               "property user_property=\"\"=\"\"",
                               "payload=\"x\"",
                               publish_end(0, 0, 0, 0) });
}

TEST_CASE("v5 PUBLISH: the receiver accepts properties in any order and reports them in wire order", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes properties = prop_user("b", "2") + prop_u32(0x02, 0xFFFFFFFF) + prop_user("a", "1") + prop_byte(0x01, 0);

  Decoded result = decode_checked(receiver(mode), packet(0x30, str("t") + props(properties)));

  INFO("receiver " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"t\"",
                               "publish_properties_begin length=" + std::to_string(properties.size()),
                               "property user_property=\"b\"=\"2\"",
                               "property message_expiry_interval=4294967295",
                               "property user_property=\"a\"=\"1\"",
                               "property payload_format_indicator=0",
                               "payload=\"\"",
                               publish_end(0, 0, 0, 0) });
}

TEST_CASE("v5 PUBLISH: the receiver rejects a PUBLISH property repeated", "[v5][publish][decoder]") {
  Factory alias_server = [] {
    return server_announcing(0x22, 10);
  };
  Bytes property;
  std::string event;
  std::tie(property, event) = GENERATE(table<Bytes, std::string>({
      { prop_byte(0x01, 1), "property payload_format_indicator=1" },
      { prop_u32(0x02, 1), "property message_expiry_interval=1" },
      { prop_str(0x03, "t"), "property content_type=\"t\"" },
      { prop_str(0x08, "r"), "property response_topic=\"r\"" },
      { prop_bin(0x09, raw("c")), "property correlation_data=\"c\"" },
      { prop_u16(0x23, 1), "property topic_alias=1" },
  }));
  Bytes bytes = packet(0x30, str("a") + props(property + property) + raw("x"));

  Decoded result = decode_checked(alias_server, bytes);

  INFO("property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(
      result.events ==
      Events{
          "publish_begin", "topic_name=\"a\"", "publish_properties_begin length=" + std::to_string(2 * property.size()), event });
}

TEST_CASE("v5 PUBLISH: the server rejects a Subscription Identifier from a client [MQTT-3.3.4-6]", "[v5][publish][decoder]") {
  Bytes bytes = packet(0x30, str("a") + props(prop_vbi(0x0B, 1)) + raw("x"));

  Decoded result = decode_checked(a_connected_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 PUBLISH: the client rejects a Subscription Identifier of 0", "[v5][publish][decoder]") {
  Bytes bytes = packet(0x30, str("a") + props(prop_vbi(0x0B, 0)) + raw("x"));

  Decoded result = decode_checked(a_connected_client, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"a\"", "publish_properties_begin length=2" });
}

TEST_CASE("v5 PUBLISH: the client rejects a Subscription Identifier above 268,435,455, which needs five bytes",
    "[v5][publish][decoder]") {
  Bytes property = u8(0x0B) + hex("80 80 80 80 01");
  Bytes bytes = packet(0x30, str("a") + props(property) + raw("x"));

  Decoded result = decode_checked(a_connected_client, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"a\"", "publish_properties_begin length=6" });
}

TEST_CASE("v5 PUBLISH: the receiver rejects a property that PUBLISH does not allow", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes property = GENERATE(prop_u32(0x11, 1),
      prop_str(0x12, "id"),
      prop_u16(0x13, 1),
      prop_str(0x15, "m"),
      prop_bin(0x16, raw("d")),
      prop_byte(0x17, 1),
      prop_u32(0x18, 1),
      prop_byte(0x19, 1),
      prop_str(0x1A, "r"),
      prop_str(0x1C, "s"),
      prop_str(0x1F, "r"),
      prop_u16(0x21, 1),
      prop_u16(0x22, 1),
      prop_byte(0x24, 1),
      prop_byte(0x25, 1),
      prop_u32(0x27, 100),
      prop_byte(0x28, 1),
      prop_byte(0x29, 1),
      prop_byte(0x2A, 1));
  Bytes bytes = packet(0x30, str("a") + props(property) + raw("x"));

  Decoded result = decode_checked(receiver(mode), bytes);

  INFO("receiver " << role(mode) << ", property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events ==
          Events{ "publish_begin", "topic_name=\"a\"", "publish_properties_begin length=" + std::to_string(property.size()) });
}

TEST_CASE("v5 PUBLISH: the receiver rejects an unknown property identifier", "[v5][publish][decoder]") {
  Bytes property = GENERATE(hex("00 00"), hex("04 00"), hex("0a 00"), hex("2b 00"), hex("7f 00"), hex("80 01 00"));
  Bytes bytes = packet(0x30, str("a") + props(property) + raw("x"));

  Decoded result = decode_checked(a_connected_server, bytes);

  INFO("property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 PUBLISH: the receiver rejects a Payload Format Indicator other than 0 or 1", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  uint8_t value = GENERATE(2, 0x80, 0xFF);
  Bytes bytes = packet(0x30, str("a") + props(prop_byte(0x01, value)) + raw("x"));

  Decoded result = decode_checked(receiver(mode), bytes);

  INFO("receiver " << role(mode) << ", value " << int(value));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"a\"", "publish_properties_begin length=2" });
}

TEST_CASE("v5 PUBLISH: the receiver rejects a wildcard in the Response Topic [MQTT-3.3.2-14]", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  std::string topic = GENERATE("reply/#", "+", "a/+/b", "#");
  Bytes bytes = packet(0x30, str("a") + props(prop_str(0x08, topic)) + raw("x"));

  Decoded result = decode_checked(receiver(mode), bytes);

  INFO("receiver " << role(mode) << ", response topic " << topic);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events ==
          Events{ "publish_begin", "topic_name=\"a\"", "publish_properties_begin length=" + std::to_string(3 + topic.size()) });
}

TEST_CASE("v5 PUBLISH: the receiver rejects a Response Topic or Content Type that is not valid UTF-8 "
          "[MQTT-3.3.2-13] [MQTT-3.3.2-19]",
    "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes property = GENERATE(u8(0x08) + hex("00 01 ff"),
      u8(0x08) + hex("00 03 ed a0 80"),
      u8(0x08) + hex("00 01 00"),
      u8(0x03) + hex("00 02 c0 80"),
      u8(0x03) + hex("00 01 80"),
      u8(0x03) + hex("00 01 00"));
  Bytes bytes = packet(0x30, str("a") + props(property) + raw("x"));

  Decoded result = decode_checked(receiver(mode), bytes);

  INFO("receiver " << role(mode) << ", property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events ==
          Events{ "publish_begin", "topic_name=\"a\"", "publish_properties_begin length=" + std::to_string(property.size()) });
}

/**
 * DECODER: TOPIC ALIAS
 */

TEST_CASE("v5 PUBLISH: the server accepts every Topic Alias from 1 to the Topic Alias Maximum it sent "
          "[MQTT-3.3.2-12]",
    "[v5][publish][decoder]") {
  Factory alias_server = [] {
    return server_announcing(0x22, 10);
  };
  int alias = GENERATE(1, 2, 9, 10);
  Bytes bytes = packet(0x30, str("a/b") + props(prop_u16(0x23, static_cast<uint16_t>(alias))) + raw("x"));

  Decoded result = decode_checked(alias_server, bytes);

  INFO("topic alias " << alias);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a/b\"",
                               "publish_properties_begin length=3",
                               "property topic_alias=" + std::to_string(alias),
                               "payload=\"x\"",
                               publish_end(0, 0, 0, 0) });
}

TEST_CASE("v5 PUBLISH: the client accepts every Topic Alias from 1 to the Topic Alias Maximum it sent "
          "[MQTT-3.3.2-10]",
    "[v5][publish][decoder]") {
  Factory alias_client = [] {
    return client_announcing(0x22, 5);
  };
  int alias = GENERATE(1, 5);
  Bytes bytes = packet(0x30, str("a/b") + props(prop_u16(0x23, static_cast<uint16_t>(alias))) + raw("x"));

  Decoded result = decode_checked(alias_client, bytes);

  INFO("topic alias " << alias);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events[3] == "property topic_alias=" + std::to_string(alias));
}

TEST_CASE("v5 PUBLISH: the receiver accepts an empty Topic Name with a Topic Alias, and leaves the alias map to the "
          "application",
    "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Factory alias_receiver = mode == MQTT_CODEC_MODE_SERVER ? Factory([] {
    return server_announcing(0x22, 10);
  })
                                                          : Factory([] {
                                                              return client_announcing(0x22, 10);
                                                            });
  Bytes bytes = packet(0x32, str("") + u16(3) + props(prop_u16(0x23, 4)) + raw("x"));

  Decoded result = decode_checked(alias_receiver, bytes);

  INFO("receiver " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"\"",
                               "publish_properties_begin length=3",
                               "property topic_alias=4",
                               "payload=\"x\"",
                               publish_end(0, 1, 0, 3) });
}

TEST_CASE("v5 PUBLISH: the receiver rejects Topic Alias 0 [MQTT-3.3.2-8]", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Factory alias_receiver = mode == MQTT_CODEC_MODE_SERVER ? Factory([] {
    return server_announcing(0x22, 10);
  })
                                                          : Factory([] {
                                                              return client_announcing(0x22, 10);
                                                            });
  Bytes bytes = packet(0x30, str("a") + props(prop_u16(0x23, 0)) + raw("x"));

  Decoded result = decode_checked(alias_receiver, bytes);

  INFO("receiver " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_TOPIC_ALIAS_INVALID);
  REQUIRE(result.consumed == 8);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"a\"", "publish_properties_begin length=3" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 PUBLISH: the receiver rejects a Topic Alias above the Topic Alias Maximum it sent", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Factory alias_receiver = mode == MQTT_CODEC_MODE_SERVER ? Factory([] {
    return server_announcing(0x22, 10);
  })
                                                          : Factory([] {
                                                              return client_announcing(0x22, 10);
                                                            });
  int alias = GENERATE(11, 0xFFFF);
  Bytes bytes = packet(0x30, str("a") + props(prop_u16(0x23, static_cast<uint16_t>(alias))) + raw("x"));

  Decoded result = decode_checked(alias_receiver, bytes);

  INFO("receiver " << role(mode) << ", topic alias " << alias);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_TOPIC_ALIAS_INVALID);
  REQUIRE(result.consumed == 8);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"a\"", "publish_properties_begin length=3" });
}

TEST_CASE(
    "v5 PUBLISH: the receiver rejects any Topic Alias when it sent no Topic Alias Maximum, or 0", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  int announced = GENERATE(-1, 0);
  Factory make = mode == MQTT_CODEC_MODE_SERVER ? (announced < 0 ? a_connected_server : Factory([] {
    return server_announcing(0x22, 0);
  }))
                                                : (announced < 0 ? a_connected_client : Factory([] {
                                                    return client_announcing(0x22, 0);
                                                  }));
  Bytes bytes = packet(0x30, str("a") + props(prop_u16(0x23, 1)) + raw("x"));

  Decoded result = decode_checked(make, bytes);

  INFO("receiver " << role(mode) << ", announced " << announced);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_TOPIC_ALIAS_INVALID);
  REQUIRE(result.consumed == 8);
}

/**
 * DECODER: ANNOUNCED LIMITS
 */

TEST_CASE("v5 PUBLISH: the receiver accepts a PUBLISH equal to the Maximum Packet Size it sent", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Factory small = mode == MQTT_CODEC_MODE_SERVER ? Factory([] {
    return server_announcing(0x27, 20);
  })
                                                 : Factory([] {
                                                     return client_announcing(0x27, 20);
                                                   });
  Bytes bytes = packet(0x30, str("a") + props() + repeat('x', 14));

  Decoded result = decode_checked(small, bytes);

  INFO("receiver " << role(mode));
  REQUIRE(bytes.size() == 20);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == publish_end(0, 0, 0, 0));
}

TEST_CASE("v5 PUBLISH: the receiver rejects a PUBLISH larger than the Maximum Packet Size it sent", "[v5][publish][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Factory small = mode == MQTT_CODEC_MODE_SERVER ? Factory([] {
    return server_announcing(0x27, 20);
  })
                                                 : Factory([] {
                                                     return client_announcing(0x27, 20);
                                                   });
  Bytes bytes = packet(0x30, str("a") + props() + repeat('x', 15));

  Decoded result = decode_checked(small, bytes);

  INFO("receiver " << role(mode));
  REQUIRE(bytes.size() == 21);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(result.consumed == 1);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 PUBLISH: the server rejects a QoS above the Maximum QoS it sent", "[v5][publish][decoder]") {
  int maximum_qos, first_byte;
  std::tie(maximum_qos, first_byte) =
      GENERATE(table<int, int>({ { 0, 0x32 }, { 0, 0x34 }, { 0, 0x3D }, { 1, 0x34 }, { 1, 0x35 } }));
  Factory limited = maximum_qos == 0 ? Factory([] {
    return server_announcing(0x24, 0);
  })
                                     : Factory([] {
                                         return server_announcing(0x24, 1);
                                       });
  Bytes bytes = packet(static_cast<uint8_t>(first_byte), str("a") + u16(1) + props());

  Decoded result = decode_checked(limited, bytes);

  INFO("maximum QoS " << maximum_qos << ", first byte " << first_byte);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_QOS_NOT_SUPPORTED);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 PUBLISH: the server accepts a QoS up to the Maximum QoS it sent", "[v5][publish][decoder]") {
  int maximum_qos, qos;
  std::tie(maximum_qos, qos) = GENERATE(table<int, int>({ { 0, 0 }, { 1, 0 }, { 1, 1 } }));
  Factory limited = maximum_qos == 0 ? Factory([] {
    return server_announcing(0x24, 0);
  })
                                     : Factory([] {
                                         return server_announcing(0x24, 1);
                                       });
  Bytes bytes = qos == 0 ? packet(0x30, str("a") + props()) : packet(0x32, str("a") + u16(1) + props());

  Decoded result = decode_checked(limited, bytes);

  INFO("maximum QoS " << maximum_qos << ", QoS " << qos);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == publish_end(0, qos, 0, qos));
}

TEST_CASE("v5 SUBSCRIBE: a server with a Maximum QoS of 0 accepts a SUBSCRIBE that requests QoS 2 [MQTT-3.2.2-10]",
    "[v5][publish][decoder]") {
  Factory limited = [] {
    return server_announcing(0x24, 0);
  };
  Bytes bytes = packet(0x82, u16(1) + props() + str("a/b") + u8(0x02));

  Decoded result = decode_checked(limited, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=0",
                               "topic_filter=\"a/b\"",
                               "subscription_options qos=2 no_local=0 retain_as_published=0 retain_handling=0",
                               "subscribe_end packet_identifier=1" });
}

TEST_CASE("v5 PUBLISH: the server rejects RETAIN 1 after it sent Retain Available 0", "[v5][publish][decoder]") {
  Factory no_retain = [] {
    return server_announcing(0x25, 0);
  };
  Bytes bytes = GENERATE(packet(0x31, str("a") + props()), packet(0x33, str("a") + u16(1) + props()));

  Decoded result = decode_checked(no_retain, bytes);

  INFO("bytes " << to_hex(bytes));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_RETAIN_NOT_SUPPORTED);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 PUBLISH: the server accepts RETAIN 0 after it sent Retain Available 0", "[v5][publish][decoder]") {
  Factory no_retain = [] {
    return server_announcing(0x25, 0);
  };

  Decoded result = decode_checked(no_retain, packet(0x30, str("a") + props()));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == publish_end(0, 0, 0, 0));
}

/**
 * DECODER: CONNECTION STATE
 */

TEST_CASE("v5 PUBLISH: the client rejects a PUBLISH before the CONNACK", "[v5][publish][decoder]") {
  Factory connecting = [] {
    return client_after(connect_message(5));
  };

  Decoded result = decode_checked(connecting, packet(0x30, str("a") + props()));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
}

TEST_CASE("v5 PUBLISH: the server accepts a PUBLISH before it sends the CONNACK", "[v5][publish][decoder]") {
  Factory connecting = [] {
    return server_after(connect_v5());
  };

  Decoded result = decode_checked(connecting, packet(0x32, str("a") + u16(1) + props()));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == publish_end(0, 1, 0, 1));
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

/**
 * ENCODER
 */

TEST_CASE("v5 PUBLISH: the sender encodes a QoS 0 PUBLISH without a Packet Identifier", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  mqtt_int2 packet_identifier = GENERATE(0, 7);
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(publish_message("a/b", 0, packet_identifier, "hi")));

  INFO("sender " << role(mode) << ", packet identifier " << packet_identifier);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("30 08 00 03 61 2f 62 00 68 69"));
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 PUBLISH: the sender encodes a QoS 1 PUBLISH with its Packet Identifier", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(publish_message("a/b", 1, 10, "hi")));

  INFO("sender " << role(mode));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("32 0a 00 03 61 2f 62 00 0a 00 68 69"));
}

TEST_CASE("v5 PUBLISH: the sender encodes the DUP, QoS, and RETAIN flags", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  int first_byte, dup, qos, retain;
  std::tie(first_byte, dup, qos, retain) = GENERATE(table<int, int, int, int>(
      { { 0x31, 0, 0, 1 }, { 0x33, 0, 1, 1 }, { 0x34, 0, 2, 0 }, { 0x3A, 1, 1, 0 }, { 0x3D, 1, 2, 1 } }));
  mqtt_publish_message message = publish_message("a", static_cast<unsigned>(qos), 0xFFFF, "x");
  message.dup = static_cast<unsigned>(dup) & 1u;
  message.retain = static_cast<unsigned>(retain) & 1u;
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode) << ", first byte " << first_byte);
  Bytes packet_identifier = qos == 0 ? Bytes{} : u16(0xFFFF);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(static_cast<uint8_t>(first_byte), str("a") + packet_identifier + props() + raw("x")));
}

TEST_CASE("v5 PUBLISH: the client encodes every property a client can send, in increasing order of identifier",
    "[v5][publish][encoder]") {
  static const Bytes correlation = hex("00 01 ff");
  const mqtt_user_property users[] = { { utf8("k"), utf8("v") }, { utf8("k"), utf8("w") } };
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x23) | MQTT_PROPERTY(0x09) | MQTT_PROPERTY(0x08) | MQTT_PROPERTY(0x03) |
                       MQTT_PROPERTY(0x02) | MQTT_PROPERTY(0x01);
  properties.payload_format_indicator = 1;
  properties.message_expiry_interval = 3600;
  properties.content_type = utf8("text/plain");
  properties.response_topic = utf8("reply/to");
  properties.correlation_data = binary(correlation);
  properties.topic_alias = 10;
  properties.user_properties = users;
  properties.user_properties_count = 2;
  mqtt_publish_message message = publish_message("a/b", 1, 7, "hi");
  message.properties = &properties;
  EndpointPtr client = client_told(prop_u16(0x22, 10));

  Encoded encoded = encode(*client, message_of(message));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0x32, str("a/b") + u16(7) + props(CLIENT_PROPERTIES) + raw("hi")));
}

TEST_CASE("v5 PUBLISH: the server encodes every property a server can send, with Subscription Identifiers in array "
          "order",
    "[v5][publish][encoder]") {
  const mqtt_intv identifiers[] = { 5, 268435455, 5 };
  const mqtt_user_property users[] = { { utf8(""), utf8("") } };
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x01) | MQTT_PROPERTY(0x02) | MQTT_PROPERTY(0x03) | MQTT_PROPERTY(0x08) |
                       MQTT_PROPERTY(0x09) | MQTT_PROPERTY(0x23);
  properties.payload_format_indicator = 0;
  properties.message_expiry_interval = 0;
  properties.content_type = utf8("");
  properties.response_topic = utf8("r");
  properties.correlation_data = binary("");
  properties.subscription_identifiers = identifiers;
  properties.subscription_identifiers_count = 3;
  properties.topic_alias = 5;
  properties.user_properties = users;
  properties.user_properties_count = 1;
  mqtt_publish_message message = publish_message("a", 0, 0, "x");
  message.properties = &properties;
  EndpointPtr server = server_told(prop_u16(0x22, 5));

  Encoded encoded = encode(*server, message_of(message));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0x30, str("a") + props(SERVER_PROPERTIES) + raw("x")));
}

TEST_CASE("v5 PUBLISH: the sender encodes an empty property list as a Property Length of 0", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  mqtt_properties empty{};
  mqtt_publish_message message = publish_message("a/b", 0, 0, "hi");
  message.properties = &empty;
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("30 08 00 03 61 2f 62 00 68 69"));
}

TEST_CASE("v5 PUBLISH: the sender encodes an empty payload and a payload with every byte value", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  static const Bytes empty;
  static const Bytes all = every_byte();
  const Bytes &payload = GENERATE(std::cref(empty), std::cref(all));
  mqtt_publish_message message = publish_message("a", 2, 3);
  message.payload = payload_of(payload);
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode) << ", payload size " << payload.size());
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0x34, str("a") + u16(3) + props() + payload));
}

TEST_CASE("v5 PUBLISH: the sender encodes a payload larger than 65,535 bytes", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes payload = large_payload();
  mqtt_publish_message message = publish_message("a");
  message.payload = payload_of(payload);
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0x30, str("a") + props() + payload));
}

TEST_CASE("v5 PUBLISH: the sender leaves out a payload with NULL data, and the peer decodes the bytes plus the "
          "payload",
    "[v5][publish][encoder][decoder]") {
  Pair pair = connected_pair(5);
  mqtt_publish_message message = publish_message("a/b", 1, 1);
  message.payload = mqtt_payload{ 5, nullptr };
  mqtt_message whole_message = message_of(message);
  Bytes whole = packet(0x32, str("a/b") + u16(1) + props() + raw("hello"));
  Bytes header(whole.begin(), whole.end() - 5);

  size_t length = 0;
  REQUIRE(mqtt_codec_encode(&pair.client->codec, &whole_message, nullptr, 0, &length) == MQTT_RESULT_BUFFER_TOO_SMALL);
  REQUIRE(length == header.size());
  Encoded encoded = encode(*pair.client, whole_message);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == header);

  Decoded result = decode(*pair.server, encoded.bytes + raw("hello"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a/b\"",
                               "publish_properties_begin length=0",
                               "payload=\"hello\"",
                               publish_end(0, 1, 0, 1) });
}

TEST_CASE("v5 PUBLISH: the sender counts a large payload with NULL data in the Remaining Length", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  mqtt_publish_message message = publish_message("a");
  message.payload = mqtt_payload{ LARGE, nullptr };
  Bytes whole = packet(0x30, str("a") + props() + large_payload());
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == Bytes(whole.begin(), whole.end() - static_cast<long>(LARGE)));
}

TEST_CASE("v5 PUBLISH: the sender cannot encode QoS 3 [MQTT-3.3.1-4]", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  EndpointPtr endpoint = sender(mode);
  mqtt_int2 quota = endpoint->codec.send_quota;

  Encoded encoded = encode(*endpoint, message_of(publish_message("a", 3, 1)));

  INFO("sender " << role(mode));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(endpoint->codec.send_quota == quota);
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 PUBLISH: the sender cannot encode DUP 1 on a QoS 0 PUBLISH [MQTT-3.3.1-2]", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  mqtt_publish_message message = publish_message("a");
  message.dup = 1;
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 PUBLISH: the sender cannot encode Packet Identifier 0 on a QoS 1 or QoS 2 PUBLISH", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  unsigned qos = GENERATE(1u, 2u);
  EndpointPtr endpoint = sender(mode);
  mqtt_int2 quota = endpoint->codec.send_quota;

  Encoded encoded = encode(*endpoint, message_of(publish_message("a", qos, 0)));

  INFO("sender " << role(mode) << ", QoS " << qos);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(endpoint->codec.send_quota == quota);
}

TEST_CASE("v5 PUBLISH: the sender cannot encode a wildcard in the Topic Name [MQTT-3.3.2-2]", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  const char *topic = GENERATE("+", "#", "a/+", "a/#", "a/+/b", "a#");
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(publish_message(topic, 1, 1)));

  INFO("sender " << role(mode) << ", topic " << topic);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 PUBLISH: the sender cannot encode an empty Topic Name without a Topic Alias", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(publish_message("", 0, 0, "x")));

  INFO("sender " << role(mode));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 PUBLISH: the sender cannot encode a Topic Name that is not valid UTF-8 [MQTT-3.3.2-1]", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  static const Bytes bad = hex("61 ff");
  static const Bytes null = hex("61 00 62");
  static const Bytes surrogate = hex("ed a0 80");
  const Bytes &topic = GENERATE(std::cref(bad), std::cref(null), std::cref(surrogate));
  mqtt_publish_message message = publish_message("");
  message.topic_name = mqtt_utf8_string{ static_cast<mqtt_int2>(topic.size()), topic.data() };
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode) << ", topic " << to_hex(topic));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 PUBLISH: the sender cannot encode a wildcard in the Response Topic [MQTT-3.3.2-14]", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  const char *topic = GENERATE("reply/#", "+");
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x08);
  properties.response_topic = utf8(topic);
  mqtt_publish_message message = publish_message("a");
  message.properties = &properties;
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode) << ", response topic " << topic);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 PUBLISH: the sender cannot encode a Response Topic or Content Type that is not valid UTF-8 "
          "[MQTT-3.3.2-13] [MQTT-3.3.2-19]",
    "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  static const Bytes bad = hex("72 ff");
  int identifier = GENERATE(0x03, 0x08);
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(identifier);
  properties.content_type = mqtt_utf8_string{ static_cast<mqtt_int2>(bad.size()), bad.data() };
  properties.response_topic = properties.content_type;
  mqtt_publish_message message = publish_message("a");
  message.properties = &properties;
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode) << ", property " << identifier);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 PUBLISH: the sender cannot encode a Payload Format Indicator other than 0 or 1", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x01);
  properties.payload_format_indicator = 2;
  mqtt_publish_message message = publish_message("a");
  message.properties = &properties;
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 PUBLISH: the sender cannot encode a property that PUBLISH does not allow", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  int identifier =
      GENERATE(0x11, 0x12, 0x13, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1C, 0x1F, 0x21, 0x22, 0x24, 0x25, 0x27, 0x28, 0x29, 0x2A);
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(identifier);
  properties.session_expiry_interval = 1;
  properties.assigned_client_identifier = utf8("id");
  properties.server_keep_alive = 1;
  properties.authentication_method = utf8("m");
  properties.authentication_data = binary("d");
  properties.request_problem_information = 1;
  properties.will_delay_interval = 1;
  properties.request_response_information = 1;
  properties.response_information = utf8("r");
  properties.server_reference = utf8("s");
  properties.reason_string = utf8("r");
  properties.receive_maximum = 1;
  properties.topic_alias_maximum = 1;
  properties.maximum_qos = 1;
  properties.retain_available = 1;
  properties.maximum_packet_size = 100;
  properties.wildcard_subscription_available = 1;
  properties.subscription_identifier_available = 1;
  properties.shared_subscription_available = 1;
  mqtt_publish_message message = publish_message("a");
  message.properties = &properties;
  EndpointPtr endpoint = sender(mode);

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode) << ", property " << identifier);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 PUBLISH: the client cannot encode a Subscription Identifier [MQTT-3.3.4-6]", "[v5][publish][encoder]") {
  const mqtt_intv identifiers[] = { 1 };
  mqtt_properties properties{};
  properties.subscription_identifiers = identifiers;
  properties.subscription_identifiers_count = 1;
  mqtt_publish_message message = publish_message("a", 1, 1);
  message.properties = &properties;
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(message));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.send_quota == 65535);
}

TEST_CASE("v5 PUBLISH: the server cannot encode a Subscription Identifier of 0", "[v5][publish][encoder]") {
  const mqtt_intv identifiers[] = { 1, 0 };
  mqtt_properties properties{};
  properties.subscription_identifiers = identifiers;
  properties.subscription_identifiers_count = 2;
  mqtt_publish_message message = publish_message("a");
  message.properties = &properties;
  EndpointPtr server = connected_server(5);

  Encoded encoded = encode(*server, message_of(message));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 PUBLISH: the server cannot encode a Subscription Identifier above 268,435,455", "[v5][publish][encoder]") {
  const mqtt_intv identifiers[] = { 268435456u };
  mqtt_properties properties{};
  properties.subscription_identifiers = identifiers;
  properties.subscription_identifiers_count = 1;
  mqtt_publish_message message = publish_message("a");
  message.properties = &properties;
  EndpointPtr server = connected_server(5);

  Encoded encoded = encode(*server, message_of(message));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

/**
 * ENCODER: LIMITS THE PEER ANNOUNCED
 */

TEST_CASE("v5 PUBLISH: the sender encodes a Topic Alias up to the peer Topic Alias Maximum, with or without a Topic "
          "Name",
    "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  int alias = GENERATE(1, 10);
  const char *topic = GENERATE("a/b", "");
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x23);
  properties.topic_alias = static_cast<mqtt_int2>(alias);
  mqtt_publish_message message = publish_message(topic, 0, 0, "x");
  message.properties = &properties;
  EndpointPtr endpoint = told(mode, prop_u16(0x22, 10));

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode) << ", topic alias " << alias << ", topic \"" << topic << "\"");
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0x30, str(topic) + props(prop_u16(0x23, static_cast<uint16_t>(alias))) + raw("x")));
}

TEST_CASE("v5 PUBLISH: the sender cannot encode Topic Alias 0 [MQTT-3.3.2-8]", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x23);
  properties.topic_alias = 0;
  mqtt_publish_message message = publish_message("a/b");
  message.properties = &properties;
  EndpointPtr endpoint = told(mode, prop_u16(0x22, 10));

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_TOPIC_ALIAS_INVALID);
}

TEST_CASE("v5 PUBLISH: the sender cannot encode a Topic Alias above the peer Topic Alias Maximum [MQTT-3.3.2-9] "
          "[MQTT-3.3.2-11] [MQTT-3.2.2-17] [MQTT-3.1.2-26]",
    "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  int alias = GENERATE(11, 0xFFFF);
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x23);
  properties.topic_alias = static_cast<mqtt_int2>(alias);
  mqtt_publish_message message = publish_message("a/b", 1, 1);
  message.properties = &properties;
  EndpointPtr endpoint = told(mode, prop_u16(0x22, 10));

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode) << ", topic alias " << alias);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_TOPIC_ALIAS_INVALID);
  REQUIRE(endpoint->codec.send_quota == 65535);
}

TEST_CASE("v5 PUBLISH: the sender cannot encode a Topic Alias when the peer announced no Topic Alias Maximum, or 0 "
          "[MQTT-3.2.2-18] [MQTT-3.1.2-27]",
    "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes announced = GENERATE(Bytes{}, prop_u16(0x22, 0));
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x23);
  properties.topic_alias = 1;
  mqtt_publish_message message = publish_message("a/b");
  message.properties = &properties;
  EndpointPtr endpoint = told(mode, announced);

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode) << ", announced " << to_hex(announced));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_TOPIC_ALIAS_INVALID);
}

TEST_CASE("v5 PUBLISH: the sender encodes a PUBLISH equal to the peer Maximum Packet Size", "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  EndpointPtr endpoint = told(mode, prop_u32(0x27, 20));

  Encoded encoded = encode(*endpoint, message_of(publish_message("a", 0, 0, "xxxxxxxxxxxxxx")));

  INFO("sender " << role(mode));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0x30, str("a") + props() + repeat('x', 14)));
  REQUIRE(encoded.bytes.size() == 20);
}

TEST_CASE("v5 PUBLISH: the client cannot encode a PUBLISH larger than the server Maximum Packet Size [MQTT-3.2.2-15]",
    "[v5][publish][encoder]") {
  EndpointPtr client = client_told(prop_u32(0x27, 20));

  Encoded encoded = encode(*client,
      message_of(publish_message("a",
          1,
          1,
          "xxxxxxxxxxxx"
          "x")));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(client->codec.send_quota == 65535);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 PUBLISH: the server cannot encode a PUBLISH larger than the client Maximum Packet Size, and keeps its "
          "state so it can discard the message [MQTT-3.1.2-24] [MQTT-3.1.2-25]",
    "[v5][publish][encoder]") {
  EndpointPtr server = server_told(prop_u32(0x27, 20));

  Encoded encoded = encode(*server,
      message_of(publish_message("a",
          1,
          1,
          "xxxxxxxxxxxx"
          "x")));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(server->codec.send_quota == 65535);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
  REQUIRE(encode(*server, message_of(publish_message("a", 1, 2, "x"))).result == MQTT_RESULT_DONE);
}

TEST_CASE("v5 PUBLISH: the sender counts a payload with NULL data against the peer Maximum Packet Size "
          "[MQTT-3.2.2-15] [MQTT-3.1.2-24]",
    "[v5][publish][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  size_t payload_length;
  mqtt_result expected;
  std::tie(payload_length, expected) =
      GENERATE(table<size_t, mqtt_result>({ { 14, MQTT_RESULT_DONE }, { 15, MQTT_RESULT_ERROR }, { LARGE, MQTT_RESULT_ERROR } }));
  mqtt_publish_message message = publish_message("a");
  message.payload = mqtt_payload{ payload_length, nullptr };
  EndpointPtr endpoint = told(mode, prop_u32(0x27, 20));

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode) << ", payload length " << payload_length);
  REQUIRE(encoded.result == expected);
  REQUIRE(encoded.reason_code == (expected == MQTT_RESULT_DONE ? 0 : MQTT_REASON_CODE_PACKET_TOO_LARGE));
}

TEST_CASE("v5 PUBLISH: the client cannot encode a QoS above the server Maximum QoS [MQTT-3.2.2-11]", "[v5][publish][encoder]") {
  int maximum_qos, qos;
  std::tie(maximum_qos, qos) = GENERATE(table<int, int>({ { 0, 1 }, { 0, 2 }, { 1, 2 } }));
  EndpointPtr client = client_told(prop_byte(0x24, static_cast<uint8_t>(maximum_qos)));

  Encoded encoded = encode(*client, message_of(publish_message("a", static_cast<unsigned>(qos), 1)));

  INFO("maximum QoS " << maximum_qos << ", QoS " << qos);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_QOS_NOT_SUPPORTED);
  REQUIRE(client->codec.send_quota == 65535);
}

TEST_CASE("v5 PUBLISH: the client encodes a QoS up to the server Maximum QoS [MQTT-3.2.2-11]", "[v5][publish][encoder]") {
  int maximum_qos, qos;
  std::tie(maximum_qos, qos) = GENERATE(table<int, int>({ { 0, 0 }, { 1, 0 }, { 1, 1 } }));
  EndpointPtr client = client_told(prop_byte(0x24, static_cast<uint8_t>(maximum_qos)));

  Encoded encoded = encode(*client, message_of(publish_message("a", static_cast<unsigned>(qos), 1)));

  INFO("maximum QoS " << maximum_qos << ", QoS " << qos);
  Bytes packet_identifier = qos == 0 ? Bytes{} : u16(1);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(static_cast<uint8_t>(0x30 | (qos << 1)), str("a") + packet_identifier + props()));
}

TEST_CASE("v5 PUBLISH: the client cannot encode RETAIN 1 after the server sent Retain Available 0 [MQTT-3.2.2-14]",
    "[v5][publish][encoder]") {
  unsigned qos = GENERATE(0u, 1u);
  mqtt_publish_message message = publish_message("a", qos, 1);
  message.retain = 1;
  EndpointPtr client = client_told(prop_byte(0x25, 0));

  Encoded encoded = encode(*client, message_of(message));

  INFO("QoS " << qos);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_RETAIN_NOT_SUPPORTED);
  REQUIRE(client->codec.send_quota == 65535);
}

TEST_CASE("v5 PUBLISH: the client encodes RETAIN 0 after the server sent Retain Available 0 [MQTT-3.2.2-14]",
    "[v5][publish][encoder]") {
  EndpointPtr client = client_told(prop_byte(0x25, 0));

  Encoded encoded = encode(*client, message_of(publish_message("a")));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0x30, str("a") + props()));
}

TEST_CASE("v5 CONNACK: the server cannot encode a Reason String or User Property that makes the CONNACK larger than "
          "the client Maximum Packet Size [MQTT-3.2.2-19] [MQTT-3.2.2-20]",
    "[v5][publish][encoder]") {
  const mqtt_user_property users[] = { { utf8("k"), utf8("v") } };
  int identifier = GENERATE(0x1F, 0x26);
  mqtt_properties properties{};
  properties.present = identifier == 0x1F ? MQTT_PROPERTY(0x1F) : 0;
  properties.reason_string = utf8("abc");
  properties.user_properties = users;
  properties.user_properties_count = identifier == 0x26 ? 1 : 0;
  mqtt_connack_message connack = connack_message();
  connack.properties = &properties;
  EndpointPtr server = server_after(connect_v5(props(prop_u32(0x27, 10))));

  Encoded refused = encode(*server, message_of(connack));

  INFO("property " << identifier);
  REQUIRE(refused.result == MQTT_RESULT_ERROR);
  REQUIRE(refused.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);

  Encoded sent = encode(*server, message_of(connack_message()));

  REQUIRE(sent.result == MQTT_RESULT_DONE);
  REQUIRE(sent.bytes == hex("20 03 00 00 00"));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 CONNACK: the server encodes a Reason String that makes the CONNACK equal to the client Maximum Packet "
          "Size [MQTT-3.2.2-19]",
    "[v5][publish][encoder]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1F);
  properties.reason_string = utf8("abc");
  mqtt_connack_message connack = connack_message();
  connack.properties = &properties;
  EndpointPtr server = server_after(connect_v5(props(prop_u32(0x27, 11))));

  Encoded encoded = encode(*server, message_of(connack));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == connack_v5(props(prop_str(0x1F, "abc"))));
  REQUIRE(encoded.bytes.size() == 11);
}

/**
 * ENCODER: CONNECTION STATE
 */

TEST_CASE("v5 PUBLISH: the server cannot encode a PUBLISH before it sends the CONNACK", "[v5][publish][encoder]") {
  EndpointPtr server = server_after(connect_v5());

  Encoded encoded = encode(*server, message_of(publish_message("a")));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 PUBLISH: the client can encode a PUBLISH before it receives the CONNACK", "[v5][publish][encoder]") {
  EndpointPtr client = client_after(connect_message(5));

  Encoded encoded = encode(*client, message_of(publish_message("a", 1, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0x32, str("a") + u16(1) + props()));
}
