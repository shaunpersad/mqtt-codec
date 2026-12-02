// One test for each bug found in the first version of the codec, before the rewrite. Each name starts with
// "regression:" and says what the old code did wrong. The spec tests cover the same rules in more depth.

#include "../_support/harness.h"

#include <catch_amalgamated.hpp>

using Events = std::vector<std::string>;

namespace {

const Factory a_new_server = [] {
  return new_server();
};
const Factory a_v5_server = [] {
  return connected_server(5);
};
const Factory a_v311_server = [] {
  return connected_server(4);
};
const Factory a_v5_client = [] {
  return connected_client(5);
};
const Factory a_v311_client = [] {
  return connected_client(4);
};

/* A QoS 1 PUBLISH to "t" with this Packet Identifier and payload "x". */
Bytes qos1_publish(uint8_t version, mqtt_int2 packet_identifier) {
  return packet(0x32, str("t") + u16(packet_identifier) + (version == 5 ? props() : Bytes{}) + raw("x"));
}

} // namespace

TEST_CASE("regression: the server accepts a Protocol Name with its 2-byte length prefix", "[regression]") {
  /* The CONNECT that mosquitto_pub -V mqttv311 -i client sends. */
  Bytes bytes = hex("10 12 00 04 4d 51 54 54 04 02 00 3c 00 06 63 6c 69 65 6e 74");

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("regression: the PUBLISH payload is the rest of the packet, and can be empty", "[regression]") {
  Bytes payload = GENERATE(Bytes{}, hex("00 05 68 65 6c 6c 6f"));

  Decoded result = decode_checked(a_v311_server, packet(0x30, str("t") + payload));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"t\"",
                               "payload=" + quote(std::string(payload.begin(), payload.end())),
                               "publish_end dup=0 qos=0 retain=0 packet_identifier=0" });
}

TEST_CASE("regression: DISCONNECT closes the connection, and the decoder ignores the bytes after it", "[regression]") {
  Decoded result = decode_checked(a_v311_server, hex("e0 00 c0 00"));

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == 2);
  REQUIRE(result.events == Events{ "disconnect_begin", "disconnect_end reason_code=0x00" });
}

TEST_CASE("regression: a v5 SUBACK with empty properties delivers its Reason Codes", "[regression]") {
  Decoded result = decode_checked(a_v5_client, packet(0x90, u16(1) + props() + hex("00 01")));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "suback_begin",
                               "suback_properties_begin length=0",
                               "reason_code=0x00",
                               "reason_code=0x01",
                               "suback_end packet_identifier=1" });
}

TEST_CASE("regression: a PUBACK releases a place in the Receive Maximum", "[regression]") {
  EndpointPtr server = connected_server(connect_v5(props(prop_u16(0x21, 1))), connack_message());
  Bytes puback = hex("40 02 00 01");

  Decoded first = decode(*server, qos1_publish(5, 1));
  Encoded acknowledged = encode(*server, message_of(MQTT_PACKET_TYPE_PUBACK, mqtt_ack_message{ 1, 0x00, nullptr }));
  Decoded second = decode(*server, qos1_publish(5, 2));

  REQUIRE(first.result == MQTT_RESULT_DONE);
  REQUIRE(acknowledged.bytes == puback);
  REQUIRE(second.result == MQTT_RESULT_DONE);
}

TEST_CASE("regression: the decoder does not apply a Receive Maximum to MQTT 3.1.1", "[regression]") {
  EndpointPtr server = connected_server(4);
  mqtt_result result = MQTT_RESULT_DONE;

  for (unsigned i = 1; i <= 70000 && result == MQTT_RESULT_DONE; i++) {
    result = decode(*server, qos1_publish(4, static_cast<mqtt_int2>(i % 65535 + 1))).result;
  }

  REQUIRE(result == MQTT_RESULT_DONE);
}

TEST_CASE("regression: the v5 Receive Maximum check holds at 65,535 unacknowledged PUBLISH packets", "[regression]") {
  EndpointPtr server = connected_server(5);
  mqtt_result result = MQTT_RESULT_DONE;
  for (unsigned i = 1; i <= 65535 && result == MQTT_RESULT_DONE; i++) {
    result = decode(*server, qos1_publish(5, static_cast<mqtt_int2>(i))).result;
  }

  Decoded over = decode(*server, qos1_publish(5, 1));

  REQUIRE(result == MQTT_RESULT_DONE);
  REQUIRE(over.result == MQTT_RESULT_ERROR);
  REQUIRE(over.reason_code == MQTT_REASON_CODE_RECEIVE_MAXIMUM_EXCEEDED);
}

TEST_CASE("regression: the CONNACK end callback runs for MQTT 3.1.1", "[regression]") {
  Factory client = [] {
    return client_after(connect_message(4));
  };

  Decoded result = decode_checked(client, hex("20 02 00 00"));

  REQUIRE(result.events == Events{ "connack_begin", "connack_end session_present=0 reason_code=0x00" });
}

TEST_CASE("regression: a CONNACK that refuses the connection does not connect the client", "[regression]") {
  Factory client = [] {
    return client_after(connect_message(5));
  };

  Decoded result = decode_checked(client, hex("20 03 00 87 00"));

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("regression: a v3.1.1 UNSUBACK runs the UNSUBACK end callback", "[regression]") {
  Decoded result = decode_checked(a_v311_client, hex("b0 02 00 01"));

  REQUIRE(result.events == Events{ "unsuback_begin", "unsuback_end packet_identifier=1" });
}

TEST_CASE(
    "regression: AUTH with Remaining Length 0 is a Protocol Error, because it has no Authentication Method", "[regression]") {
  Factory server = [] {
    return server_after(connect_v5(props(prop_str(0x15, "SCRAM"))));
  };

  Decoded result = decode_checked(server, hex("f0 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.events == Events{ "auth_begin" });
}

TEST_CASE("regression: a v5 PUBLISH with an empty Topic Name and a Topic Alias is valid", "[regression]") {
  Factory server = [] {
    mqtt_properties properties{};
    properties.present = MQTT_PROPERTY(MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM);
    properties.topic_alias_maximum = 10;
    mqtt_connack_message connack = connack_message();
    connack.properties = &properties;
    return connected_server(connect_v5(), connack);
  };

  Decoded result = decode_checked(server, packet(0x30, str("") + props(prop_u16(0x23, 10)) + raw("x")));

  REQUIRE(result.result == MQTT_RESULT_DONE);
}

TEST_CASE("regression: a Topic Alias above the Topic Alias Maximum is error 0x94", "[regression]") {
  Decoded result = decode_checked(a_v5_server, packet(0x30, str("t") + props(prop_u16(0x23, 1)) + raw("x")));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_TOPIC_ALIAS_INVALID);
}

TEST_CASE("regression: Packet Identifier 0 is a Protocol Error", "[regression]") {
  Decoded result = decode_checked(a_v311_server, hex("40 02 00 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("regression: DUP 1 on a QoS 0 PUBLISH is a Malformed Packet", "[regression]") {
  Decoded result = decode_checked(a_v311_server, packet(0x38, str("t")));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
}

TEST_CASE("regression: a property identifier of 64 or more is a Malformed Packet", "[regression]") {
  Bytes identifier = GENERATE(hex("40"), hex("7f"), hex("ff 7f"), hex("ff ff ff 7f"));

  Decoded result = decode_checked(a_v5_server, packet(0x30, str("t") + props(identifier + hex("00")) + raw("x")));

  INFO("identifier " << to_hex(identifier));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("regression: a property identifier longer than 4 bytes fails, and the codec stays stopped", "[regression]") {
  EndpointPtr server = connected_server(5);
  Bytes more = qos1_publish(5, 1);

  Decoded result = decode(*server, packet(0x30, str("t") + props(hex("ff ff ff ff 01")) + raw("x")));
  mqtt_result again = mqtt_codec_decode(&server->codec, more.data(), more.size());

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(again == MQTT_RESULT_ERROR);
}

TEST_CASE("regression: a Shared Subscription needs a valid ShareName and a Topic Filter", "[regression]") {
  std::string filter = GENERATE("$share/+/a", "$share/g");

  Decoded result = decode_checked(a_v5_server, packet(0x82, u16(1) + props() + str(filter) + u8(0)));

  INFO("filter " << filter);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("regression: a v3.1.1 CONNECT with a Password and no User Name is a Malformed Packet", "[regression]") {
  Decoded result = decode_checked(a_new_server, connect_v311(0x42, str("c") + bin(raw("p"))));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("regression: a v3.1.1 CONNECT with an empty Client Identifier and Clean Session 0 is refused", "[regression]") {
  Decoded result = decode_checked(a_new_server, connect_v311(0x00, str("")));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_CLIENT_IDENTIFIER_NOT_VALID);
}

TEST_CASE("regression: a client decodes packets with the Protocol Version of the CONNECT it sent", "[regression]") {
  Factory client = [] {
    return client_after(connect_message(5));
  };

  Decoded result = decode_checked(client, connack_v5(props(prop_u16(0x21, 10))));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connack_begin",
                               "connack_properties_begin length=3",
                               "property receive_maximum=10",
                               "connack_end session_present=0 reason_code=0x00" });
}
