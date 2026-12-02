#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

using Events = std::vector<std::string>;

namespace {

const Factory a_connected_client = [] { return connected_client(4); };

mqtt_suback_message suback_of(uint16_t packet_identifier, const mqtt_byte *codes, size_t count) {
  mqtt_suback_message suback{};
  suback.packet_identifier = packet_identifier;
  suback.reason_codes = codes;
  suback.reason_codes_count = count;
  return suback;
}

} // namespace

/**
 * DECODER
 */

TEST_CASE("v3.1.1 SUBACK: the client decodes every allowed return code in order [MQTT-3.9.3-2]",
    "[v311][suback][decoder]") {
  Decoded result = decode_checked(a_connected_client, hex("90 06 00 0a 00 01 02 80"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 8);
  REQUIRE(result.events == Events{ "suback_begin",
                               "reason_code=0x00",
                               "reason_code=0x01",
                               "reason_code=0x02",
                               "reason_code=0x80",
                               "suback_end packet_identifier=10" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 SUBACK: the client decodes a single return code [MQTT-3.9.3-2]", "[v311][suback][decoder]") {
  auto row = GENERATE(table<uint8_t, std::string>(
      { { 0x00, "reason_code=0x00" }, { 0x01, "reason_code=0x01" }, { 0x02, "reason_code=0x02" },
          { 0x80, "reason_code=0x80" } }));

  Decoded result = decode_checked(a_connected_client, hex("90 03 ff ff") + u8(std::get<0>(row)));

  INFO(std::get<1>(row));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "suback_begin", std::get<1>(row), "suback_end packet_identifier=65535" });
}

TEST_CASE("v3.1.1 SUBACK: the client rejects a reserved return code [MQTT-3.9.3-2]", "[v311][suback][decoder]") {
  uint8_t code = GENERATE(0x03, 0x04, 0x11, 0x7F, 0x81, 0x83, 0x87, 0x8F, 0x91, 0x97, 0x9E, 0xA1, 0xA2, 0xFF);

  Decoded result = decode_checked(a_connected_client, hex("90 03 00 0a") + u8(code));

  INFO("return code " << reason_hex(code));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 4);
  REQUIRE(result.events == Events{ "suback_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 SUBACK: the client rejects a reserved return code after an allowed one [MQTT-3.9.3-2]",
    "[v311][suback][decoder]") {
  Decoded result = decode_checked(a_connected_client, hex("90 04 00 0a 01 03"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 5);
  REQUIRE(result.events == Events{ "suback_begin", "reason_code=0x01" });
}

TEST_CASE("v3.1.1 SUBACK: the client rejects a SUBACK with no return codes", "[v311][suback][decoder]") {
  Decoded result = decode_checked(a_connected_client, hex("90 02 00 0a"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "suback_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 SUBACK: the client rejects a SUBACK with no room for the Packet Identifier",
    "[v311][suback][decoder]") {
  std::string bytes = GENERATE("90 00", "90 01 00");

  Decoded result = decode_checked(a_connected_client, hex(bytes));

  INFO("bytes " << bytes);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE((result.events.empty() || result.events == Events{ "suback_begin" }));
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 SUBACK: the client rejects set fixed header flags [MQTT-2.2.2-1] [MQTT-2.2.2-2]",
    "[v311][suback][decoder]") {
  uint8_t first_byte = GENERATE(0x91, 0x92, 0x94, 0x98, 0x9F);

  Decoded result = decode_checked(a_connected_client, u8(first_byte) + hex("03 00 0a 00"));

  INFO("first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
}

TEST_CASE("v3.1.1 SUBACK: the client rejects Packet Identifier 0", "[v311][suback][decoder]") {
  Decoded result = decode_checked(a_connected_client, hex("90 03 00 00 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "suback_begin" });
}

TEST_CASE("v3.1.1 SUBACK: the server rejects a SUBACK from the client", "[v311][suback][decoder]") {
  Factory server = [] { return connected_server(4); };

  Decoded result = decode_checked(server, hex("90 03 00 0a 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

/**
 * ENCODER
 */

TEST_CASE("v3.1.1 SUBACK: the server encodes the return codes in order [MQTT-3.9.3-2]", "[v311][suback][encoder]") {
  const mqtt_byte codes[] = { 0x00, 0x01, 0x02, 0x80 };
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_SUBACK, suback_of(10, codes, 4)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("90 06 00 0a 00 01 02 80"));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 SUBACK: the server cannot encode a reserved return code [MQTT-3.9.3-2]", "[v311][suback][encoder]") {
  uint8_t code = GENERATE(0x03, 0x11, 0x7F, 0x81, 0x83, 0x87, 0x8F, 0x91, 0x97, 0x9E, 0xA1, 0xA2, 0xFF);
  const mqtt_byte codes[] = { 0x00, code };
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_SUBACK, suback_of(10, codes, 2)));

  INFO("return code " << reason_hex(code));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 SUBACK: the server cannot encode a SUBACK with no return codes", "[v311][suback][encoder]") {
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_SUBACK, suback_of(10, nullptr, 0)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 SUBACK: the server cannot encode Packet Identifier 0", "[v311][suback][encoder]") {
  const mqtt_byte codes[] = { 0x00 };
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_SUBACK, suback_of(0, codes, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 SUBACK: the server cannot encode SUBACK properties", "[v311][suback][encoder]") {
  static const mqtt_properties empty{};
  const mqtt_byte codes[] = { 0x00 };
  mqtt_suback_message suback = suback_of(10, codes, 1);
  suback.properties = &empty;
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_SUBACK, suback));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 SUBACK: the client cannot encode a SUBACK", "[v311][suback][encoder]") {
  const mqtt_byte codes[] = { 0x00 };
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_SUBACK, suback_of(10, codes, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 SUBACK: a client decodes what a server encodes", "[v311][suback][encoder][decoder]") {
  const mqtt_byte codes[] = { 0x02, 0x80, 0x00 };
  Pair pair = connected_pair(4);

  Decoded result = send(*pair.server, *pair.client, message_of(MQTT_PACKET_TYPE_SUBACK, suback_of(300, codes, 3)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "suback_begin",
                               "reason_code=0x02",
                               "reason_code=0x80",
                               "reason_code=0x00",
                               "suback_end packet_identifier=300" });
}
