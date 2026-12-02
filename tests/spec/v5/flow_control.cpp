#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

#include <tuple>

using Events = std::vector<std::string>;

namespace {

const char *role(mqtt_codec_mode mode) {
  return mode == MQTT_CODEC_MODE_SERVER ? "server" : "client";
}

/* A connected endpoint that sent these CONNECT (client) or CONNACK (server) properties. */
EndpointPtr announcing(mqtt_codec_mode mode, const mqtt_properties &properties) {
  if (mode == MQTT_CODEC_MODE_SERVER) {
    mqtt_connack_message connack = connack_message();
    connack.properties = &properties;
    return connected_server(connect_v5(), connack);
  }
  mqtt_connect_message connect = connect_message(5);
  connect.properties = &properties;
  return connected_client(connect, connack_v5());
}

EndpointPtr announcing_receive_maximum(mqtt_codec_mode mode, mqtt_int2 value) {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x21);
  properties.receive_maximum = value;
  return announcing(mode, properties);
}

/* A connected endpoint whose peer sent these CONNECT (to a server) or CONNACK (to a client) properties. */
EndpointPtr told(mqtt_codec_mode mode, const Bytes &properties) {
  return mode == MQTT_CODEC_MODE_SERVER ? connected_server(connect_v5(props(properties)), connack_message())
                                        : connected_client(connect_message(5), connack_v5(props(properties)));
}

mqtt_publish_message publish_message(unsigned qos, mqtt_int2 packet_identifier) {
  mqtt_publish_message message{};
  message.qos = qos & 3u;
  message.topic_name = utf8("a");
  message.packet_identifier = packet_identifier;
  message.payload = payload_of("");
  return message;
}

mqtt_message publish_of(unsigned qos, mqtt_int2 packet_identifier) {
  return message_of(publish_message(qos, packet_identifier));
}

mqtt_message ack_of(mqtt_packet_type type, mqtt_int2 packet_identifier, mqtt_byte reason_code = 0) {
  mqtt_ack_message ack{};
  ack.packet_identifier = packet_identifier;
  ack.reason_code = reason_code;
  return message_of(type, ack);
}

/* Encodes a message that the test needs as a step, and requires success. */
void encode_step(Endpoint &endpoint, const mqtt_message &message) {
  Encoded encoded = encode(endpoint, message);
  INFO("step: encode " << encoded);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
}

/* Decodes bytes that the test needs as a step, and requires success. */
void decode_step(Endpoint &endpoint, const Bytes &bytes) {
  Decoded decoded = decode(endpoint, bytes);
  INFO("step: decode " << to_hex(bytes) << " " << decoded);
  REQUIRE(decoded.result == MQTT_RESULT_DONE);
}

/* A QoS 1 or QoS 2 PUBLISH on the wire. */
Bytes publish_bytes(int qos, int packet_identifier, int dup = 0) {
  uint8_t first_byte = static_cast<uint8_t>(0x30 | (dup << 3) | (qos << 1));
  return packet(first_byte, str("a") + u16(static_cast<uint16_t>(packet_identifier)) + props());
}

/* An endpoint that announced Receive Maximum 1 and has received one QoS 1 PUBLISH with Packet Identifier 1. */
EndpointPtr full_receiver(mqtt_codec_mode mode) {
  EndpointPtr endpoint = announcing_receive_maximum(mode, 1);
  decode_step(*endpoint, publish_bytes(1, 1));
  return endpoint;
}

/* An endpoint whose peer announced Receive Maximum 1, and which has sent one PUBLISH at this QoS. */
EndpointPtr sender_out_of_quota(mqtt_codec_mode mode, unsigned qos = 1) {
  EndpointPtr endpoint = told(mode, prop_u16(0x21, 1));
  encode_step(*endpoint, publish_of(qos, 1));
  REQUIRE(endpoint->codec.send_quota == 0);
  return endpoint;
}

/* Messages that a client can send while its send quota is 0, with their bytes. */
std::vector<std::pair<mqtt_message, Bytes>> client_messages() {
  static const mqtt_subscription subscription{ utf8("a/b"), { 1, 0, 0, 0 } };
  static const mqtt_utf8_string filter = utf8("a/b");
  mqtt_subscribe_message subscribe{};
  subscribe.packet_identifier = 2;
  subscribe.subscriptions = &subscription;
  subscribe.subscriptions_count = 1;
  mqtt_unsubscribe_message unsubscribe{};
  unsubscribe.packet_identifier = 3;
  unsubscribe.topic_filters = &filter;
  unsubscribe.topic_filters_count = 1;
  return {
    { publish_of(0, 0), packet(0x30, str("a") + props()) },
    { ack_of(MQTT_PACKET_TYPE_PUBACK, 4), hex("40 02 00 04") },
    { ack_of(MQTT_PACKET_TYPE_PUBREC, 4), hex("50 02 00 04") },
    { ack_of(MQTT_PACKET_TYPE_PUBREL, 4), hex("62 02 00 04") },
    { ack_of(MQTT_PACKET_TYPE_PUBCOMP, 4), hex("70 02 00 04") },
    { message_of(subscribe), packet(0x82, u16(2) + props() + str("a/b") + u8(0x01)) },
    { message_of(unsubscribe), packet(0xA2, u16(3) + props() + str("a/b")) },
    { message_of(MQTT_PACKET_TYPE_PINGREQ), hex("c0 00") },
  };
}

/* Messages that a server can send while its send quota is 0, with their bytes. */
std::vector<std::pair<mqtt_message, Bytes>> server_messages() {
  static const mqtt_byte granted[] = { 0x01 };
  static const mqtt_byte success[] = { 0x00 };
  mqtt_suback_message suback{};
  suback.packet_identifier = 2;
  suback.reason_codes = granted;
  suback.reason_codes_count = 1;
  mqtt_suback_message unsuback{};
  unsuback.packet_identifier = 3;
  unsuback.reason_codes = success;
  unsuback.reason_codes_count = 1;
  return {
    { publish_of(0, 0), packet(0x30, str("a") + props()) },
    { ack_of(MQTT_PACKET_TYPE_PUBACK, 4), hex("40 02 00 04") },
    { ack_of(MQTT_PACKET_TYPE_PUBREC, 4), hex("50 02 00 04") },
    { ack_of(MQTT_PACKET_TYPE_PUBREL, 4), hex("62 02 00 04") },
    { ack_of(MQTT_PACKET_TYPE_PUBCOMP, 4), hex("70 02 00 04") },
    { message_of(MQTT_PACKET_TYPE_SUBACK, suback), packet(0x90, u16(2) + props() + u8(0x01)) },
    { message_of(MQTT_PACKET_TYPE_UNSUBACK, unsuback), packet(0xB0, u16(3) + props() + u8(0x00)) },
    { message_of(MQTT_PACKET_TYPE_PINGRESP), hex("d0 00") },
  };
}

} // namespace

/**
 * LIMITS FROM CONNECT AND CONNACK
 */

TEST_CASE("v5 flow control: the client takes its send quota and the server limits from the CONNACK [MQTT-4.9.0-1]",
    "[v5][flow_control]") {
  Bytes properties = prop_u16(0x21, 3) + prop_u16(0x22, 7) + prop_byte(0x24, 1) + prop_byte(0x25, 0) +
                     prop_u32(0x27, 1000) + prop_byte(0x28, 0) + prop_byte(0x29, 0) + prop_byte(0x2A, 0);

  EndpointPtr client = connected_client(connect_message(5), connack_v5(props(properties)));

  REQUIRE(client->codec.send_quota == 3);
  REQUIRE(client->codec.peer_limits.receive_maximum == 3);
  REQUIRE(client->codec.peer_limits.topic_alias_maximum == 7);
  REQUIRE(client->codec.peer_limits.maximum_qos == 1);
  REQUIRE(client->codec.peer_limits.retain_available == 0);
  REQUIRE(client->codec.peer_limits.maximum_packet_size == 1000);
  REQUIRE(client->codec.peer_limits.wildcard_subscription_available == 0);
  REQUIRE(client->codec.peer_limits.subscription_identifiers_available == 0);
  REQUIRE(client->codec.peer_limits.shared_subscription_available == 0);
}

TEST_CASE("v5 flow control: the client uses the defaults for limits that the CONNACK leaves out [MQTT-4.9.0-1]",
    "[v5][flow_control]") {
  EndpointPtr client = connected_client(5);

  REQUIRE(client->codec.send_quota == 65535);
  REQUIRE(client->codec.peer_limits.receive_maximum == 65535);
  REQUIRE(client->codec.peer_limits.topic_alias_maximum == 0);
  REQUIRE(client->codec.peer_limits.maximum_qos == 2);
  REQUIRE(client->codec.peer_limits.retain_available == 1);
  REQUIRE(client->codec.peer_limits.wildcard_subscription_available == 1);
  REQUIRE(client->codec.peer_limits.subscription_identifiers_available == 1);
  REQUIRE(client->codec.peer_limits.shared_subscription_available == 1);
}

TEST_CASE("v5 flow control: the server takes its send quota and the client limits from the CONNECT [MQTT-4.9.0-1]",
    "[v5][flow_control]") {
  Bytes properties = prop_u16(0x21, 4) + prop_u16(0x22, 9) + prop_u32(0x27, 500);

  EndpointPtr server = connected_server(connect_v5(props(properties)), connack_message());

  REQUIRE(server->codec.send_quota == 4);
  REQUIRE(server->codec.peer_limits.receive_maximum == 4);
  REQUIRE(server->codec.peer_limits.topic_alias_maximum == 9);
  REQUIRE(server->codec.peer_limits.maximum_packet_size == 500);
}

TEST_CASE("v5 flow control: the server uses the defaults for limits that the CONNECT leaves out [MQTT-4.9.0-1]",
    "[v5][flow_control]") {
  EndpointPtr server = connected_server(5);

  REQUIRE(server->codec.send_quota == 65535);
  REQUIRE(server->codec.peer_limits.receive_maximum == 65535);
  REQUIRE(server->codec.peer_limits.topic_alias_maximum == 0);
}

TEST_CASE("v5 flow control: the client records the limits it sent in the CONNECT", "[v5][flow_control]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x21) | MQTT_PROPERTY(0x22) | MQTT_PROPERTY(0x27);
  properties.receive_maximum = 5;
  properties.topic_alias_maximum = 3;
  properties.maximum_packet_size = 200;

  EndpointPtr client = announcing(MQTT_CODEC_MODE_CLIENT, properties);

  REQUIRE(client->codec.local_limits.receive_maximum == 5);
  REQUIRE(client->codec.local_limits.topic_alias_maximum == 3);
  REQUIRE(client->codec.local_limits.maximum_packet_size == 200);
}

TEST_CASE("v5 flow control: the client uses the defaults for limits that its CONNECT leaves out",
    "[v5][flow_control]") {
  EndpointPtr client = connected_client(5);

  REQUIRE(client->codec.local_limits.receive_maximum == 65535);
  REQUIRE(client->codec.local_limits.topic_alias_maximum == 0);
}

TEST_CASE("v5 flow control: the server records the limits it sent in the CONNACK", "[v5][flow_control]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x21) | MQTT_PROPERTY(0x22) | MQTT_PROPERTY(0x24) | MQTT_PROPERTY(0x25) |
                       MQTT_PROPERTY(0x27) | MQTT_PROPERTY(0x28) | MQTT_PROPERTY(0x29) | MQTT_PROPERTY(0x2A);
  properties.receive_maximum = 6;
  properties.topic_alias_maximum = 4;
  properties.maximum_qos = 1;
  properties.retain_available = 0;
  properties.maximum_packet_size = 300;
  properties.wildcard_subscription_available = 0;
  properties.subscription_identifier_available = 0;
  properties.shared_subscription_available = 0;

  EndpointPtr server = announcing(MQTT_CODEC_MODE_SERVER, properties);

  REQUIRE(server->codec.local_limits.receive_maximum == 6);
  REQUIRE(server->codec.local_limits.topic_alias_maximum == 4);
  REQUIRE(server->codec.local_limits.maximum_qos == 1);
  REQUIRE(server->codec.local_limits.retain_available == 0);
  REQUIRE(server->codec.local_limits.maximum_packet_size == 300);
  REQUIRE(server->codec.local_limits.wildcard_subscription_available == 0);
  REQUIRE(server->codec.local_limits.subscription_identifiers_available == 0);
  REQUIRE(server->codec.local_limits.shared_subscription_available == 0);
}

TEST_CASE("v5 flow control: the server uses the defaults for limits that its CONNACK leaves out",
    "[v5][flow_control]") {
  EndpointPtr server = connected_server(5);

  REQUIRE(server->codec.local_limits.receive_maximum == 65535);
  REQUIRE(server->codec.local_limits.topic_alias_maximum == 0);
  REQUIRE(server->codec.local_limits.maximum_qos == 2);
  REQUIRE(server->codec.local_limits.retain_available == 1);
  REQUIRE(server->codec.local_limits.wildcard_subscription_available == 1);
  REQUIRE(server->codec.local_limits.subscription_identifiers_available == 1);
  REQUIRE(server->codec.local_limits.shared_subscription_available == 1);
}

/**
 * SEND QUOTA (ENCODER)
 */

TEST_CASE("v5 flow control: each QoS 1 or QoS 2 PUBLISH uses one unit of send quota, and QoS 0 uses none "
          "[MQTT-4.9.0-2] [MQTT-3.3.4-7] [MQTT-3.3.4-9]",
    "[v5][flow_control][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  EndpointPtr endpoint = told(mode, prop_u16(0x21, 2));
  INFO("sender " << role(mode));
  REQUIRE(endpoint->codec.send_quota == 2);

  REQUIRE(encode(*endpoint, publish_of(0, 0)).result == MQTT_RESULT_DONE);
  REQUIRE(endpoint->codec.send_quota == 2);

  REQUIRE(encode(*endpoint, publish_of(1, 1)).result == MQTT_RESULT_DONE);
  REQUIRE(endpoint->codec.send_quota == 1);

  REQUIRE(encode(*endpoint, publish_of(2, 2)).result == MQTT_RESULT_DONE);
  REQUIRE(endpoint->codec.send_quota == 0);
}

TEST_CASE("v5 flow control: the sender cannot encode a QoS 1 or QoS 2 PUBLISH when its send quota is 0 "
          "[MQTT-4.9.0-2] [MQTT-3.3.4-7] [MQTT-3.3.4-9]",
    "[v5][flow_control][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  unsigned qos = GENERATE(1u, 2u);
  EndpointPtr endpoint = sender_out_of_quota(mode);

  Encoded encoded = encode(*endpoint, publish_of(qos, 2));

  INFO("sender " << role(mode) << ", QoS " << qos);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_RECEIVE_MAXIMUM_EXCEEDED);
  REQUIRE(endpoint->codec.send_quota == 0);
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 flow control: the client still encodes other packets when its send quota is 0 [MQTT-3.3.4-8] "
          "[MQTT-4.9.0-3]",
    "[v5][flow_control][encoder]") {
  size_t index = GENERATE(range<size_t>(0, 8));
  EndpointPtr client = sender_out_of_quota(MQTT_CODEC_MODE_CLIENT);
  std::pair<mqtt_message, Bytes> message = client_messages()[index];

  Encoded encoded = encode(*client, message.first);

  INFO("message " << index);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == message.second);
  REQUIRE(client->codec.send_quota == 0);
}

TEST_CASE("v5 flow control: the server still encodes other packets when its send quota is 0 [MQTT-3.3.4-10] "
          "[MQTT-4.9.0-3]",
    "[v5][flow_control][encoder]") {
  size_t index = GENERATE(range<size_t>(0, 8));
  EndpointPtr server = sender_out_of_quota(MQTT_CODEC_MODE_SERVER);
  std::pair<mqtt_message, Bytes> message = server_messages()[index];

  Encoded encoded = encode(*server, message.first);

  INFO("message " << index);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == message.second);
  REQUIRE(server->codec.send_quota == 0);
}

TEST_CASE("v5 flow control: the sender still decodes packets when its send quota is 0 [MQTT-4.9.0-3]",
    "[v5][flow_control][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  EndpointPtr endpoint = sender_out_of_quota(mode);
  Bytes ping = mode == MQTT_CODEC_MODE_SERVER ? hex("c0 00") : hex("d0 00");

  Decoded result = decode(*endpoint, publish_bytes(1, 9) + ping);

  INFO("sender " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a\"",
                               "publish_properties_begin length=0",
                               "payload=\"\"",
                               "publish_end dup=0 qos=1 retain=0 packet_identifier=9",
                               mode == MQTT_CODEC_MODE_SERVER ? "pingreq" : "pingresp" });
}

TEST_CASE("v5 flow control: a PUBACK or PUBCOMP with any Reason Code returns one unit of send quota",
    "[v5][flow_control][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes ack = GENERATE(hex("40 02 00 01"),
      hex("40 03 00 01 80"),
      hex("40 03 00 01 97"),
      hex("70 02 00 01"),
      hex("70 03 00 01 92"));
  EndpointPtr endpoint = sender_out_of_quota(mode);

  decode_step(*endpoint, ack);

  INFO("sender " << role(mode) << ", acknowledgement " << to_hex(ack));
  REQUIRE(endpoint->codec.send_quota == 1);
  Encoded encoded = encode(*endpoint, publish_of(1, 2));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(endpoint->codec.send_quota == 0);
}

TEST_CASE("v5 flow control: the client gets one unit of send quota back for a PUBACK with No matching subscribers",
    "[v5][flow_control][decoder]") {
  EndpointPtr client = sender_out_of_quota(MQTT_CODEC_MODE_CLIENT);

  decode_step(*client, hex("40 03 00 01 10"));

  REQUIRE(client->codec.send_quota == 1);
}

TEST_CASE("v5 flow control: a PUBREC with a Reason Code of 0x80 or more returns one unit of send quota, because the "
          "PUBLISH is acknowledged [MQTT-4.4.0-2]",
    "[v5][flow_control][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  uint8_t code = GENERATE(0x80, 0x83, 0x87, 0x90, 0x91, 0x97, 0x99);
  EndpointPtr endpoint = sender_out_of_quota(mode, 2);

  decode_step(*endpoint, packet(0x50, u16(1) + u8(code)));

  INFO("sender " << role(mode) << ", reason code " << int(code));
  REQUIRE(endpoint->codec.send_quota == 1);
  REQUIRE(encode(*endpoint, publish_of(2, 2)).result == MQTT_RESULT_DONE);
}

TEST_CASE("v5 flow control: a PUBREC with a Reason Code below 0x80, or a PUBREL, does not return send quota",
    "[v5][flow_control][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes ack = GENERATE(hex("50 02 00 01"), hex("50 03 00 01 00"), hex("62 02 00 01"), hex("62 03 00 01 92"));
  EndpointPtr endpoint = sender_out_of_quota(mode, 2);

  decode_step(*endpoint, ack);

  INFO("sender " << role(mode) << ", acknowledgement " << to_hex(ack));
  REQUIRE(endpoint->codec.send_quota == 0);
  Encoded encoded = encode(*endpoint, publish_of(1, 2));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_RECEIVE_MAXIMUM_EXCEEDED);
}

TEST_CASE("v5 flow control: the client does not get send quota back for a PUBREC with No matching subscribers",
    "[v5][flow_control][decoder]") {
  EndpointPtr client = sender_out_of_quota(MQTT_CODEC_MODE_CLIENT, 2);

  decode_step(*client, hex("50 03 00 01 10"));

  REQUIRE(client->codec.send_quota == 0);
}

TEST_CASE("v5 flow control: the send quota does not grow above the Receive Maximum", "[v5][flow_control][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Bytes ack = GENERATE(hex("40 02 00 01"), hex("70 02 00 01"), hex("50 03 00 01 80"));
  EndpointPtr endpoint = told(mode, prop_u16(0x21, 2));
  encode_step(*endpoint, publish_of(1, 1));

  decode_step(*endpoint, ack);
  decode_step(*endpoint, ack);

  INFO("sender " << role(mode) << ", acknowledgement " << to_hex(ack));
  REQUIRE(endpoint->codec.send_quota == 2);
}

/**
 * RECEIVE MAXIMUM (DECODER)
 */

TEST_CASE("v5 flow control: the receiver rejects a QoS 1 or QoS 2 PUBLISH beyond the Receive Maximum it sent",
    "[v5][flow_control][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  int qos = GENERATE(1, 2);
  Factory at_limit = [mode] {
    EndpointPtr endpoint = announcing_receive_maximum(mode, 2);
    decode_step(*endpoint, publish_bytes(1, 1));
    decode_step(*endpoint, publish_bytes(2, 2));
    return endpoint;
  };

  Decoded result = decode_checked(at_limit, publish_bytes(qos, 3));

  INFO("receiver " << role(mode) << ", QoS " << qos);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_RECEIVE_MAXIMUM_EXCEEDED);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 flow control: the receiver accepts QoS 1 and QoS 2 PUBLISH packets up to the Receive Maximum it sent",
    "[v5][flow_control][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Factory receiver = [mode] { return announcing_receive_maximum(mode, 2); };

  Decoded result = decode_checked(receiver, publish_bytes(1, 1) + publish_bytes(2, 2));

  INFO("receiver " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.size() == 10);
  REQUIRE(result.events[4] == "publish_end dup=0 qos=1 retain=0 packet_identifier=1");
  REQUIRE(result.events[9] == "publish_end dup=0 qos=2 retain=0 packet_identifier=2");
}

TEST_CASE("v5 flow control: the receiver at its Receive Maximum still accepts QoS 0 PUBLISH and other packets",
    "[v5][flow_control][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Factory at_limit = [mode] { return full_receiver(mode); };
  Bytes ping = mode == MQTT_CODEC_MODE_SERVER ? hex("c0 00") : hex("d0 00");

  Decoded result = decode_checked(at_limit, packet(0x30, str("a") + props()) + hex("62 02 00 07") + ping);

  INFO("receiver " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a\"",
                               "publish_properties_begin length=0",
                               "payload=\"\"",
                               "publish_end dup=0 qos=0 retain=0 packet_identifier=0",
                               "pubrel_begin",
                               "pubrel_end packet_identifier=7 reason_code=0x00",
                               mode == MQTT_CODEC_MODE_SERVER ? "pingreq" : "pingresp" });
}

TEST_CASE("v5 flow control: the receiver accepts another PUBLISH after it sends a PUBACK, a PUBCOMP, or a PUBREC "
          "with a Reason Code of 0x80 or more",
    "[v5][flow_control][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  mqtt_packet_type type;
  int code;
  std::tie(type, code) = GENERATE(table<mqtt_packet_type, int>({ { MQTT_PACKET_TYPE_PUBACK, 0x00 },
      { MQTT_PACKET_TYPE_PUBACK, 0x80 },
      { MQTT_PACKET_TYPE_PUBACK, 0x99 },
      { MQTT_PACKET_TYPE_PUBREC, 0x80 },
      { MQTT_PACKET_TYPE_PUBREC, 0x97 },
      { MQTT_PACKET_TYPE_PUBCOMP, 0x00 },
      { MQTT_PACKET_TYPE_PUBCOMP, 0x92 } }));
  Factory released = [mode, type, code] {
    EndpointPtr endpoint = full_receiver(mode);
    encode_step(*endpoint, ack_of(type, 1, static_cast<mqtt_byte>(code)));
    return endpoint;
  };

  Decoded result = decode_checked(released, publish_bytes(1, 2));

  INFO("receiver " << role(mode) << ", packet type " << type << ", reason code " << code);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == "publish_end dup=0 qos=1 retain=0 packet_identifier=2");
}

TEST_CASE("v5 flow control: the receiver still rejects a PUBLISH beyond its Receive Maximum after it sends a PUBREC "
          "below 0x80 or a PUBREL",
    "[v5][flow_control][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  mqtt_packet_type type;
  int code;
  std::tie(type, code) = GENERATE(table<mqtt_packet_type, int>(
      { { MQTT_PACKET_TYPE_PUBREC, 0x00 }, { MQTT_PACKET_TYPE_PUBREL, 0x00 }, { MQTT_PACKET_TYPE_PUBREL, 0x92 } }));
  Factory still_full = [mode, type, code] {
    EndpointPtr endpoint = full_receiver(mode);
    encode_step(*endpoint, ack_of(type, 1, static_cast<mqtt_byte>(code)));
    return endpoint;
  };

  Decoded result = decode_checked(still_full, publish_bytes(1, 2));

  INFO("receiver " << role(mode) << ", packet type " << type << ", reason code " << code);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_RECEIVE_MAXIMUM_EXCEEDED);
  REQUIRE(result.consumed == 0);
}

TEST_CASE("v5 flow control: a QoS 2 PUBLISH counts against the Receive Maximum until the receiver sends the PUBCOMP",
    "[v5][flow_control][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  bool completed;
  mqtt_result expected;
  int reason_code;
  std::tie(completed, expected, reason_code) = GENERATE(table<bool, mqtt_result, int>(
      { { false, MQTT_RESULT_ERROR, MQTT_REASON_CODE_RECEIVE_MAXIMUM_EXCEEDED }, { true, MQTT_RESULT_DONE, 0 } }));
  Factory after_exchange = [mode, completed] {
    EndpointPtr endpoint = announcing_receive_maximum(mode, 1);
    decode_step(*endpoint, publish_bytes(2, 1));
    encode_step(*endpoint, ack_of(MQTT_PACKET_TYPE_PUBREC, 1));
    decode_step(*endpoint, hex("62 02 00 01"));
    if (completed) {
      encode_step(*endpoint, ack_of(MQTT_PACKET_TYPE_PUBCOMP, 1));
    }
    return endpoint;
  };

  Decoded result = decode_checked(after_exchange, publish_bytes(2, 2));

  INFO("receiver " << role(mode) << ", PUBCOMP sent " << completed);
  REQUIRE(result.result == expected);
  REQUIRE(result.reason_code == reason_code);
}

TEST_CASE("v5 flow control: a client and a server complete a QoS 2 exchange with Receive Maximum 1",
    "[v5][flow_control][encoder][decoder]") {
  mqtt_properties limited{};
  limited.present = MQTT_PROPERTY(0x21);
  limited.receive_maximum = 1;
  mqtt_connect_message connect = connect_message(5);
  connect.properties = &limited;
  mqtt_connack_message connack = connack_message();
  connack.properties = &limited;
  Pair pair = connected_pair(connect, connack);
  REQUIRE(pair.client->codec.send_quota == 1);
  REQUIRE(pair.server->codec.send_quota == 1);

  mqtt_publish_message publish = publish_message(2, 7);
  publish.payload = payload_of("m");
  Decoded published = send(*pair.client, *pair.server, message_of(publish));
  REQUIRE(published.result == MQTT_RESULT_DONE);
  REQUIRE(published.events == Events{ "publish_begin",
                                  "topic_name=\"a\"",
                                  "publish_properties_begin length=0",
                                  "payload=\"m\"",
                                  "publish_end dup=0 qos=2 retain=0 packet_identifier=7" });
  REQUIRE(pair.client->codec.send_quota == 0);

  Decoded received = send(*pair.server, *pair.client, ack_of(MQTT_PACKET_TYPE_PUBREC, 7));
  REQUIRE(received.events == Events{ "pubrec_begin", "pubrec_end packet_identifier=7 reason_code=0x00" });
  REQUIRE(pair.client->codec.send_quota == 0);

  Decoded released = send(*pair.client, *pair.server, ack_of(MQTT_PACKET_TYPE_PUBREL, 7));
  REQUIRE(released.events == Events{ "pubrel_begin", "pubrel_end packet_identifier=7 reason_code=0x00" });
  REQUIRE(pair.client->codec.send_quota == 0);

  Decoded completed = send(*pair.server, *pair.client, ack_of(MQTT_PACKET_TYPE_PUBCOMP, 7));
  REQUIRE(completed.events == Events{ "pubcomp_begin", "pubcomp_end packet_identifier=7 reason_code=0x00" });
  REQUIRE(pair.client->codec.send_quota == 1);

  Decoded next = send(*pair.client, *pair.server, publish_of(2, 8));
  REQUIRE(next.result == MQTT_RESULT_DONE);
  REQUIRE(next.events.back() == "publish_end dup=0 qos=2 retain=0 packet_identifier=8");
  REQUIRE(pair.client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
  REQUIRE(pair.server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

/**
 * DELIVERY PROTOCOL PACKET CONTENTS
 */

TEST_CASE("v5 QoS 0 delivery: the sender writes DUP 0 and cannot write DUP 1 [MQTT-4.3.1-1]",
    "[v5][flow_control][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  EndpointPtr endpoint = told(mode, {});
  mqtt_publish_message duplicate = publish_message(0, 0);
  duplicate.dup = 1;

  Encoded sent = encode(*endpoint, publish_of(0, 0));
  Encoded refused = encode(*endpoint, message_of(duplicate));

  INFO("sender " << role(mode));
  REQUIRE(sent.result == MQTT_RESULT_DONE);
  REQUIRE(sent.bytes == hex("30 04 00 01 61 00"));
  REQUIRE(refused.result == MQTT_RESULT_ERROR);
  REQUIRE(refused.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 QoS 1 and QoS 2 delivery: the sender writes the Packet Identifier, the QoS, and DUP 0 on the first "
          "send [MQTT-4.3.2-2] [MQTT-4.3.3-2]",
    "[v5][flow_control][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  unsigned qos = GENERATE(1u, 2u);
  EndpointPtr endpoint = told(mode, {});

  Encoded encoded = encode(*endpoint, publish_of(qos, 0x0A0B));

  INFO("sender " << role(mode) << ", QoS " << qos);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(static_cast<uint8_t>(0x30 | (qos << 1)), str("a") + hex("0a 0b") + props()));
}

TEST_CASE("v5 QoS 1 and QoS 2 delivery: the sender writes DUP 1 on a redelivery [MQTT-3.3.1-1]",
    "[v5][flow_control][encoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  unsigned qos = GENERATE(1u, 2u);
  mqtt_publish_message message = publish_message(qos, 5);
  message.dup = 1;
  EndpointPtr endpoint = told(mode, {});

  Encoded encoded = encode(*endpoint, message_of(message));

  INFO("sender " << role(mode) << ", QoS " << qos);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(static_cast<uint8_t>(0x38 | (qos << 1)), str("a") + u16(5) + props()));
}

TEST_CASE("v5 QoS 1 delivery: after it sends the PUBACK, the receiver accepts a PUBLISH with the same Packet "
          "Identifier as a new message [MQTT-4.3.2-5]",
    "[v5][flow_control][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  int dup = GENERATE(0, 1);
  Factory acknowledged = [mode] {
    EndpointPtr endpoint = full_receiver(mode);
    encode_step(*endpoint, ack_of(MQTT_PACKET_TYPE_PUBACK, 1));
    return endpoint;
  };

  Decoded result = decode_checked(acknowledged, publish_bytes(1, 1, dup));

  INFO("receiver " << role(mode) << ", DUP " << dup);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"a\"",
                               "publish_properties_begin length=0",
                               "payload=\"\"",
                               "publish_end dup=" + std::to_string(dup) + " qos=1 retain=0 packet_identifier=1" });
}

TEST_CASE("v5 QoS 2 delivery: after it sends a PUBREC with a Reason Code of 0x80 or more, the receiver accepts a "
          "PUBLISH with the same Packet Identifier as a new message [MQTT-4.3.3-9]",
    "[v5][flow_control][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Factory refused = [mode] {
    EndpointPtr endpoint = announcing_receive_maximum(mode, 1);
    decode_step(*endpoint, publish_bytes(2, 1));
    encode_step(*endpoint, ack_of(MQTT_PACKET_TYPE_PUBREC, 1, 0x80));
    return endpoint;
  };

  Decoded result = decode_checked(refused, publish_bytes(2, 1));

  INFO("receiver " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == "publish_end dup=0 qos=2 retain=0 packet_identifier=1");
}

TEST_CASE("v5 QoS 2 delivery: after it sends the PUBCOMP, the receiver accepts a PUBLISH with the same Packet "
          "Identifier as a new message [MQTT-4.3.3-12]",
    "[v5][flow_control][decoder]") {
  mqtt_codec_mode mode = GENERATE(MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT);
  Factory completed = [mode] {
    EndpointPtr endpoint = announcing_receive_maximum(mode, 1);
    decode_step(*endpoint, publish_bytes(2, 1));
    encode_step(*endpoint, ack_of(MQTT_PACKET_TYPE_PUBREC, 1));
    decode_step(*endpoint, hex("62 02 00 01"));
    encode_step(*endpoint, ack_of(MQTT_PACKET_TYPE_PUBCOMP, 1));
    return endpoint;
  };

  Decoded result = decode_checked(completed, publish_bytes(2, 1));

  INFO("receiver " << role(mode));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == "publish_end dup=0 qos=2 retain=0 packet_identifier=1");
}
