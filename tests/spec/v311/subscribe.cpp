#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

using Events = std::vector<std::string>;

namespace {

const Factory a_connected_server = [] { return connected_server(4); };

std::string options(int qos) {
  return "subscription_options qos=" + std::to_string(qos) + " no_local=0 retain_as_published=0 retain_handling=0";
}

mqtt_subscription subscription(const char *topic_filter, uint8_t qos) {
  mqtt_subscription s{};
  s.topic_filter = utf8(topic_filter);
  s.options.qos = qos;
  return s;
}

} // namespace

/**
 * DECODER
 */

TEST_CASE("v3.1.1 SUBSCRIBE: the server decodes one Topic Filter and its Requested QoS [MQTT-3.8.1-1] "
          "[MQTT-3.8.3-1]",
    "[v311][subscribe][decoder]") {
  Bytes bytes = hex("82 08 00 0a 00 03 61 2f 62 01");

  Decoded result = decode_checked(a_connected_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 10);
  REQUIRE(result.events ==
          Events{ "subscribe_begin", "topic_filter=\"a/b\"", options(1), "subscribe_end packet_identifier=10" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the server decodes the Topic Filters in order, with QoS 0, 1, and 2",
    "[v311][subscribe][decoder]") {
  Bytes bytes = hex("82 12 00 0a 00 03 61 2f 62 00 00 03 63 2f 64 01 00 01 23 02");

  Decoded result = decode_checked(a_connected_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 20);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "topic_filter=\"a/b\"",
                               options(0),
                               "topic_filter=\"c/d\"",
                               options(1),
                               "topic_filter=\"#\"",
                               options(2),
                               "subscribe_end packet_identifier=10" });
}

TEST_CASE("v3.1.1 SUBSCRIBE: the server decodes the Packet Identifier as a big-endian Two Byte Integer",
    "[v311][subscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("82 06 ff fe 00 01 61 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == "subscribe_end packet_identifier=65534");
}

TEST_CASE("v3.1.1 SUBSCRIBE: the server decodes a SUBSCRIBE before it sends CONNACK", "[v311][subscribe][decoder]") {
  Factory connecting = [] { return server_after(connect_v311()); };

  Decoded result = decode_checked(connecting, hex("82 06 00 01 00 01 61 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events ==
          Events{ "subscribe_begin", "topic_filter=\"a\"", options(0), "subscribe_end packet_identifier=1" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the server rejects fixed header flags other than 0010 [MQTT-3.8.1-1] [MQTT-2.2.2-2]",
    "[v311][subscribe][decoder]") {
  uint8_t first_byte = GENERATE(0x80, 0x81, 0x83, 0x86, 0x8A, 0x8F);

  Decoded result = decode_checked(a_connected_server, u8(first_byte) + hex("06 00 01 00 01 61 00"));

  INFO("first byte " << int(first_byte));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the server rejects a SUBSCRIBE with no Topic Filters [MQTT-3.8.3-3]",
    "[v311][subscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("82 02 00 0a"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "subscribe_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the server rejects Requested QoS 3 [MQTT-3-8.3-4]", "[v311][subscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("82 08 00 0a 00 03 61 2f 62 03"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 9);
  REQUIRE(result.events == Events{ "subscribe_begin", "topic_filter=\"a/b\"" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the server rejects set reserved bits in the Requested QoS byte, including the MQTT 5.0 "
          "Subscription Options [MQTT-3-8.3-4]",
    "[v311][subscribe][decoder]") {
  uint8_t requested = GENERATE(0x04, 0x05, 0x08, 0x0C, 0x10, 0x20, 0x30, 0x40, 0x80, 0xFC);

  Decoded result = decode_checked(a_connected_server, hex("82 08 00 0a 00 03 61 2f 62") + u8(requested));

  INFO("requested QoS byte " << int(requested));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 9);
  REQUIRE(result.events == Events{ "subscribe_begin", "topic_filter=\"a/b\"" });
}

TEST_CASE("v3.1.1 SUBSCRIBE: the server rejects a bad Requested QoS byte after a valid Topic Filter",
    "[v311][subscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("82 0a 00 0a 00 01 61 00 00 01 62 41"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 11);
  REQUIRE(result.events == Events{ "subscribe_begin", "topic_filter=\"a\"", options(0), "topic_filter=\"b\"" });
}

TEST_CASE("v3.1.1 SUBSCRIBE: the server rejects Packet Identifier 0 [MQTT-2.3.1-1]", "[v311][subscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("82 06 00 00 00 01 61 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "subscribe_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the server rejects ill-formed UTF-8 in a Topic Filter [MQTT-3.8.3-1] [MQTT-1.5.3-1] "
          "[MQTT-1.5.3-2]",
    "[v311][subscribe][decoder]") {
  Bytes filter = GENERATE(hex("00 01 ff"), hex("00 03 ed b0 80"), hex("00 02 61 00"), hex("00 02 e2 82"));

  Decoded result = decode_checked(a_connected_server, packet(0x82, hex("00 0a") + filter + hex("00")));

  INFO("topic filter " << to_hex(filter));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "subscribe_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the server rejects an empty Topic Filter [MQTT-4.7.3-1]", "[v311][subscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("82 05 00 0a 00 00 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 5);
  REQUIRE((result.events == Events{ "subscribe_begin" } ||
           result.events == Events{ "subscribe_begin", "topic_filter=\"\"" }));
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the server rejects a misplaced wildcard [MQTT-4.7.1-2]", "[v311][subscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("82 08 00 0a 00 03 61 23 62 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 7);
  REQUIRE(result.events == Events{ "subscribe_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the server rejects a Topic Filter with no Requested QoS byte",
    "[v311][subscribe][decoder]") {
  Decoded result = decode_checked(a_connected_server, hex("82 07 00 0a 00 03 61 2f 62"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE((result.events == Events{ "subscribe_begin" } ||
           result.events == Events{ "subscribe_begin", "topic_filter=\"a/b\"" }));
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the server rejects a Topic Filter that runs past the packet",
    "[v311][subscribe][decoder]") {
  std::string bytes = GENERATE("82 03 00 0a 00", "82 06 00 0a 00 05 61 62");

  Decoded result = decode_checked(a_connected_server, hex(bytes));

  INFO("bytes " << bytes);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "subscribe_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the client rejects a SUBSCRIBE from the server", "[v311][subscribe][decoder]") {
  Factory client = [] { return connected_client(4); };

  Decoded result = decode_checked(client, hex("82 06 00 01 00 01 61 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

/**
 * ENCODER
 */

TEST_CASE("v3.1.1 SUBSCRIBE: the client encodes the Topic Filters in order [MQTT-3.8.1-1] [MQTT-3.8.3-1]",
    "[v311][subscribe][encoder]") {
  const mqtt_subscription subscriptions[] = { subscription("a/b", 1), subscription("c/d", 2) };
  mqtt_subscribe_message subscribe{};
  subscribe.packet_identifier = 10;
  subscribe.subscriptions = subscriptions;
  subscribe.subscriptions_count = 2;
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(subscribe));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("82 0e 00 0a 00 03 61 2f 62 01 00 03 63 2f 64 02"));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the client encodes a SUBSCRIBE before CONNACK", "[v311][subscribe][encoder]") {
  const mqtt_subscription subscriptions[] = { subscription("#", 0) };
  mqtt_subscribe_message subscribe{};
  subscribe.packet_identifier = 1;
  subscribe.subscriptions = subscriptions;
  subscribe.subscriptions_count = 1;
  EndpointPtr client = client_after(connect_message(4));

  Encoded encoded = encode(*client, message_of(subscribe));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("82 06 00 01 00 01 23 00"));
}

TEST_CASE("v3.1.1 SUBSCRIBE: the client cannot encode a SUBSCRIBE with no Topic Filters [MQTT-3.8.3-3]",
    "[v311][subscribe][encoder]") {
  mqtt_subscribe_message subscribe{};
  subscribe.packet_identifier = 10;
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(subscribe));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the client cannot encode Requested QoS 3 [MQTT-3-8.3-4]", "[v311][subscribe][encoder]") {
  const mqtt_subscription subscriptions[] = { subscription("a", 0), subscription("b", 3) };
  mqtt_subscribe_message subscribe{};
  subscribe.packet_identifier = 10;
  subscribe.subscriptions = subscriptions;
  subscribe.subscriptions_count = 2;
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(subscribe));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the client cannot encode the MQTT 5.0 Subscription Options [MQTT-3-8.3-4]",
    "[v311][subscribe][encoder]") {
  mqtt_subscription subscriptions[] = { subscription("a", 1) };
  int field = GENERATE(0, 1, 2, 3);
  if (field == 0) {
    subscriptions[0].options.no_local = 1;
  } else if (field == 1) {
    subscriptions[0].options.retain_as_published = 1;
  } else if (field == 2) {
    subscriptions[0].options.retain_handling = 1;
  } else {
    subscriptions[0].options.retain_handling = 2;
  }
  mqtt_subscribe_message subscribe{};
  subscribe.packet_identifier = 10;
  subscribe.subscriptions = subscriptions;
  subscribe.subscriptions_count = 1;
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(subscribe));

  INFO("field " << field);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the client cannot encode Packet Identifier 0 [MQTT-2.3.1-1]",
    "[v311][subscribe][encoder]") {
  const mqtt_subscription subscriptions[] = { subscription("a", 0) };
  mqtt_subscribe_message subscribe{};
  subscribe.subscriptions = subscriptions;
  subscribe.subscriptions_count = 1;
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(subscribe));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the client cannot encode SUBSCRIBE properties", "[v311][subscribe][encoder]") {
  static const mqtt_properties empty{};
  const mqtt_subscription subscriptions[] = { subscription("a", 0) };
  mqtt_subscribe_message subscribe{};
  subscribe.packet_identifier = 10;
  subscribe.properties = &empty;
  subscribe.subscriptions = subscriptions;
  subscribe.subscriptions_count = 1;
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(subscribe));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the client cannot encode an empty or invalid Topic Filter [MQTT-4.7.3-1] "
          "[MQTT-4.7.1-2] [MQTT-4.7.1-3]",
    "[v311][subscribe][encoder]") {
  const char *filter = GENERATE("", "a#", "a/#/b", "sport+", "+a");
  const mqtt_subscription subscriptions[] = { subscription(filter, 0) };
  mqtt_subscribe_message subscribe{};
  subscribe.packet_identifier = 10;
  subscribe.subscriptions = subscriptions;
  subscribe.subscriptions_count = 1;
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(subscribe));

  INFO("topic filter \"" << filter << "\"");
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the client cannot encode ill-formed UTF-8 in a Topic Filter [MQTT-3.8.3-1] "
          "[MQTT-1.5.3-1]",
    "[v311][subscribe][encoder]") {
  static const Bytes surrogate = hex("ed a0 80");
  mqtt_subscription subscriptions[] = { subscription("a", 0) };
  subscriptions[0].topic_filter = mqtt_utf8_string{ static_cast<mqtt_int2>(surrogate.size()), surrogate.data() };
  mqtt_subscribe_message subscribe{};
  subscribe.packet_identifier = 10;
  subscribe.subscriptions = subscriptions;
  subscribe.subscriptions_count = 1;
  EndpointPtr client = connected_client(4);

  Encoded encoded = encode(*client, message_of(subscribe));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v3.1.1 SUBSCRIBE: the server cannot encode a SUBSCRIBE", "[v311][subscribe][encoder]") {
  const mqtt_subscription subscriptions[] = { subscription("a", 0) };
  mqtt_subscribe_message subscribe{};
  subscribe.packet_identifier = 10;
  subscribe.subscriptions = subscriptions;
  subscribe.subscriptions_count = 1;
  EndpointPtr server = connected_server(4);

  Encoded encoded = encode(*server, message_of(subscribe));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 SUBSCRIBE: a server decodes what a client encodes", "[v311][subscribe][encoder][decoder]") {
  const mqtt_subscription subscriptions[] = { subscription("sport/+/player1", 2), subscription("$SYS/#", 0) };
  mqtt_subscribe_message subscribe{};
  subscribe.packet_identifier = 65535;
  subscribe.subscriptions = subscriptions;
  subscribe.subscriptions_count = 2;
  Pair pair = connected_pair(4);

  Decoded result = send(*pair.client, *pair.server, message_of(subscribe));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "topic_filter=\"sport/+/player1\"",
                               options(2),
                               "topic_filter=\"$SYS/#\"",
                               options(0),
                               "subscribe_end packet_identifier=65535" });
}
