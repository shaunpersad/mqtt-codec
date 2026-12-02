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
const Factory a_strict_server = [] {
  return connected_server(4, [](mqtt_codec_settings &s) {
    s.reject_utf8_control_characters = 1;
  });
};

const Factory &receiver(int side) {
  return side == 0 ? a_connected_server : a_connected_client;
}

const char *role(int side) {
  return side == 0 ? "server" : "client";
}

/* A QoS 0 PUBLISH whose Topic Name is these raw bytes, with no payload. */
Bytes publish_with_topic(const Bytes &topic) {
  return packet(0x30, bin(topic));
}

std::string topic_event(const Bytes &topic) {
  return "topic_name=" + quote(std::string(topic.begin(), topic.end()));
}

const std::string QOS0_END = "publish_end dup=0 qos=0 retain=0 packet_identifier=0";

/* A QoS 0 PUBLISH message to "a", with payload.data NULL so that the encoder writes only the header. */
mqtt_publish_message header_only(size_t payload_length) {
  mqtt_publish_message publish{};
  publish.topic_name = utf8("a");
  publish.payload = mqtt_payload{ payload_length, nullptr };
  return publish;
}

} // namespace

/**
 * UTF-8 ENCODED STRINGS
 */

TEST_CASE(
    "v3.1.1 data types: the decoder accepts well-formed UTF-8 of every length [MQTT-1.5.3-1]", "[v311][data_types][decoder]") {
  int side = GENERATE(0, 1);
  std::string text = GENERATE("7e",
      "c2 a0",
      "c3 a9",
      "df bf",
      "e0 a0 80",
      "e2 82 ac",
      "ed 9f bf",
      "ee 80 80",
      "ef bf bd",
      "f0 90 80 80",
      "f0 9f 98 80",
      "f4 8f bf bd");
  Bytes topic = hex(text);

  Decoded result = decode_checked(receiver(side), publish_with_topic(topic));

  INFO(role(side) << " topic " << text);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin", topic_event(topic), "payload=\"\"", QOS0_END });
}

TEST_CASE("v3.1.1 data types: the decoder rejects a byte that cannot start or continue a UTF-8 sequence "
          "[MQTT-1.5.3-1]",
    "[v311][data_types][decoder]") {
  int side = GENERATE(0, 1);
  std::string text = GENERATE("ff", "fe", "80", "bf", "61 ff", "61 80");
  Bytes topic = hex(text);

  Decoded result = decode_checked(receiver(side), publish_with_topic(topic));

  INFO(role(side) << " topic " << text);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 3 + topic.size());
  REQUIRE(result.events == Events{ "publish_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 data types: the decoder rejects ill-formed UTF-8 sequences, surrogates, and code points above "
          "U+10FFFF [MQTT-1.5.3-1]",
    "[v311][data_types][decoder]") {
  int side = GENERATE(0, 1);
  std::string text = GENERATE("c0 80",
      "c1 bf",
      "e0 80 80",
      "e0 9f bf",
      "f0 80 80 80",
      "f0 8f bf bf",
      "f4 90 80 80",
      "f5 80 80 80",
      "f8 88 80 80 80",
      "fc 84 80 80 80 80",
      "c3 28",
      "e2 28 a1",
      "e2 82 28",
      "f0 9f 98 28",
      "ed a0 80",
      "ed af bf",
      "ed b0 80",
      "ed bf bf",
      "ed a0 bd ed b8 80");
  Bytes topic = hex(text);

  Decoded result = decode_checked(receiver(side), publish_with_topic(topic) + hex("c0 00"));

  INFO(role(side) << " topic " << text);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "publish_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 data types: the decoder rejects a UTF-8 sequence cut off by the end of the string "
          "[MQTT-1.5.3-1]",
    "[v311][data_types][decoder]") {
  std::string text = GENERATE("c3", "e2 82", "f0 9f 98", "61 c3");
  Bytes topic = hex(text);

  Decoded result = decode_checked(a_connected_server, packet(0x30, bin(topic) + raw("payload")));

  INFO("topic " << text);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "publish_begin" });
}

TEST_CASE("v3.1.1 data types: the decoder rejects an encoded U+0000 [MQTT-1.5.3-2]", "[v311][data_types][decoder]") {
  int side = GENERATE(0, 1);
  auto row = GENERATE(table<std::string, size_t>({ { "00", 4 }, { "61 00", 5 }, { "61 00 62", 5 } }));
  Bytes topic = hex(std::get<0>(row));

  Decoded result = decode_checked(receiver(side), publish_with_topic(topic));

  INFO(role(side) << " topic " << std::get<0>(row));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == std::get<1>(row));
  REQUIRE(result.events == Events{ "publish_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "v3.1.1 data types: the decoder keeps a byte order mark wherever it appears [MQTT-1.5.3-3]", "[v311][data_types][decoder]") {
  int side = GENERATE(0, 1);
  std::string text = GENERATE("ef bb bf 61", "61 ef bb bf", "61 ef bb bf 62", "ef bb bf");
  Bytes topic = hex(text);

  Decoded result = decode_checked(receiver(side), publish_with_topic(topic));

  INFO(role(side) << " topic " << text);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin", topic_event(topic), "payload=\"\"", QOS0_END });
}

TEST_CASE(
    "v3.1.1 data types: the decoder accepts control characters and non-characters by default", "[v311][data_types][decoder]") {
  std::string text =
      GENERATE("01", "1f", "7f", "c2 80", "c2 9f", "ef b7 90", "ef b7 af", "ef bf be", "ef bf bf", "f0 9f bf bf", "f4 8f bf bf");
  Bytes topic = hex(text);

  Decoded result = decode_checked(a_connected_server, publish_with_topic(topic));

  INFO("topic " << text);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin", topic_event(topic), "payload=\"\"", QOS0_END });
}

TEST_CASE("v3.1.1 data types: the decoder rejects control characters and non-characters when the setting asks for "
          "it",
    "[v311][data_types][decoder]") {
  std::string text = GENERATE(
      "01", "1f", "61 7f", "c2 80", "c2 9f", "ef b7 90", "ef b7 af", "ef bf be", "ef bf bf", "f0 9f bf bf", "f4 8f bf bf");
  Bytes topic = hex(text);

  Decoded result = decode_checked(a_strict_server, publish_with_topic(topic));

  INFO("topic " << text);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "publish_begin" });
}

TEST_CASE(
    "v3.1.1 data types: the strict decoder accepts the code points next to the control ranges", "[v311][data_types][decoder]") {
  std::string text = GENERATE("20", "7e", "c2 a0", "ef b7 8f", "ef b7 b0", "ef bf bd");
  Bytes topic = hex(text);

  Decoded result = decode_checked(a_strict_server, publish_with_topic(topic));

  INFO("topic " << text);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin", topic_event(topic), "payload=\"\"", QOS0_END });
}

TEST_CASE(
    "v3.1.1 data types: the decoder reads the string length as a big-endian Two Byte Integer", "[v311][data_types][decoder]") {
  std::string topic(300, 't');
  Bytes bytes = hex("30 af 02 01 2c") + raw(topic) + raw("p");

  Decoded result = decode_checked(a_connected_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 306);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"" + topic + "\"", "payload=\"p\"", QOS0_END });
}

TEST_CASE("v3.1.1 data types: the encoder keeps a byte order mark [MQTT-1.5.3-3]", "[v311][data_types][encoder]") {
  static const Bytes topic = hex("ef bb bf 61");
  mqtt_publish_message publish{};
  publish.topic_name = mqtt_utf8_string{ static_cast<mqtt_int2>(topic.size()), topic.data() };
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(publish));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("30 06 00 04 ef bb bf 61"));
}

TEST_CASE("v3.1.1 data types: the encoder refuses ill-formed UTF-8 and U+0000 [MQTT-1.5.3-1] [MQTT-1.5.3-2]",
    "[v311][data_types][encoder]") {
  int side = GENERATE(0, 1);
  std::string text = GENERATE("ff", "80", "c0 80", "e0 80 80", "f4 90 80 80", "ed a0 80", "ed bf bf", "c3", "61 00");
  Bytes topic = hex(text);
  mqtt_publish_message publish{};
  publish.topic_name = mqtt_utf8_string{ static_cast<mqtt_int2>(topic.size()), topic.data() };
  EndpointPtr endpoint = side == 0 ? connected_server(4) : connected_client(4);

  Encoded encoded = encode(*endpoint, message_of(publish));

  INFO(role(side) << " topic " << text);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

/**
 * REMAINING LENGTH
 */

TEST_CASE("v3.1.1 data types: the decoder reads each size of Remaining Length", "[v311][data_types][decoder]") {
  /* The Remaining Length bytes come from Table 2.4 of the specification. */
  auto row = GENERATE(
      table<uint32_t, std::string>({ { 3, "03" }, { 127, "7f" }, { 128, "80 01" }, { 16383, "ff 7f" }, { 16384, "80 80 01" } }));
  uint32_t remaining_length = std::get<0>(row);
  std::string payload(remaining_length - 3, 'x');
  Bytes bytes = hex("30 " + std::get<1>(row)) + str("a") + raw(payload) + hex("c0 00");

  Decoded result = decode_checked(a_connected_server, bytes);

  INFO("remaining length " << remaining_length);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"a\"", "payload=\"" + payload + "\"", QOS0_END, "pingreq" });
}

TEST_CASE("v3.1.1 data types: the decoder reads a large Remaining Length up to 268,435,455", "[v311][data_types][decoder]") {
  auto row = GENERATE(
      table<uint32_t, std::string>({ { 2097151, "ff ff 7f" }, { 2097152, "80 80 80 01" }, { 268435455, "ff ff ff 7f" } }));
  Bytes bytes = hex("30 " + std::get<1>(row)) + str("a") + raw("xy");
  EndpointPtr server = connected_server(4);

  Decoded checked = decode_checked(a_connected_server, bytes);
  Decoded single = decode(*server, bytes);

  INFO("remaining length " << std::get<0>(row));
  REQUIRE(checked.result == MQTT_RESULT_DONE);
  REQUIRE(checked.consumed == bytes.size());
  REQUIRE(checked.events == Events{ "publish_begin", "topic_name=\"a\"" });
  REQUIRE(single.result == MQTT_RESULT_DONE);
  REQUIRE(server->codec.decoder.packet.remaining_length == std::get<0>(row));
}

TEST_CASE("v3.1.1 data types: the decoder rejects a Remaining Length of more than 4 bytes", "[v311][data_types][decoder]") {
  std::string bytes = GENERATE("30 ff ff ff ff 01", "c0 80 80 80 80 00", "e0 80 80 80 80 01");

  Decoded result = decode_checked(a_connected_server, hex(bytes));

  INFO("bytes " << bytes);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 4);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 data types: the decoder accepts a Remaining Length not in the fewest bytes", "[v311][data_types][decoder]") {
  /* MQTT 3.1.1 has no rule like [MQTT-1.5.5-1] of MQTT 5.0. */
  auto row = GENERATE(table<std::string, Events>({ { "c0 80 00", { "pingreq" } },
      { "c0 80 80 80 00", { "pingreq" } },
      { "30 83 00 00 01 61", { "publish_begin", "topic_name=\"a\"", "payload=\"\"", QOS0_END } },
      { "30 83 80 00 00 01 61", { "publish_begin", "topic_name=\"a\"", "payload=\"\"", QOS0_END } } }));

  Decoded result = decode_checked(a_connected_server, hex(std::get<0>(row)));

  INFO("bytes " << std::get<0>(row));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == std::get<1>(row));
}

TEST_CASE("v3.1.1 data types: the server accepts a CONNECT whose Remaining Length is not in the fewest bytes",
    "[v311][data_types][decoder]") {
  Bytes minimal = connect_v311();
  Bytes padded = u8(0x10) + u8(static_cast<uint8_t>(minimal[1] | 0x80u)) + u8(0) + Bytes(minimal.begin() + 2, minimal.end());

  Decoded result = decode_checked(
      [] {
        return new_server();
      },
      padded);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v3.1.1 data types: the Maximum Packet Size counts every byte of a Remaining Length not in the fewest bytes",
    "[v311][data_types][decoder]") {
  Factory limited = [] {
    EndpointPtr server = connected_server(4);
    server->settings.maximum_packet_size = 2;
    return server;
  };

  Decoded minimal = decode_checked(limited, hex("c0 00"));
  Decoded padded = decode_checked(limited, hex("c0 80 00"));

  REQUIRE(minimal.result == MQTT_RESULT_DONE);
  REQUIRE(padded.result == MQTT_RESULT_ERROR);
  REQUIRE(padded.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(padded.consumed == 2);
}

TEST_CASE(
    "v3.1.1 data types: the encoder writes each size of Remaining Length in the fewest bytes", "[v311][data_types][encoder]") {
  /* The Remaining Length bytes come from Table 2.4 of the specification. */
  auto row = GENERATE(table<uint32_t, std::string>({ { 3, "03" },
      { 127, "7f" },
      { 128, "80 01" },
      { 16383, "ff 7f" },
      { 16384, "80 80 01" },
      { 2097151, "ff ff 7f" },
      { 2097152, "80 80 80 01" },
      { 268435455, "ff ff ff 7f" } }));
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(header_only(std::get<0>(row) - 3)));

  INFO("remaining length " << std::get<0>(row));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("30 " + std::get<1>(row) + " 00 01 61"));
}

TEST_CASE("v3.1.1 data types: the encoder refuses a Remaining Length above 268,435,455", "[v311][data_types][encoder]") {
  size_t payload_length = GENERATE(268435453u, 268435460u);
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(header_only(payload_length)));

  INFO("payload length " << payload_length);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
}
