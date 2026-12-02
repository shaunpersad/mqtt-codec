#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

using Events = std::vector<std::string>;

namespace {

const Factory a_connected_client = [] { return connected_client(4); };

mqtt_suback_message unsuback_of(uint16_t packet_identifier) {
  mqtt_suback_message unsuback{};
  unsuback.packet_identifier = packet_identifier;
  return unsuback;
}

} // namespace

/**
 * DECODER
 */

TEST_CASE("v3.1.1 UNSUBACK: the client decodes an UNSUBACK with no payload, and reports UNSUBACK events",
    "[v311][unsuback][decoder]") {
  Decoded result = decode_checked(a_connected_client, hex("b0 02 00 0b"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 4);
  REQUIRE(result.events == Events{ "unsuback_begin", "unsuback_end packet_identifier=11" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 UNSUBACK: the client decodes the Packet Identifier as a big-endian Two Byte Integer",
    "[v311][unsuback][decoder]") {
  Decoded result = decode_checked(a_connected_client, hex("b0 02 ff ff"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "unsuback_begin", "unsuback_end packet_identifier=65535" });
}

TEST_CASE("v3.1.1 UNSUBACK: the client rejects a Remaining Length other than 2, including MQTT 5.0 Reason Codes",
    "[v311][unsuback][decoder]") {
  std::string bytes = GENERATE("b0 00", "b0 01 00", "b0 03 00 0b 00", "b0 04 00 0b 00 11");

  Decoded result = decode_checked(a_connected_client, hex(bytes));

  INFO("bytes " << bytes);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE((result.events.empty() || result.events == Events{ "unsuback_begin" }));
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 UNSUBACK: the client rejects set fixed header flags [MQTT-2.2.2-1] [MQTT-2.2.2-2]",
    "[v311][unsuback][decoder]") {
  uint8_t first_byte = GENERATE(0xB1, 0xB2, 0xB4, 0xB8, 0xBF);

  Decoded result = decode_checked(a_connected_client, u8(first_byte) + hex("02 00 0b"));

  INFO("first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
}

TEST_CASE("v3.1.1 UNSUBACK: the client rejects Packet Identifier 0", "[v311][unsuback][decoder]") {
  Decoded result = decode_checked(a_connected_client, hex("b0 02 00 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "unsuback_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 UNSUBACK: the server rejects an UNSUBACK from the client", "[v311][unsuback][decoder]") {
  Factory server = [] { return connected_server(4); };

  Decoded result = decode_checked(server, hex("b0 02 00 0b"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

/**
 * ENCODER
 */

TEST_CASE("v3.1.1 UNSUBACK: the server encodes an UNSUBACK with no payload", "[v311][unsuback][encoder]") {
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_UNSUBACK, unsuback_of(11)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("b0 02 00 0b"));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 UNSUBACK: the server cannot encode Reason Codes in an UNSUBACK", "[v311][unsuback][encoder]") {
  uint8_t code = GENERATE(0x00, 0x11, 0x80);
  const mqtt_byte codes[] = { code };
  mqtt_suback_message unsuback = unsuback_of(11);
  unsuback.reason_codes = codes;
  unsuback.reason_codes_count = 1;
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_UNSUBACK, unsuback));

  INFO("reason code " << reason_hex(code));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 UNSUBACK: the server cannot encode UNSUBACK properties", "[v311][unsuback][encoder]") {
  static const mqtt_properties empty{};
  mqtt_suback_message unsuback = unsuback_of(11);
  unsuback.properties = &empty;
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_UNSUBACK, unsuback));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 UNSUBACK: the server cannot encode Packet Identifier 0", "[v311][unsuback][encoder]") {
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_UNSUBACK, unsuback_of(0)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 UNSUBACK: the client cannot encode an UNSUBACK", "[v311][unsuback][encoder]") {
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_UNSUBACK, unsuback_of(11)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 UNSUBACK: a client decodes what a server encodes", "[v311][unsuback][encoder][decoder]") {
  Pair pair = connected_pair(4);

  Decoded result = send(*pair.server, *pair.client, message_of(MQTT_PACKET_TYPE_UNSUBACK, unsuback_of(258)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "unsuback_begin", "unsuback_end packet_identifier=258" });
}
