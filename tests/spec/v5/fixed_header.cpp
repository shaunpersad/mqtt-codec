#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

using Events = std::vector<std::string>;

namespace {

const Factory a_new_server = [] { return new_server(); };
const Factory a_connected_server = [] { return connected_server(5); };
const Factory a_connected_client = [] { return connected_client(5); };

const std::string PUBLISH_END = "publish_end dup=0 qos=0 retain=0 packet_identifier=0";

void must_encode(Endpoint &endpoint, const mqtt_message &message) {
  Encoded encoded = encode(endpoint, message);
  INFO("setup: encode " << encoded);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
}

void must_decode(Endpoint &endpoint, const Bytes &bytes) {
  Decoded decoded = decode(endpoint, bytes);
  INFO("setup: decode " << decoded);
  REQUIRE(decoded.result == MQTT_RESULT_DONE);
  endpoint.recorder.events.clear();
}

/* A PUBLISH with Topic Name "t" and payload "x". */
mqtt_publish_message publish_of(unsigned qos, mqtt_int2 packet_identifier) {
  mqtt_publish_message publish{};
  publish.qos = qos & 3u;
  publish.topic_name = utf8("t");
  publish.packet_identifier = packet_identifier;
  publish.payload = payload_of("x");
  return publish;
}

mqtt_ack_message ack_of(mqtt_int2 packet_identifier) {
  mqtt_ack_message ack{};
  ack.packet_identifier = packet_identifier;
  return ack;
}

const mqtt_subscription SUBSCRIPTION_A[] = { { utf8("a"), {} } };
const mqtt_utf8_string FILTER_A[] = { utf8("a") };
const mqtt_byte GRANTED_QOS_0[] = { 0x00 };

mqtt_subscribe_message subscribe_of(mqtt_int2 packet_identifier) {
  mqtt_subscribe_message subscribe{};
  subscribe.packet_identifier = packet_identifier;
  subscribe.subscriptions = SUBSCRIPTION_A;
  subscribe.subscriptions_count = 1;
  return subscribe;
}

mqtt_unsubscribe_message unsubscribe_of(mqtt_int2 packet_identifier) {
  mqtt_unsubscribe_message unsubscribe{};
  unsubscribe.packet_identifier = packet_identifier;
  unsubscribe.topic_filters = FILTER_A;
  unsubscribe.topic_filters_count = 1;
  return unsubscribe;
}

mqtt_suback_message suback_of(mqtt_int2 packet_identifier) {
  mqtt_suback_message suback{};
  suback.packet_identifier = packet_identifier;
  suback.reason_codes = GRANTED_QOS_0;
  suback.reason_codes_count = 1;
  return suback;
}

const Bytes QOS_1_PUBLISH = packet(0x32, str("t") + u16(1) + props() + raw("x"));
const Bytes QOS_2_PUBLISH = packet(0x34, str("t") + u16(1) + props() + raw("x"));

/* A CONNECT with Authentication Method "a". */
const Bytes ENHANCED_CONNECT = connect_v5(props(prop_str(0x15, "a")));

mqtt_connect_message enhanced_connect_message() {
  static mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x15);
  properties.authentication_method = utf8("a");
  mqtt_connect_message connect = connect_message(5);
  connect.properties = &properties;
  return connect;
}

/* A server that sent a QoS 1 PUBLISH, so a PUBACK can follow. */
EndpointPtr server_awaiting_puback() {
  EndpointPtr server = connected_server(5);
  must_encode(*server, message_of(publish_of(1, 1)));
  return server;
}

/* A server that sent a QoS 2 PUBLISH, so a PUBREC can follow. */
EndpointPtr server_awaiting_pubrec() {
  EndpointPtr server = connected_server(5);
  must_encode(*server, message_of(publish_of(2, 1)));
  return server;
}

/* A server that received a QoS 2 PUBLISH and sent PUBREC, so a PUBREL can follow. */
EndpointPtr server_awaiting_pubrel() {
  EndpointPtr server = connected_server(5);
  must_decode(*server, QOS_2_PUBLISH);
  must_encode(*server, message_of(MQTT_PACKET_TYPE_PUBREC, ack_of(1)));
  return server;
}

/* A server that sent a QoS 2 PUBLISH, received PUBREC, and sent PUBREL, so a PUBCOMP can follow. */
EndpointPtr server_awaiting_pubcomp() {
  EndpointPtr server = server_awaiting_pubrec();
  must_decode(*server, hex("50 02 00 01"));
  must_encode(*server, message_of(MQTT_PACKET_TYPE_PUBREL, ack_of(1)));
  return server;
}

EndpointPtr client_awaiting_suback() {
  EndpointPtr client = connected_client(5);
  must_encode(*client, message_of(subscribe_of(1)));
  return client;
}

EndpointPtr client_awaiting_unsuback() {
  EndpointPtr client = connected_client(5);
  must_encode(*client, message_of(unsubscribe_of(1)));
  return client;
}

/* One packet type, received by an endpoint that expects it. */
struct Received {
  const char *name;
  uint8_t first_byte; /* With the flags the specification lists. */
  Factory make;
  Bytes rest; /* The bytes after the first byte. */
  mqtt_result result;
  Events events;
};

Bytes without_first_byte(const Bytes &bytes) {
  return Bytes(bytes.begin() + 1, bytes.end());
}

std::vector<Received> received_packets() {
  return {
    { "CONNECT",
        0x10,
        a_new_server,
        without_first_byte(connect_v5()),
        MQTT_RESULT_DONE,
        { "connect_begin",
            "connect_properties_begin length=0",
            "client_identifier=\"client\"",
            "connect_end protocol_version=5 clean_start=1 will=0 will_qos=0 will_retain=0 username=0 password=0 "
            "keep_alive=60" } },
    { "CONNACK",
        0x20,
        [] { return client_after(connect_message(5)); },
        hex("03 00 00 00"),
        MQTT_RESULT_DONE,
        { "connack_begin", "connack_properties_begin length=0", "connack_end session_present=0 reason_code=0x00" } },
    { "PUBLISH",
        0x30,
        a_connected_server,
        hex("05 00 01 74 00 78"),
        MQTT_RESULT_DONE,
        { "publish_begin", "topic_name=\"t\"", "publish_properties_begin length=0", "payload=\"x\"", PUBLISH_END } },
    { "PUBACK",
        0x40,
        server_awaiting_puback,
        hex("02 00 01"),
        MQTT_RESULT_DONE,
        { "puback_begin", "puback_end packet_identifier=1 reason_code=0x00" } },
    { "PUBREC",
        0x50,
        server_awaiting_pubrec,
        hex("02 00 01"),
        MQTT_RESULT_DONE,
        { "pubrec_begin", "pubrec_end packet_identifier=1 reason_code=0x00" } },
    { "PUBREL",
        0x62,
        server_awaiting_pubrel,
        hex("02 00 01"),
        MQTT_RESULT_DONE,
        { "pubrel_begin", "pubrel_end packet_identifier=1 reason_code=0x00" } },
    { "PUBCOMP",
        0x70,
        server_awaiting_pubcomp,
        hex("02 00 01"),
        MQTT_RESULT_DONE,
        { "pubcomp_begin", "pubcomp_end packet_identifier=1 reason_code=0x00" } },
    { "SUBSCRIBE",
        0x82,
        a_connected_server,
        hex("07 00 01 00 00 01 61 00"),
        MQTT_RESULT_DONE,
        { "subscribe_begin",
            "subscribe_properties_begin length=0",
            "topic_filter=\"a\"",
            "subscription_options qos=0 no_local=0 retain_as_published=0 retain_handling=0",
            "subscribe_end packet_identifier=1" } },
    { "SUBACK",
        0x90,
        client_awaiting_suback,
        hex("04 00 01 00 00"),
        MQTT_RESULT_DONE,
        { "suback_begin", "suback_properties_begin length=0", "reason_code=0x00", "suback_end packet_identifier=1" } },
    { "UNSUBSCRIBE",
        0xA2,
        a_connected_server,
        hex("06 00 01 00 00 01 61"),
        MQTT_RESULT_DONE,
        { "unsubscribe_begin",
            "unsubscribe_properties_begin length=0",
            "topic_filter=\"a\"",
            "unsubscribe_end packet_identifier=1" } },
    { "UNSUBACK",
        0xB0,
        client_awaiting_unsuback,
        hex("04 00 01 00 00"),
        MQTT_RESULT_DONE,
        { "unsuback_begin",
            "unsuback_properties_begin length=0",
            "reason_code=0x00",
            "unsuback_end packet_identifier=1" } },
    { "PINGREQ", 0xC0, a_connected_server, hex("00"), MQTT_RESULT_DONE, { "pingreq" } },
    { "PINGRESP", 0xD0, a_connected_client, hex("00"), MQTT_RESULT_DONE, { "pingresp" } },
    { "DISCONNECT",
        0xE0,
        a_connected_server,
        hex("00"),
        MQTT_RESULT_CLOSE_CONNECTION,
        { "disconnect_begin", "disconnect_end reason_code=0x00" } },
    { "AUTH",
        0xF0,
        [] { return server_after(ENHANCED_CONNECT); },
        hex("06 18 04 15 00 01 61"),
        MQTT_RESULT_DONE,
        { "auth_begin",
            "auth_properties_begin length=4",
            "property authentication_method=\"a\"",
            "auth_end reason_code=0x18" } },
  };
}

/* Every packet type except PUBLISH, whose flags carry DUP, QoS, and RETAIN. */
std::vector<Received> reserved_flag_packets() {
  std::vector<Received> packets;
  for (const Received &packet : received_packets()) {
    if (packet.first_byte != 0x30) {
      packets.push_back(packet);
    }
  }
  return packets;
}

struct TooLong {
  const char *name;
  Factory make;
  Bytes bytes;
  Events events;
};

} // namespace

/**
 * PACKET TYPE
 */

TEST_CASE("v5 fixed header: the decoder rejects packet type 0 as a Malformed Packet", "[v5][fixed_header][decoder]") {
  auto c = GENERATE_COPY(values<std::pair<const char *, Factory>>({
      { "a new server", a_new_server },
      { "a connected server", a_connected_server },
      { "a connected client", a_connected_client },
  }));
  Bytes bytes = GENERATE(hex("00 00"), hex("0f 00"), hex("00 02 00 01"));

  Decoded result = decode_checked(c.second, bytes);

  INFO(c.first << " decodes " << to_hex(bytes));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

/**
 * FLAGS
 */

TEST_CASE("v5 fixed header: the decoder accepts the flags the specification lists for each packet type "
          "[MQTT-2.1.3-1]",
    "[v5][fixed_header][decoder]") {
  Received c = GENERATE(from_range(received_packets()));

  Decoded result = decode_checked(c.make, u8(c.first_byte) + c.rest);

  INFO(c.name);
  REQUIRE(result.result == c.result);
  REQUIRE(result.consumed == 1 + c.rest.size());
  REQUIRE(result.events == c.events);
}

TEST_CASE("v5 fixed header: the decoder rejects every other flag value as a Malformed Packet [MQTT-2.1.3-1]",
    "[v5][fixed_header][decoder]") {
  Received c = GENERATE(from_range(reserved_flag_packets()));
  /* XOR with 1 to 15 gives each flag value except the listed one. */
  uint8_t change = static_cast<uint8_t>(GENERATE(range(1, 16)));
  uint8_t first_byte = static_cast<uint8_t>(c.first_byte ^ change);

  Decoded result = decode_checked(c.make, u8(first_byte) + c.rest);

  INFO(c.name << " with first byte " << to_hex(u8(first_byte)));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 fixed header: the server accepts every PUBLISH flag combination with QoS 0, 1, or 2",
    "[v5][fixed_header][decoder]") {
  uint8_t flags = static_cast<uint8_t>(GENERATE(0x0, 0x1, 0x2, 0x3, 0x4, 0x5, 0xA, 0xB, 0xC, 0xD));
  unsigned dup = (flags >> 3) & 1u;
  unsigned qos = (flags >> 1) & 3u;
  unsigned retain = flags & 1u;
  Bytes identifier = qos == 0 ? Bytes{} : u16(7);
  Bytes bytes = packet(static_cast<uint8_t>(0x30 | flags), str("t") + identifier + props() + raw("x"));

  Decoded result = decode_checked(a_connected_server, bytes);

  INFO("flags " << int(flags));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"t\"",
                               "publish_properties_begin length=0",
                               "payload=\"x\"",
                               "publish_end dup=" + std::to_string(dup) + " qos=" + std::to_string(qos) +
                                   " retain=" + std::to_string(retain) +
                                   " packet_identifier=" + std::to_string(qos == 0 ? 0 : 7) });
}

TEST_CASE("v5 fixed header: the decoder rejects PUBLISH QoS 3 and DUP on QoS 0 as a Malformed Packet",
    "[v5][fixed_header][decoder]") {
  uint8_t first_byte = static_cast<uint8_t>(GENERATE(0x36, 0x37, 0x3E, 0x3F, 0x38, 0x39));
  Factory make = GENERATE_COPY(a_connected_server, a_connected_client);
  Bytes bytes = packet(first_byte, str("t") + u16(1) + props() + raw("x"));

  Decoded result = decode_checked(make, bytes);

  INFO("first byte " << to_hex(u8(first_byte)));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 fixed header: the encoder writes the flags the specification lists for each packet type "
          "[MQTT-2.1.3-1]",
    "[v5][fixed_header][encoder]") {
  int type = GENERATE(range(1, 16));
  EndpointPtr from;
  mqtt_message message{};
  Bytes expected;
  switch (type) {
    case MQTT_PACKET_TYPE_CONNECT:
      from = new_client();
      message = message_of(connect_message(5));
      expected = hex("10 13 00 04 4d 51 54 54 05 02 00 3c 00 00 06 63 6c 69 65 6e 74");
      break;
    case MQTT_PACKET_TYPE_CONNACK:
      from = server_after(connect_v5());
      message = message_of(connack_message());
      expected = hex("20 03 00 00 00");
      break;
    case MQTT_PACKET_TYPE_PUBLISH:
      from = connected_client(5);
      message = message_of(publish_of(0, 0));
      expected = hex("30 05 00 01 74 00 78");
      break;
    case MQTT_PACKET_TYPE_PUBACK:
      from = connected_server(5);
      must_decode(*from, QOS_1_PUBLISH);
      message = message_of(MQTT_PACKET_TYPE_PUBACK, ack_of(1));
      expected = hex("40 02 00 01");
      break;
    case MQTT_PACKET_TYPE_PUBREC:
      from = connected_server(5);
      must_decode(*from, QOS_2_PUBLISH);
      message = message_of(MQTT_PACKET_TYPE_PUBREC, ack_of(1));
      expected = hex("50 02 00 01");
      break;
    case MQTT_PACKET_TYPE_PUBREL:
      from = server_awaiting_pubrec();
      must_decode(*from, hex("50 02 00 01"));
      message = message_of(MQTT_PACKET_TYPE_PUBREL, ack_of(1));
      expected = hex("62 02 00 01");
      break;
    case MQTT_PACKET_TYPE_PUBCOMP:
      from = server_awaiting_pubrel();
      must_decode(*from, hex("62 02 00 01"));
      message = message_of(MQTT_PACKET_TYPE_PUBCOMP, ack_of(1));
      expected = hex("70 02 00 01");
      break;
    case MQTT_PACKET_TYPE_SUBSCRIBE:
      from = connected_client(5);
      message = message_of(subscribe_of(1));
      expected = hex("82 07 00 01 00 00 01 61 00");
      break;
    case MQTT_PACKET_TYPE_SUBACK:
      from = connected_server(5);
      must_decode(*from, hex("82 07 00 01 00 00 01 61 00"));
      message = message_of(MQTT_PACKET_TYPE_SUBACK, suback_of(1));
      expected = hex("90 04 00 01 00 00");
      break;
    case MQTT_PACKET_TYPE_UNSUBSCRIBE:
      from = connected_client(5);
      message = message_of(unsubscribe_of(1));
      expected = hex("a2 06 00 01 00 00 01 61");
      break;
    case MQTT_PACKET_TYPE_UNSUBACK:
      from = connected_server(5);
      must_decode(*from, hex("a2 06 00 01 00 00 01 61"));
      message = message_of(MQTT_PACKET_TYPE_UNSUBACK, suback_of(1));
      expected = hex("b0 04 00 01 00 00");
      break;
    case MQTT_PACKET_TYPE_PINGREQ:
      from = connected_client(5);
      message = message_of(MQTT_PACKET_TYPE_PINGREQ);
      expected = hex("c0 00");
      break;
    case MQTT_PACKET_TYPE_PINGRESP:
      from = connected_server(5);
      message = message_of(MQTT_PACKET_TYPE_PINGRESP);
      expected = hex("d0 00");
      break;
    case MQTT_PACKET_TYPE_DISCONNECT:
      from = connected_client(5);
      message = message_of(MQTT_PACKET_TYPE_DISCONNECT, mqtt_reason_message{});
      expected = hex("e0 00");
      break;
    default: {
      static mqtt_properties method{};
      method.present = MQTT_PROPERTY(0x15);
      method.authentication_method = utf8("a");
      from = client_after(enhanced_connect_message());
      message = message_of(MQTT_PACKET_TYPE_AUTH, mqtt_reason_message{ 0x18, &method });
      expected = hex("f0 06 18 04 15 00 01 61");
      break;
    }
  }

  Encoded encoded = encode(*from, message);

  INFO("packet type " << type);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == expected);
}

TEST_CASE("v5 fixed header: the client encodes the PUBLISH DUP, QoS, and RETAIN flags", "[v5][fixed_header][encoder]") {
  auto c = GENERATE(values<std::pair<int, const char *>>({
      { 0x1, "31 05 00 01 74 00 78" },
      { 0x2, "32 07 00 01 74 00 09 00 78" },
      { 0xA, "3a 07 00 01 74 00 09 00 78" },
      { 0x5, "35 07 00 01 74 00 09 00 78" },
      { 0xD, "3d 07 00 01 74 00 09 00 78" },
  }));
  mqtt_publish_message publish = publish_of((c.first >> 1) & 3, 9);
  publish.dup = (c.first >> 3) & 1;
  publish.retain = c.first & 1;
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(publish));

  INFO("flags " << c.first);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex(c.second));
}

TEST_CASE("v5 fixed header: the client cannot encode PUBLISH QoS 3 or DUP on QoS 0", "[v5][fixed_header][encoder]") {
  auto c = GENERATE(values<std::pair<unsigned, unsigned>>({ { 3, 0 }, { 3, 1 }, { 0, 1 } }));
  mqtt_publish_message publish = publish_of(c.first, 1);
  publish.dup = c.second & 1u;
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(publish));

  INFO("QoS " << c.first << " DUP " << c.second);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(client->codec.send_quota == 65535);
}

/**
 * REMAINING LENGTH
 */

TEST_CASE("v5 fixed header: the server decodes a Remaining Length of 1, 2, and 3 bytes [MQTT-1.5.5-1]",
    "[v5][fixed_header][decoder]") {
  auto c = GENERATE(values<std::pair<size_t, const char *>>({
      { 4, "04" },
      { 127, "7f" },
      { 128, "80 01" },
      { 16383, "ff 7f" },
      { 16384, "80 80 01" },
  }));
  /* Topic Name "t" (3 bytes) and a Property Length of 0 (1 byte), then the payload. */
  std::string payload(c.first - 4, 'p');
  Bytes bytes = u8(0x30) + hex(c.second) + str("t") + props() + raw(payload);

  Decoded result = decode_checked(a_connected_server, bytes);

  INFO("Remaining Length " << c.first);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"t\"",
                               "publish_properties_begin length=0",
                               "payload=\"" + payload + "\"",
                               PUBLISH_END });
}

TEST_CASE("v5 fixed header: the server decodes a Remaining Length of 4 bytes [MQTT-1.5.5-1]",
    "[v5][fixed_header][decoder]") {
  auto c = GENERATE(values<std::pair<size_t, const char *>>({ { 2097151, "ff ff 7f" }, { 2097152, "80 80 80 01" } }));
  std::string payload(c.first - 4, 'p');
  Bytes bytes = u8(0x30) + hex(c.second) + str("t") + props() + raw(payload);
  EndpointPtr server = connected_server(5);

  /* The packet is too large to decode at every split, so this test decodes it once. */
  Decoded result = decode(*server, bytes);

  INFO("Remaining Length " << c.first);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"t\"",
                               "publish_properties_begin length=0",
                               "payload=\"" + payload + "\"",
                               PUBLISH_END });
}

TEST_CASE("v5 fixed header: the server accepts the largest Remaining Length, 268,435,455",
    "[v5][fixed_header][decoder]") {
  /* Only the start of the packet. The decoder accepts input that ends inside a packet. */
  Bytes bytes = hex("30 ff ff ff 7f") + str("t") + props() + repeat('p', 100);

  Decoded result = decode_checked(a_connected_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"t\"", "publish_properties_begin length=0" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 fixed header: the decoder rejects a Remaining Length of 5 bytes as a Malformed Packet",
    "[v5][fixed_header][decoder]") {
  Bytes bytes = GENERATE(hex("30 80 80 80 80 01"), hex("c0 ff ff ff ff 7f"), hex("c0 80 80 80 80 00"));

  Decoded result = decode_checked(a_connected_server, bytes);

  /* The 4th byte of the Remaining Length asks for a 5th, so the 4th byte is the error. */
  INFO(to_hex(bytes));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 4);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 fixed header: the decoder rejects a Remaining Length not in the fewest bytes [MQTT-1.5.5-1]",
    "[v5][fixed_header][decoder]") {
  auto c = GENERATE(values<std::pair<const char *, size_t>>({
      { "c0 80 00", 2 },
      { "30 85 00 00 01 74 00 78", 2 },
      { "30 85 80 00 00 01 74 00 78", 3 },
      { "30 85 80 80 00 00 01 74 00 78", 4 },
  }));
  Bytes bytes = hex(c.first);

  Decoded result = decode_checked(a_connected_server, bytes);

  INFO(c.first);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == c.second);
  REQUIRE(result.events.empty());
}

TEST_CASE("v5 fixed header: the server rejects a Remaining Length that ends inside a field",
    "[v5][fixed_header][decoder]") {
  /* The Remaining Length ends after the length of the first Topic Filter, which asks for 5 bytes. */
  Bytes bytes = hex("82 05 00 01 00 00 05") + raw("abcde") + u8(0);

  Decoded result = decode_checked(a_connected_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 6);
  REQUIRE(result.events == Events{ "subscribe_begin", "subscribe_properties_begin length=0" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 fixed header: the decoder rejects a Remaining Length longer than the packet's fields",
    "[v5][fixed_header][decoder]") {
  TooLong c = GENERATE(values<TooLong>({
      { "CONNACK",
          [] { return client_after(connect_message(5)); },
          hex("20 04 00 00 00 00"),
          { "connack_begin", "connack_properties_begin length=0" } },
      { "PUBACK",
          server_awaiting_puback,
          hex("40 05 00 01 00 00 00"),
          { "puback_begin", "puback_properties_begin length=0" } },
  }));

  Decoded result = decode_checked(c.make, c.bytes);

  /* The error is the first byte after the last field. */
  INFO(c.name);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == c.bytes.size() - 1);
  REQUIRE(result.events == c.events);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 fixed header: the client encodes a Remaining Length of 1 to 4 bytes [MQTT-1.5.5-1]",
    "[v5][fixed_header][encoder]") {
  auto c = GENERATE(values<std::pair<size_t, const char *>>({
      { 127, "7f" },
      { 128, "80 01" },
      { 16383, "ff 7f" },
      { 16384, "80 80 01" },
      { 2097151, "ff ff 7f" },
      { 2097152, "80 80 80 01" },
      { 268435455, "ff ff ff 7f" },
  }));
  mqtt_publish_message publish = publish_of(0, 0);
  /* NULL payload data: the encoder writes everything except the payload. */
  publish.payload = mqtt_payload{ c.first - 4, nullptr };
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(publish));

  INFO("Remaining Length " << c.first);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == u8(0x30) + hex(c.second) + hex("00 01 74 00"));
}

TEST_CASE("v5 fixed header: the client cannot encode a Remaining Length above 268,435,455",
    "[v5][fixed_header][encoder]") {
  mqtt_publish_message publish = publish_of(0, 0);
  publish.payload = mqtt_payload{ 268435452u, nullptr };
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(publish));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
}

/**
 * MAXIMUM PACKET SIZE FROM THE SETTINGS
 */

TEST_CASE("v5 fixed header: the server accepts a packet equal to settings.maximum_packet_size",
    "[v5][fixed_header][decoder]") {
  auto c = GENERATE(values<std::pair<mqtt_int4, const char *>>({ { 30, "1c" }, { 200, "c5 01" } }));
  Factory limited = [c] { return connected_server(5, [c](mqtt_codec_settings &s) { s.maximum_packet_size = c.first; }); };
  Bytes rl = hex(c.second);
  std::string payload(c.first - 1 - rl.size() - 4, 'p');
  Bytes bytes = u8(0x30) + rl + str("t") + props() + raw(payload);

  Decoded result = decode_checked(limited, bytes);

  INFO("maximum " << c.first);
  REQUIRE(bytes.size() == c.first);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == PUBLISH_END);
}

TEST_CASE("v5 fixed header: the server rejects a packet one byte larger than settings.maximum_packet_size",
    "[v5][fixed_header][decoder]") {
  auto c = GENERATE(values<std::pair<mqtt_int4, const char *>>({ { 30, "1d" }, { 200, "c6 01" } }));
  Factory limited = [c] { return connected_server(5, [c](mqtt_codec_settings &s) { s.maximum_packet_size = c.first; }); };
  Bytes rl = hex(c.second);
  std::string payload(c.first + 1 - 1 - rl.size() - 4, 'p');
  Bytes bytes = u8(0x30) + rl + str("t") + props() + raw(payload);

  Decoded result = decode_checked(limited, bytes);

  INFO("maximum " << c.first);
  REQUIRE(bytes.size() == c.first + 1);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(result.consumed == rl.size());
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 fixed header: the client rejects a packet larger than settings.maximum_packet_size",
    "[v5][fixed_header][decoder]") {
  Factory limited = [] { return connected_client(5, [](mqtt_codec_settings &s) { s.maximum_packet_size = 8; }); };
  Bytes fits = hex("30 06 00 01 74 00 78 79");
  Bytes too_large = hex("30 07 00 01 74 00 78 79 7a");

  Decoded accepted = decode_checked(limited, fits);
  Decoded rejected = decode_checked(limited, too_large);

  REQUIRE(accepted.result == MQTT_RESULT_DONE);
  REQUIRE(accepted.events.back() == PUBLISH_END);
  REQUIRE(rejected.result == MQTT_RESULT_ERROR);
  REQUIRE(rejected.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(rejected.consumed == 1);
  REQUIRE(rejected.events.empty());
}

/**
 * STREAMING
 */

TEST_CASE("v5 fixed header: the server decodes several packets from one buffer", "[v5][fixed_header][decoder]") {
  Bytes bytes = hex("c0 00") + hex("30 05 00 01 74 00 78") + hex("82 07 00 01 00 00 01 61 01") + hex("c0 00");

  Decoded result = decode_checked(a_connected_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events == Events{ "pingreq",
                               "publish_begin",
                               "topic_name=\"t\"",
                               "publish_properties_begin length=0",
                               "payload=\"x\"",
                               PUBLISH_END,
                               "subscribe_begin",
                               "subscribe_properties_begin length=0",
                               "topic_filter=\"a\"",
                               "subscription_options qos=1 no_local=0 retain_as_published=0 retain_handling=0",
                               "subscribe_end packet_identifier=1",
                               "pingreq" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 fixed header: the server decodes a packet split across three calls", "[v5][fixed_header][decoder]") {
  EndpointPtr server = connected_server(5);
  Bytes first = hex("30");
  Bytes second = hex("06 00");
  Bytes third = hex("01 74 00 78 79");

  mqtt_result result_1 = mqtt_codec_decode(&server->codec, first.data(), first.size());
  size_t parsed_1 = server->codec.decoder.data_parsed;
  Events events_1 = server->recorder.events;
  mqtt_result result_2 = mqtt_codec_decode(&server->codec, second.data(), second.size());
  size_t parsed_2 = server->codec.decoder.data_parsed;
  Events events_2 = server->recorder.events;
  mqtt_result result_3 = mqtt_codec_decode(&server->codec, third.data(), third.size());
  size_t parsed_3 = server->codec.decoder.data_parsed;

  REQUIRE(result_1 == MQTT_RESULT_DONE);
  REQUIRE(parsed_1 == 1);
  REQUIRE(events_1.empty());
  REQUIRE(result_2 == MQTT_RESULT_DONE);
  REQUIRE(parsed_2 == 2);
  REQUIRE(events_2 == Events{ "publish_begin" });
  REQUIRE(result_3 == MQTT_RESULT_DONE);
  REQUIRE(parsed_3 == 5);
  REQUIRE(server->recorder.events == Events{ "publish_begin",
                                         "topic_name=\"t\"",
                                         "publish_properties_begin length=0",
                                         "payload=\"xy\"",
                                         PUBLISH_END });
}

/**
 * HANDLING ERRORS
 */

TEST_CASE("v5 errors: the server closes the connection after a Malformed Packet or a Protocol Error "
          "[MQTT-4.13.1-1]",
    "[v5][errors][decoder]") {
  auto c = GENERATE(values<std::tuple<const char *, Bytes, int>>({
      { "reserved flags", hex("c1 00"), MQTT_REASON_CODE_MALFORMED_PACKET },
      { "ill-formed UTF-8", hex("30 05 00 01 ff 00 78"), MQTT_REASON_CODE_MALFORMED_PACKET },
      { "a PINGRESP from the client", hex("d0 00"), MQTT_REASON_CODE_PROTOCOL_ERROR },
      { "a QoS 1 PUBLISH with Packet Identifier 0", hex("32 07 00 01 74 00 00 00 78"), MQTT_REASON_CODE_PROTOCOL_ERROR },
  }));
  EndpointPtr server = connected_server(5);
  Bytes more = hex("c0 00");

  Decoded first = decode(*server, std::get<1>(c));
  mqtt_result again = mqtt_codec_decode(&server->codec, more.data(), more.size());
  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_PINGRESP));

  INFO(std::get<0>(c));
  REQUIRE(first.result == MQTT_RESULT_ERROR);
  REQUIRE(first.reason_code == std::get<2>(c));
  REQUIRE(first.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(again == MQTT_RESULT_ERROR);
  REQUIRE(server->codec.decoder.data_parsed == 0);
  REQUIRE(server->codec.decoder.reason_code == std::get<2>(c));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 errors: the server closes the connection after an error in the CONNECT [MQTT-4.13.1-1]",
    "[v5][errors][decoder]") {
  Bytes bytes = connect_v5(props(), 0x03) + hex("c0 00");

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 9);
  REQUIRE(result.events == Events{ "connect_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 errors: the client closes the connection after a CONNACK with a Reason Code of 0x80 or more "
          "[MQTT-4.13.2-1]",
    "[v5][errors][decoder]") {
  uint8_t reason_code = static_cast<uint8_t>(GENERATE(0x80, 0x81, 0x87, 0x9F));
  Factory waiting = [] { return client_after(connect_message(5)); };
  Bytes bytes = packet(0x20, u8(0) + u8(reason_code) + props()) + hex("d0 00");

  Decoded result = decode_checked(waiting, bytes);

  INFO("Reason Code " << reason_hex(reason_code));
  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 5);
  REQUIRE(result.events == Events{ "connack_begin",
                               "connack_properties_begin length=0",
                               "connack_end session_present=0 reason_code=" + reason_hex(reason_code) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 errors: the server closes the connection after it sends a CONNACK with a Reason Code of 0x80 or more "
          "[MQTT-4.13.2-1]",
    "[v5][errors][encoder]") {
  uint8_t reason_code = static_cast<uint8_t>(GENERATE(0x80, 0x85, 0x9F));
  mqtt_connack_message connack = connack_message();
  connack.reason_code = reason_code;
  EndpointPtr server = server_after(connect_v5());

  Encoded encoded = encode(*server, message_of(connack));

  INFO("Reason Code " << reason_hex(reason_code));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("20 03 00") + u8(reason_code) + hex("00"));
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 errors: each side closes the connection after a DISCONNECT with a Reason Code of 0x80 or more "
          "[MQTT-4.13.2-1]",
    "[v5][errors][decoder][encoder]") {
  /* 0x80 (Unspecified error) is valid from both sides. 0x8B (Server shutting down) is valid from the server. */
  auto c = GENERATE(values<std::pair<bool, uint8_t>>({ { true, 0x80 }, { false, 0x80 }, { false, 0x8B } }));
  bool from_client = c.first;
  Pair pair = connected_pair(5);
  Endpoint &sender = from_client ? *pair.client : *pair.server;
  Endpoint &receiver = from_client ? *pair.server : *pair.client;

  Encoded encoded = encode(sender, message_of(MQTT_PACKET_TYPE_DISCONNECT, mqtt_reason_message{ c.second, nullptr }));
  Decoded decoded = decode(receiver, encoded.bytes);

  INFO((from_client ? "client" : "server") << " sends " << reason_hex(c.second));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("e0 01") + u8(c.second));
  REQUIRE(sender.codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(decoded.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(decoded.events == Events{ "disconnect_begin", "disconnect_end reason_code=" + reason_hex(c.second) });
  REQUIRE(decoded.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}
