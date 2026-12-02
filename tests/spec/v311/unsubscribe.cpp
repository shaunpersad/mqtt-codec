#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

using Events = std::vector<std::string>;

namespace {

const Factory a_connected_server = [] { return connected_server(4); };

mqtt_unsubscribe_message unsubscribe_of(uint16_t packet_identifier, const mqtt_utf8_string *filters, size_t count) {
  mqtt_unsubscribe_message unsubscribe{};
  unsubscribe.packet_identifier = packet_identifier;
  unsubscribe.topic_filters = filters;
  unsubscribe.topic_filters_count = count;
  return unsubscribe;
}

} // namespace

/**
 * DECODER
 */

TEST_CASE("v3.1.1 UNSUBSCRIBE: the server decodes one Topic Filter [MQTT-3.10.1-1] [MQTT-3.10.3-1]",
    "[v311][unsubscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("a2 07 00 0b 00 03 61 2f 62"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 9);
  REQUIRE(result.events ==
          Events{ "unsubscribe_begin", "topic_filter=\"a/b\"", "unsubscribe_end packet_identifier=11" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: the server decodes the Topic Filters in order, packed contiguously [MQTT-3.10.3-1]",
    "[v311][unsubscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("a2 0d 00 0b 00 03 61 2f 62 00 01 23 00 01 2b"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 15);
  REQUIRE(result.events == Events{ "unsubscribe_begin",
                               "topic_filter=\"a/b\"",
                               "topic_filter=\"#\"",
                               "topic_filter=\"+\"",
                               "unsubscribe_end packet_identifier=11" });
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: the server decodes an UNSUBSCRIBE before it sends CONNACK",
    "[v311][unsubscribe][decoder]") {
  Factory connecting = [] { return server_after(connect_v311()); };

  Decoded result = decode_checked(connecting, hex("a2 05 00 01 00 01 61"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "unsubscribe_begin", "topic_filter=\"a\"", "unsubscribe_end packet_identifier=1" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: the server rejects fixed header flags other than 0010 [MQTT-3.10.1-1] "
          "[MQTT-2.2.2-2]",
    "[v311][unsubscribe][decoder]") {
  uint8_t first_byte = GENERATE(0xA0, 0xA1, 0xA3, 0xA6, 0xAA, 0xAF);

  Decoded result = decode_checked(a_connected_server, u8(first_byte) + hex("05 00 01 00 01 61"));

  INFO("first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: the server rejects an UNSUBSCRIBE with no Topic Filters [MQTT-3.10.3-2]",
    "[v311][unsubscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("a2 02 00 0b"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "unsubscribe_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: the server rejects Packet Identifier 0 [MQTT-2.3.1-1]",
    "[v311][unsubscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("a2 05 00 00 00 01 61"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "unsubscribe_begin" });
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: the server rejects ill-formed UTF-8 in a Topic Filter [MQTT-3.10.3-1] "
          "[MQTT-1.5.3-1] [MQTT-1.5.3-2]",
    "[v311][unsubscribe][decoder]") {
  Bytes filter = GENERATE(hex("00 01 fe"), hex("00 03 ed a0 80"), hex("00 01 00"), hex("00 02 f0 9f"));

  Decoded result = decode_checked(a_connected_server, packet(0xA2, hex("00 0b") + filter));

  INFO("topic filter " << to_hex(filter));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "unsubscribe_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: the server rejects an empty Topic Filter [MQTT-4.7.3-1]",
    "[v311][unsubscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("a2 04 00 0b 00 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 5);
  REQUIRE((result.events == Events{ "unsubscribe_begin" } ||
           result.events == Events{ "unsubscribe_begin", "topic_filter=\"\"" }));
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: the server rejects a misplaced wildcard [MQTT-4.7.1-3]",
    "[v311][unsubscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("a2 07 00 0b 00 03 61 2b 62"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 7);
  REQUIRE(result.events == Events{ "unsubscribe_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: the server rejects bytes that do not form a whole Topic Filter",
    "[v311][unsubscribe][decoder]") {
  auto row = GENERATE(table<std::string, Events>({
      { "a2 08 00 0b 00 03 61 2f 62 00", Events{ "unsubscribe_begin", "topic_filter=\"a/b\"" } },
      { "a2 06 00 0b 00 05 61 62", Events{ "unsubscribe_begin" } },
      { "a2 03 00 0b 00", Events{ "unsubscribe_begin" } },
  }));

  Decoded result = decode_checked(a_connected_server, hex(std::get<0>(row)));

  INFO("bytes " << std::get<0>(row));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == std::get<1>(row));
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: the client rejects an UNSUBSCRIBE from the server", "[v311][unsubscribe][decoder]") {
  Factory client = [] { return connected_client(4); };

  Decoded result = decode_checked(client, hex("a2 05 00 01 00 01 61"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

/**
 * ENCODER
 */

TEST_CASE("v3.1.1 UNSUBSCRIBE: the client encodes the Topic Filters in order [MQTT-3.10.1-1] [MQTT-3.10.3-1]",
    "[v311][unsubscribe][encoder]") {
  const mqtt_utf8_string filters[] = { utf8("a/b"), utf8("c/d") };
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(unsubscribe_of(16, filters, 2)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("a2 0c 00 10 00 03 61 2f 62 00 03 63 2f 64"));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: the client cannot encode an UNSUBSCRIBE with no Topic Filters [MQTT-3.10.3-2]",
    "[v311][unsubscribe][encoder]") {
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(unsubscribe_of(16, nullptr, 0)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: the client cannot encode Packet Identifier 0 [MQTT-2.3.1-1]",
    "[v311][unsubscribe][encoder]") {
  const mqtt_utf8_string filters[] = { utf8("a") };
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(unsubscribe_of(0, filters, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: the client cannot encode UNSUBSCRIBE properties", "[v311][unsubscribe][encoder]") {
  static const mqtt_properties empty{};
  const mqtt_utf8_string filters[] = { utf8("a") };
  mqtt_unsubscribe_message unsubscribe = unsubscribe_of(16, filters, 1);
  unsubscribe.properties = &empty;
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(unsubscribe));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: the client cannot encode an empty or invalid Topic Filter [MQTT-4.7.3-1] "
          "[MQTT-4.7.1-2] [MQTT-4.7.1-3]",
    "[v311][unsubscribe][encoder]") {
  const char *filter = GENERATE("", "a#", "#/a", "a+", "+a/b");
  const mqtt_utf8_string filters[] = { utf8("ok"), utf8(filter) };
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(unsubscribe_of(16, filters, 2)));

  INFO("topic filter \"" << filter << "\"");
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: the client cannot encode ill-formed UTF-8 in a Topic Filter [MQTT-3.10.3-1] "
          "[MQTT-1.5.3-1]",
    "[v311][unsubscribe][encoder]") {
  static const Bytes bad = hex("61 ff");
  const mqtt_utf8_string filters[] = { mqtt_utf8_string{ static_cast<mqtt_int2>(bad.size()), bad.data() } };
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(unsubscribe_of(16, filters, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: the server cannot encode an UNSUBSCRIBE", "[v311][unsubscribe][encoder]") {
  const mqtt_utf8_string filters[] = { utf8("a") };
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(unsubscribe_of(16, filters, 1)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 UNSUBSCRIBE: a server decodes what a client encodes", "[v311][unsubscribe][encoder][decoder]") {
  const mqtt_utf8_string filters[] = { utf8("sport/#"), utf8("/") };
  Pair pair = connected_pair(4);

  Decoded result = send(*pair.client, *pair.server, message_of(unsubscribe_of(2, filters, 2)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "unsubscribe_begin",
                               "topic_filter=\"sport/#\"",
                               "topic_filter=\"/\"",
                               "unsubscribe_end packet_identifier=2" });
}
