#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

using Events = std::vector<std::string>;

namespace {

const Factory a_connected_server = [] { return connected_server(4); };
const Factory a_connected_client = [] { return connected_client(4); };

/* Side 0 is the server and side 1 is the client. PUBLISH travels in both directions. */
const Factory &receiver(int side) {
  return side == 0 ? a_connected_server : a_connected_client;
}

EndpointPtr sender(int side) {
  return side == 0 ? connected_server(4) : connected_client(4);
}

const char *role(int side) {
  return side == 0 ? "server" : "client";
}

/* A PUBLISH to "a/b" with Packet Identifier 7 and the payload "hi". */
mqtt_publish_message publish_of(uint8_t qos, uint8_t dup = 0, uint8_t retain = 0) {
  mqtt_publish_message publish{};
  publish.qos = qos;
  publish.dup = dup;
  publish.retain = retain;
  publish.topic_name = utf8("a/b");
  publish.packet_identifier = 7;
  publish.payload = payload_of("hi");
  return publish;
}

/* `count` PUBLISH packets with topic "a", QoS 1 or 2, Packet Identifiers counting up from 1, and no payload. */
Bytes unacknowledged(uint8_t first_byte, size_t count) {
  Bytes bytes;
  for (size_t i = 0; i < count; i++) {
    Bytes one = packet(first_byte, str("a") + u16(static_cast<uint16_t>(i % 65535 + 1)));
    bytes.insert(bytes.end(), one.begin(), one.end());
  }
  return bytes;
}

} // namespace

/**
 * DECODER
 */

TEST_CASE("v3.1.1 PUBLISH: the server and the client decode each QoS, DUP, and RETAIN combination [MQTT-3.3.2-1]",
    "[v311][publish][decoder]") {
  int side = GENERATE(0, 1);
  auto row = GENERATE(table<std::string, std::string>({
      { "30 07 00 03 61 2f 62 68 69", "publish_end dup=0 qos=0 retain=0 packet_identifier=0" },
      { "31 07 00 03 61 2f 62 68 69", "publish_end dup=0 qos=0 retain=1 packet_identifier=0" },
      { "32 09 00 03 61 2f 62 00 07 68 69", "publish_end dup=0 qos=1 retain=0 packet_identifier=7" },
      { "3a 09 00 03 61 2f 62 00 07 68 69", "publish_end dup=1 qos=1 retain=0 packet_identifier=7" },
      { "34 09 00 03 61 2f 62 00 07 68 69", "publish_end dup=0 qos=2 retain=0 packet_identifier=7" },
      { "3d 09 00 03 61 2f 62 00 07 68 69", "publish_end dup=1 qos=2 retain=1 packet_identifier=7" },
  }));
  Bytes bytes = hex(std::get<0>(row));

  Decoded result = decode_checked(receiver(side), bytes);

  INFO(role(side) << " decodes " << std::get<0>(row));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"a/b\"", "payload=\"hi\"", std::get<1>(row) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 PUBLISH: the decoder reads no Packet Identifier in a QoS 0 PUBLISH [MQTT-2.3.1-5]",
    "[v311][publish][decoder]") {
  int side = GENERATE(0, 1);

  Decoded result = decode_checked(receiver(side), hex("30 06 00 01 61 00 07 78"));

  INFO(role(side));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a\"",
                               "payload=\"\\x00\\x07x\"",
                               "publish_end dup=0 qos=0 retain=0 packet_identifier=0" });
}

TEST_CASE("v3.1.1 PUBLISH: the decoder reads the payload as the rest of the packet, with no length prefix",
    "[v311][publish][decoder]") {
  int side = GENERATE(0, 1);

  Decoded result = decode_checked(receiver(side), hex("32 0a 00 01 61 00 01 00 03 61 62 63"));

  INFO(role(side));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 12);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a\"",
                               "payload=\"\\x00\\x03abc\"",
                               "publish_end dup=0 qos=1 retain=0 packet_identifier=1" });
}

TEST_CASE("v3.1.1 PUBLISH: the decoder reads no Property Length", "[v311][publish][decoder]") {
  /* An MQTT 5.0 style Property Length of 0 is the first byte of the payload. */
  Decoded result = decode_checked(a_connected_server, hex("30 05 00 01 61 00 68"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a\"",
                               "payload=\"\\x00h\"",
                               "publish_end dup=0 qos=0 retain=0 packet_identifier=0" });
}

TEST_CASE("v3.1.1 PUBLISH: the decoder reports a zero-length payload", "[v311][publish][decoder]") {
  auto row = GENERATE(table<std::string, std::string>({
      { "30 03 00 01 61", "publish_end dup=0 qos=0 retain=0 packet_identifier=0" },
      { "32 05 00 01 61 00 01", "publish_end dup=0 qos=1 retain=0 packet_identifier=1" },
  }));

  Decoded result = decode_checked(a_connected_server, hex(std::get<0>(row)));

  INFO("bytes " << std::get<0>(row));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"a\"", "payload=\"\"", std::get<1>(row) });
}

TEST_CASE("v3.1.1 PUBLISH: the decoder reads the Packet Identifier as a big-endian Two Byte Integer",
    "[v311][publish][decoder]") {
  auto row = GENERATE(table<std::string, std::string>({
      { "34 05 00 01 61 00 01", "packet_identifier=1" },
      { "34 05 00 01 61 01 02", "packet_identifier=258" },
      { "34 05 00 01 61 ff ff", "packet_identifier=65535" },
  }));

  Decoded result = decode_checked(a_connected_client, hex(std::get<0>(row)));

  INFO("bytes " << std::get<0>(row));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == "publish_end dup=0 qos=2 retain=0 " + std::get<1>(row));
}

TEST_CASE("v3.1.1 PUBLISH: the decoder reads a payload larger than 65,535 bytes", "[v311][publish][decoder]") {
  Bytes bytes = packet(0x30, str("a") + repeat('x', 70000));

  Decoded result = decode_checked(a_connected_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a\"",
                               "payload=\"" + std::string(70000, 'x') + "\"",
                               "publish_end dup=0 qos=0 retain=0 packet_identifier=0" });
}

TEST_CASE("v3.1.1 PUBLISH: the decoder does not check the payload as UTF-8, because 3.1.1 has no Payload Format "
          "Indicator",
    "[v311][publish][decoder]") {
  Factory strict = [] { return connected_server(4, [](mqtt_codec_settings &s) { s.validate_utf8_payloads = 1; }); };

  Decoded result = decode_checked(strict, hex("30 08 00 01 61 ff fe 00 c0 80"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a\"",
                               "payload=\"\\xff\\xfe\\x00\\xc0\\x80\"",
                               "publish_end dup=0 qos=0 retain=0 packet_identifier=0" });
}

TEST_CASE("v3.1.1 PUBLISH: the decoder rejects QoS 3 [MQTT-3.3.1-4]", "[v311][publish][decoder]") {
  int side = GENERATE(0, 1);
  uint8_t first_byte = GENERATE(0x36, 0x37, 0x3E, 0x3F);

  Decoded result = decode_checked(receiver(side), u8(first_byte) + hex("05 00 01 61 00 01"));

  INFO(role(side) << " first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 PUBLISH: the decoder rejects DUP 1 on a QoS 0 PUBLISH [MQTT-3.3.1-2]", "[v311][publish][decoder]") {
  int side = GENERATE(0, 1);
  uint8_t first_byte = GENERATE(0x38, 0x39);

  Decoded result = decode_checked(receiver(side), u8(first_byte) + hex("03 00 01 61"));

  INFO(role(side) << " first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 PUBLISH: the decoder rejects Packet Identifier 0 on a QoS 1 or QoS 2 PUBLISH [MQTT-2.3.1-1]",
    "[v311][publish][decoder]") {
  int side = GENERATE(0, 1);
  uint8_t first_byte = GENERATE(0x32, 0x34, 0x3A);

  Decoded result = decode_checked(receiver(side), u8(first_byte) + hex("05 00 01 61 00 00"));

  INFO(role(side) << " first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 6);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"a\"" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 PUBLISH: the decoder rejects a wildcard in the Topic Name [MQTT-3.3.2-2] [MQTT-4.7.1-1]",
    "[v311][publish][decoder]") {
  int side = GENERATE(0, 1);
  /* The Topic Name starts at byte 4. The table gives the offset of the wildcard. */
  auto row = GENERATE(table<std::string, size_t>(
      { { "+", 4 }, { "#", 4 }, { "a/+", 6 }, { "a/#", 6 }, { "a+", 5 }, { "a#b", 5 }, { "+/a", 4 } }));

  Decoded result = decode_checked(receiver(side), packet(0x30, str(std::get<0>(row)) + raw("x")));

  INFO(role(side) << " topic " << std::get<0>(row));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == std::get<1>(row));
  REQUIRE(result.events == Events{ "publish_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 PUBLISH: the decoder rejects an empty Topic Name [MQTT-4.7.3-1]", "[v311][publish][decoder]") {
  int side = GENERATE(0, 1);
  std::string bytes = GENERATE("30 02 00 00", "30 04 00 00 68 69", "32 04 00 00 00 01");

  Decoded result = decode_checked(receiver(side), hex(bytes));

  INFO(role(side) << " bytes " << bytes);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE((result.events == Events{ "publish_begin" } ||
           result.events == Events{ "publish_begin", "topic_name=\"\"" }));
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 PUBLISH: the decoder rejects ill-formed UTF-8 in the Topic Name [MQTT-3.3.2-1] [MQTT-1.5.3-1]",
    "[v311][publish][decoder]") {
  int side = GENERATE(0, 1);
  std::string bytes = GENERATE("30 03 00 01 ff", "30 05 00 03 ed a0 80", "30 04 00 02 c0 80", "30 04 00 01 c3 68");

  Decoded result = decode_checked(receiver(side), hex(bytes));

  INFO(role(side) << " bytes " << bytes);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "publish_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 PUBLISH: the decoder rejects U+0000 in the Topic Name [MQTT-4.7.3-2] [MQTT-1.5.3-2]",
    "[v311][publish][decoder]") {
  int side = GENERATE(0, 1);

  Decoded result = decode_checked(receiver(side), hex("30 05 00 03 61 00 62"));

  INFO(role(side));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 5);
  REQUIRE(result.events == Events{ "publish_begin" });
}

TEST_CASE("v3.1.1 PUBLISH: the decoder rejects a Topic Name that runs past the packet", "[v311][publish][decoder]") {
  std::string bytes = GENERATE("30 00", "30 01 00", "30 03 00 05 61");

  Decoded result = decode_checked(a_connected_server, hex(bytes));

  INFO("bytes " << bytes);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE((result.events.empty() || result.events == Events{ "publish_begin" }));
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 PUBLISH: the decoder rejects a QoS 1 or QoS 2 PUBLISH with no room for the Packet Identifier",
    "[v311][publish][decoder]") {
  std::string bytes = GENERATE("32 03 00 01 61", "32 04 00 01 61 00", "34 03 00 01 61");

  Decoded result = decode_checked(a_connected_server, hex(bytes));

  INFO("bytes " << bytes);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE((result.events == Events{ "publish_begin" } ||
           result.events == Events{ "publish_begin", "topic_name=\"a\"" }));
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 PUBLISH: the decoder accepts many unacknowledged QoS 1 and QoS 2 PUBLISH packets",
    "[v311][publish][decoder]") {
  int side = GENERATE(0, 1);
  uint8_t first_byte = GENERATE(0x32, 0x34);
  Bytes bytes = unacknowledged(first_byte, 20);

  Decoded result = decode_checked(receiver(side), bytes);

  INFO(role(side) << " first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events.size() == 80);
  REQUIRE(result.events[79] == "publish_end dup=0 qos=" + std::to_string(first_byte == 0x32 ? 1 : 2) +
                                   " retain=0 packet_identifier=20");
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 PUBLISH: the decoder has no Receive Maximum, even past 65,535 unacknowledged PUBLISH packets",
    "[v311][publish][decoder]") {
  int side = GENERATE(0, 1);
  Configure silent = [](mqtt_codec_settings &s) { mqtt_codec_settings_init(&s); };
  EndpointPtr endpoint = side == 0 ? connected_server(4, silent) : connected_client(4, silent);
  Bytes bytes = unacknowledged(0x32, 65536) + unacknowledged(0x34, 10);

  Decoded result = decode(*endpoint, bytes);

  INFO(role(side));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

/**
 * ENCODER
 */

TEST_CASE("v3.1.1 PUBLISH: the server and the client encode each QoS, DUP, and RETAIN combination [MQTT-3.3.2-1]",
    "[v311][publish][encoder]") {
  int side = GENERATE(0, 1);
  auto row = GENERATE(table<uint8_t, uint8_t, uint8_t, std::string>({
      { 0, 0, 0, "30 07 00 03 61 2f 62 68 69" },
      { 0, 0, 1, "31 07 00 03 61 2f 62 68 69" },
      { 1, 0, 0, "32 09 00 03 61 2f 62 00 07 68 69" },
      { 1, 1, 0, "3a 09 00 03 61 2f 62 00 07 68 69" },
      { 2, 0, 0, "34 09 00 03 61 2f 62 00 07 68 69" },
      { 2, 1, 1, "3d 09 00 03 61 2f 62 00 07 68 69" },
  }));
  EndpointPtr endpoint = sender(side);

  Encoded encoded = encode(*endpoint, message_of(publish_of(std::get<0>(row), std::get<1>(row), std::get<2>(row))));

  INFO(role(side) << " expects " << std::get<3>(row));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex(std::get<3>(row)));
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 PUBLISH: the encoder leaves out the Packet Identifier of a QoS 0 PUBLISH [MQTT-2.3.1-5]",
    "[v311][publish][encoder]") {
  uint16_t packet_identifier = GENERATE(0, 7);
  mqtt_publish_message publish = publish_of(0);
  publish.packet_identifier = packet_identifier;
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(publish));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("30 07 00 03 61 2f 62 68 69"));
}

TEST_CASE("v3.1.1 PUBLISH: the encoder writes a zero-length payload", "[v311][publish][encoder]") {
  mqtt_publish_message publish = publish_of(1);
  publish.topic_name = utf8("a");
  publish.payload = mqtt_payload{ 0, nullptr };
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(publish));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("32 05 00 01 61 00 07"));
}

TEST_CASE("v3.1.1 PUBLISH: the encoder leaves out a payload with NULL data, and counts it in the Remaining Length",
    "[v311][publish][encoder]") {
  mqtt_publish_message publish = publish_of(1);
  publish.topic_name = utf8("a");
  publish.packet_identifier = 1;
  publish.payload = mqtt_payload{ 100, nullptr };
  mqtt_message message = message_of(publish);
  EndpointPtr client = connected_client(4);
  mqtt_byte out[64] = {};
  size_t length = 0;

  mqtt_result result = mqtt_codec_encode(&client->codec, &message, out, sizeof(out), &length);

  REQUIRE(result == MQTT_RESULT_DONE);
  REQUIRE(length == 7);
  REQUIRE(Bytes(out, out + 7) == hex("32 69 00 01 61 00 01"));
}

TEST_CASE("v3.1.1 PUBLISH: the encoder writes a payload larger than 65,535 bytes", "[v311][publish][encoder]") {
  static const Bytes payload = repeat('x', 70000);
  mqtt_publish_message publish = publish_of(0);
  publish.topic_name = utf8("a");
  publish.payload = payload_of(payload);
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(publish));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("30 f3 a2 04 00 01 61") + payload);
}

TEST_CASE("v3.1.1 PUBLISH: the encoder refuses Packet Identifier 0 on a QoS 1 or QoS 2 PUBLISH [MQTT-2.3.1-1]",
    "[v311][publish][encoder]") {
  int side = GENERATE(0, 1);
  uint8_t qos = GENERATE(1, 2);
  mqtt_publish_message publish = publish_of(qos);
  publish.packet_identifier = 0;
  EndpointPtr endpoint = sender(side);

  Encoded encoded = encode(*endpoint, message_of(publish));

  INFO(role(side) << " QoS " << int(qos));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 PUBLISH: the encoder refuses DUP 1 on a QoS 0 PUBLISH [MQTT-3.3.1-2] [MQTT-4.3.1-1]",
    "[v311][publish][encoder]") {
  int side = GENERATE(0, 1);
  EndpointPtr endpoint = sender(side);

  Encoded encoded = encode(*endpoint, message_of(publish_of(0, 1)));

  INFO(role(side));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v3.1.1 PUBLISH: the encoder refuses QoS 3 [MQTT-3.3.1-4]", "[v311][publish][encoder]") {
  int side = GENERATE(0, 1);
  EndpointPtr endpoint = sender(side);

  Encoded encoded = encode(*endpoint, message_of(publish_of(3)));

  INFO(role(side));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v3.1.1 PUBLISH: the encoder refuses a Topic Name with a wildcard or no characters [MQTT-3.3.2-2] "
          "[MQTT-4.7.1-1] [MQTT-4.7.3-1]",
    "[v311][publish][encoder]") {
  int side = GENERATE(0, 1);
  const char *topic = GENERATE("+", "#", "a/+", "a/#", "a+", "a#b", "");
  mqtt_publish_message publish = publish_of(1);
  publish.topic_name = utf8(topic);
  EndpointPtr endpoint = sender(side);

  Encoded encoded = encode(*endpoint, message_of(publish));

  INFO(role(side) << " topic \"" << topic << "\"");
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 PUBLISH: the encoder refuses ill-formed UTF-8 in the Topic Name [MQTT-3.3.2-1] [MQTT-1.5.3-1] "
          "[MQTT-1.5.3-2]",
    "[v311][publish][encoder]") {
  static const Bytes surrogate = hex("ed a0 80");
  static const Bytes null_character = hex("61 00");
  static const Bytes truncated = hex("61 c3");
  const Bytes &topic = GENERATE(std::cref(surrogate), std::cref(null_character), std::cref(truncated));
  mqtt_publish_message publish = publish_of(0);
  publish.topic_name = mqtt_utf8_string{ static_cast<mqtt_int2>(topic.size()), topic.data() };
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(publish));

  INFO("topic " << to_hex(topic));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v3.1.1 PUBLISH: the encoder refuses PUBLISH properties", "[v311][publish][encoder]") {
  int side = GENERATE(0, 1);
  static const mqtt_properties empty{};
  mqtt_properties alias{};
  alias.present = MQTT_PROPERTY(MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS);
  alias.topic_alias = 1;
  int which = GENERATE(0, 1);
  mqtt_publish_message publish = publish_of(1);
  publish.properties = which == 0 ? &empty : &alias;
  EndpointPtr endpoint = sender(side);

  Encoded encoded = encode(*endpoint, message_of(publish));

  INFO(role(side) << " properties " << which);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 PUBLISH: the encoder has no send quota, even past 65,535 unacknowledged PUBLISH packets",
    "[v311][publish][encoder]") {
  int side = GENERATE(0, 1);
  EndpointPtr endpoint = sender(side);
  mqtt_publish_message publish = publish_of(1);
  mqtt_byte out[32];
  size_t failures = 0;

  for (size_t i = 0; i < 65536 + 10; i++) {
    publish.qos = i < 65536 ? 1 : 2;
    publish.packet_identifier = static_cast<mqtt_int2>(i % 65535 + 1);
    mqtt_message message = message_of(publish);
    size_t length = 0;
    failures += mqtt_codec_encode(&endpoint->codec, &message, out, sizeof(out), &length) != MQTT_RESULT_DONE;
  }

  INFO(role(side));
  REQUIRE(failures == 0);
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 PUBLISH: the client can encode a PUBLISH before CONNACK", "[v311][publish][encoder]") {
  EndpointPtr client = client_after(connect_message(4));

  Encoded encoded = encode(*client, message_of(publish_of(1)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("32 09 00 03 61 2f 62 00 07 68 69"));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v3.1.1 PUBLISH: each side decodes what the other side encodes", "[v311][publish][encoder][decoder]") {
  Pair pair = connected_pair(4);
  int direction = GENERATE(0, 1);
  Endpoint &from = direction == 0 ? *pair.client : *pair.server;
  Endpoint &to = direction == 0 ? *pair.server : *pair.client;

  Decoded result = send(from, to, message_of(publish_of(2, 1, 1)));

  INFO("direction " << direction);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a/b\"",
                               "payload=\"hi\"",
                               "publish_end dup=1 qos=2 retain=1 packet_identifier=7" });
}
