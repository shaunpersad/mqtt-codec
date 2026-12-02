#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

using Events = std::vector<std::string>;

namespace {

const Factory a_new_server = [] { return new_server(); };

const std::string MINIMAL_END = "connect_end protocol_version=5 clean_start=1 will=0 will_qos=0 will_retain=0 "
                                "username=0 password=0 keep_alive=60";

/* Every CONNECT property, in increasing order of identifier. */
const Bytes ALL_CONNECT_PROPERTIES = prop_u32(0x11, 30) + prop_str(0x15, "SCRAM") + prop_bin(0x16, raw("abc")) +
                                     prop_byte(0x17, 0) + prop_byte(0x19, 1) + prop_u16(0x21, 10) +
                                     prop_u16(0x22, 5) + prop_user("k", "v") + prop_u32(0x27, 1024);

/* Every Will property, in increasing order of identifier. */
const Bytes ALL_WILL_PROPERTIES = prop_byte(0x01, 1) + prop_u32(0x02, 100) + prop_str(0x03, "text/plain") +
                                  prop_str(0x08, "reply/to") + prop_bin(0x09, raw("id")) + prop_u32(0x18, 5) +
                                  prop_user("a", "b");

/* User Name, Password, Will Retain, Will QoS 1, Will Flag, and Clean Start. */
const uint8_t ALL_FLAGS = 0xEE;

const Bytes FULL_CONNECT = connect_v5(props(ALL_CONNECT_PROPERTIES),
    ALL_FLAGS,
    str("client") + props(ALL_WILL_PROPERTIES) + str("will/topic") + bin(raw("bye")) + str("user") +
        bin(raw("pass")));

/* A CONNECT up to the end of the Connect Flags, for tests that change what follows. */
Bytes connect_head(uint8_t flags) {
  return str("MQTT") + u8(5) + u8(flags);
}

} // namespace

/**
 * DECODER
 */

TEST_CASE("v5 CONNECT: the server decodes a minimal CONNECT [MQTT-3.1.3-3]", "[v5][connect][decoder]") {
  Bytes bytes = hex("10 13 00 04 4d 51 54 54 05 02 00 3c 00 00 06 63 6c 69 65 6e 74");

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == 21);
  REQUIRE(result.events ==
          Events{ "connect_begin", "connect_properties_begin length=0", "client_identifier=\"client\"", MINIMAL_END });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 CONNECT: the server sets the protocol version from the CONNECT", "[v5][connect][decoder]") {
  EndpointPtr server = new_server();

  decode(*server, connect_v5());

  REQUIRE(server->codec.protocol_version == 5);
}

TEST_CASE("v5 CONNECT: the server decodes every field in order [MQTT-3.1.3-1] [MQTT-3.1.2-9] [MQTT-3.1.2-17] "
          "[MQTT-3.1.2-19]",
    "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, FULL_CONNECT);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=" + std::to_string(ALL_CONNECT_PROPERTIES.size()),
                               "property session_expiry_interval=30",
                               "property authentication_method=\"SCRAM\"",
                               "property authentication_data=\"abc\"",
                               "property request_problem_information=0",
                               "property request_response_information=1",
                               "property receive_maximum=10",
                               "property topic_alias_maximum=5",
                               "property user_property=\"k\"=\"v\"",
                               "property maximum_packet_size=1024",
                               "client_identifier=\"client\"",
                               "will_properties_begin length=" + std::to_string(ALL_WILL_PROPERTIES.size()),
                               "property payload_format_indicator=1",
                               "property message_expiry_interval=100",
                               "property content_type=\"text/plain\"",
                               "property response_topic=\"reply/to\"",
                               "property correlation_data=\"id\"",
                               "property will_delay_interval=5",
                               "property user_property=\"a\"=\"b\"",
                               "will_topic=\"will/topic\"",
                               "will_payload=\"bye\"",
                               "username=\"user\"",
                               "password=\"pass\"",
                               "connect_end protocol_version=5 clean_start=1 will=1 will_qos=1 will_retain=1 "
                               "username=1 password=1 keep_alive=60" });
}

TEST_CASE("v5 CONNECT: the server decodes the Keep Alive as a big-endian Two Byte Integer", "[v5][connect][decoder]") {
  Bytes bytes = packet(0x10, connect_head(0x02) + u16(0x1234) + props() + str("c"));

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == "connect_end protocol_version=5 clean_start=1 will=0 will_qos=0 will_retain=0 "
                                  "username=0 password=0 keep_alive=4660");
}

TEST_CASE("v5 CONNECT: the server decodes Clean Start 0", "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x00));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == "connect_end protocol_version=5 clean_start=0 will=0 will_qos=0 will_retain=0 "
                                  "username=0 password=0 keep_alive=60");
}

TEST_CASE("v5 CONNECT: the server accepts a zero-length Client Identifier [MQTT-3.1.3-6]", "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x02, str("")));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events ==
          Events{ "connect_begin", "connect_properties_begin length=0", "client_identifier=\"\"", MINIMAL_END });
}

TEST_CASE("v5 CONNECT: the server accepts a 23-byte alphanumeric Client Identifier [MQTT-3.1.3-5]",
    "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x02, str("abcdefghijKLMNOPQRST012")));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events[2] == "client_identifier=\"abcdefghijKLMNOPQRST012\"");
}

TEST_CASE("v5 CONNECT: the server accepts a Password without a User Name", "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x42, str("c") + bin(raw("secret"))));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=0",
                               "client_identifier=\"c\"",
                               "password=\"secret\"",
                               "connect_end protocol_version=5 clean_start=1 will=0 will_qos=0 will_retain=0 "
                               "username=0 password=1 keep_alive=60" });
}

TEST_CASE("v5 CONNECT: the server reports a zero-length User Name and Password", "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0xC2, str("c") + str("") + bin({})));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=0",
                               "client_identifier=\"c\"",
                               "username=\"\"",
                               "password=\"\"",
                               "connect_end protocol_version=5 clean_start=1 will=0 will_qos=0 will_retain=0 "
                               "username=1 password=1 keep_alive=60" });
}

TEST_CASE("v5 CONNECT: the server decodes a Will with QoS 2 and a binary payload [MQTT-3.1.2-12]",
    "[v5][connect][decoder]") {
  Bytes payload = str("c") + props() + str("w") + bin(hex("00 ff 01"));

  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x16, payload));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=0",
                               "client_identifier=\"c\"",
                               "will_properties_begin length=0",
                               "will_topic=\"w\"",
                               "will_payload=\"\\x00\\xff\\x01\"",
                               "connect_end protocol_version=5 clean_start=1 will=1 will_qos=2 will_retain=0 "
                               "username=0 password=0 keep_alive=60" });
}

TEST_CASE("v5 CONNECT: the server keeps a byte order mark in a string [MQTT-1.5.4-3]", "[v5][connect][decoder]") {
  Bytes client_identifier = u16(4) + hex("ef bb bf") + raw("c");

  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x02, client_identifier));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events[2] == "client_identifier=\"\\xef\\xbb\\xbfc\"");
}

TEST_CASE("v5 CONNECT: the server rejects a packet other than CONNECT as the first packet [MQTT-3.1.0-1]",
    "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, hex("c0 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNECT: the server rejects a second CONNECT [MQTT-3.1.0-2]", "[v5][connect][decoder]") {
  Factory after_connect = [] { return server_after(connect_v5()); };

  Decoded result = decode_checked(after_connect, connect_v5());

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
}

TEST_CASE("v5 CONNECT: the server rejects a second CONNECT after the connection is up [MQTT-3.1.0-2]",
    "[v5][connect][decoder]") {
  Factory connected = [] { return connected_server(5); };

  Decoded result = decode_checked(connected, connect_v5());

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the client rejects a CONNECT from the server", "[v5][connect][decoder]") {
  Factory client = [] { return client_after(connect_message(5)); };

  Decoded result = decode_checked(client, connect_v5());

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
}

TEST_CASE("v5 CONNECT: the server rejects set fixed header flags [MQTT-2.1.3-1]", "[v5][connect][decoder]") {
  uint8_t first_byte = GENERATE(0x11, 0x12, 0x14, 0x18, 0x1F);
  Bytes bytes = connect_v5();
  bytes[0] = first_byte;

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
}

TEST_CASE("v5 CONNECT: the server rejects a Protocol Name other than MQTT [MQTT-3.1.2-1]", "[v5][connect][decoder]") {
  Bytes name = GENERATE(str("MQTX"), str("mqtt"), str("MQT"), str("MQTTT"), str("MQIsdp"), str(""));
  Bytes bytes = packet(0x10, name + u8(5) + u8(0x02) + u16(60) + props() + str("c"));

  Decoded result = decode_checked(a_new_server, bytes);

  INFO("protocol name " << to_hex(name));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION);
  REQUIRE(result.events == Events{ "connect_begin" });
}

TEST_CASE("v5 CONNECT: the server rejects a Protocol Name without its length prefix", "[v5][connect][decoder]") {
  Bytes bytes = packet(0x10, raw("MQTT") + u8(5) + u8(0x02) + u16(60) + props() + str("c"));

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION);
  REQUIRE(result.consumed == 2);
}

TEST_CASE("v5 CONNECT: the server rejects an unsupported Protocol Version [MQTT-3.1.2-2]", "[v5][connect][decoder]") {
  uint8_t version = GENERATE(0, 1, 2, 3, 6, 0x85, 0xFF);
  Bytes bytes = packet(0x10, str("MQTT") + u8(version) + u8(0x02) + u16(60) + props() + str("c"));

  Decoded result = decode_checked(a_new_server, bytes);

  INFO("protocol version " << int(version));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION);
  REQUIRE(result.consumed == 8);
  REQUIRE(result.events == Events{ "connect_begin" });
}

TEST_CASE("v5 CONNECT: the server rejects a set reserved flag and closes the connection [MQTT-3.1.2-3] "
          "[MQTT-3.1.4-1] [MQTT-3.1.4-2]",
    "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x03));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 9);
  REQUIRE(result.events == Events{ "connect_begin" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 CONNECT: the server rejects Will QoS 3", "[v5][connect][decoder]") {
  Bytes payload = str("c") + props() + str("w") + bin(raw("x"));

  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x1E, payload));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 9);
}

TEST_CASE("v5 CONNECT: the server rejects a Will QoS without the Will Flag [MQTT-3.1.2-11]", "[v5][connect][decoder]") {
  uint8_t flags = GENERATE(0x0A, 0x12);

  Decoded result = decode_checked(a_new_server, connect_v5(props(), flags));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 9);
}

TEST_CASE("v5 CONNECT: the server rejects Will Retain without the Will Flag [MQTT-3.1.2-13]",
    "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x22));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 9);
}

TEST_CASE("v5 CONNECT: the server rejects a Will Flag without the Will fields [MQTT-3.1.2-9]",
    "[v5][connect][decoder]") {
  Bytes payload = GENERATE(str("c"), str("c") + props(), str("c") + props() + str("w"));

  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x06, payload));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the server rejects a User Name Flag without a User Name [MQTT-3.1.2-17]",
    "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x82, str("c")));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events ==
          Events{ "connect_begin", "connect_properties_begin length=0", "client_identifier=\"c\"" });
}

TEST_CASE("v5 CONNECT: the server rejects a User Name without the User Name Flag [MQTT-3.1.2-16]",
    "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x02, str("c") + str("user")));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the server rejects a Password Flag without a Password [MQTT-3.1.2-19]",
    "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0xC2, str("c") + str("user")));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the server rejects a Password without the Password Flag [MQTT-3.1.2-18]",
    "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x82, str("c") + str("user") + bin(raw("p"))));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the server rejects a CONNECT with no Client Identifier [MQTT-3.1.3-3]",
    "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, packet(0x10, connect_head(0x02) + u16(60) + props()));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the server rejects a CONNECT with no Property Length", "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, packet(0x10, connect_head(0x02) + u16(60)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the server rejects ill-formed UTF-8 in the Client Identifier [MQTT-3.1.3-4] [MQTT-1.5.4-1] "
          "[MQTT-1.5.4-2]",
    "[v5][connect][decoder]") {
  Bytes client_identifier = GENERATE(hex("00 01 ff"),
      hex("00 01 80"),
      hex("00 02 c3 28"),
      hex("00 03 ed a0 80"),
      hex("00 01 00"),
      hex("00 02 c0 80"),
      hex("00 01 c3"));

  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x02, client_identifier));

  INFO("client identifier " << to_hex(client_identifier));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin", "connect_properties_begin length=0" });
}

TEST_CASE("v5 CONNECT: the server rejects ill-formed UTF-8 in the User Name [MQTT-3.1.3-12]",
    "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x82, str("c") + hex("00 02 e2 82")));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the server rejects ill-formed UTF-8 in the Will Topic [MQTT-3.1.3-11]",
    "[v5][connect][decoder]") {
  Bytes payload = str("c") + props() + hex("00 01 fe") + bin(raw("x"));

  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x06, payload));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the server rejects a wildcard in the Will Topic [MQTT-3.3.2-2] [MQTT-4.7.0-1]",
    "[v5][connect][decoder]") {
  std::string topic = GENERATE("a/+", "#", "a/#", "+");
  Bytes payload = str("c") + props() + str(topic) + bin(raw("x"));

  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x06, payload));

  INFO("will topic " << topic);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the server rejects an empty Will Topic [MQTT-4.7.3-1]", "[v5][connect][decoder]") {
  Bytes payload = str("c") + props() + str("") + bin(raw("x"));

  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x06, payload));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the server rejects a CONNECT property repeated", "[v5][connect][decoder]") {
  Bytes property = GENERATE(prop_u32(0x11, 1),
      prop_str(0x15, "m"),
      prop_byte(0x17, 1),
      prop_byte(0x19, 1),
      prop_u16(0x21, 1),
      prop_u16(0x22, 1),
      prop_u32(0x27, 100));

  Decoded result = decode_checked(a_new_server, connect_v5(props(property + property)));

  INFO("property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the server rejects Authentication Data repeated", "[v5][connect][decoder]") {
  Bytes properties = prop_str(0x15, "m") + prop_bin(0x16, raw("a")) + prop_bin(0x16, raw("b"));

  Decoded result = decode_checked(a_new_server, connect_v5(props(properties)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the server accepts User Properties repeated, in order", "[v5][connect][decoder]") {
  Bytes properties = prop_user("a", "1") + prop_user("a", "2") + prop_user("b", "3");

  Decoded result = decode_checked(a_new_server, connect_v5(props(properties)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=" + std::to_string(properties.size()),
                               "property user_property=\"a\"=\"1\"",
                               "property user_property=\"a\"=\"2\"",
                               "property user_property=\"b\"=\"3\"",
                               "client_identifier=\"client\"",
                               MINIMAL_END });
}

TEST_CASE("v5 CONNECT: the server rejects a Receive Maximum of 0", "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v5(props(prop_u16(0x21, 0))));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the server rejects a Maximum Packet Size of 0", "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v5(props(prop_u32(0x27, 0))));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the server rejects a Request Problem Information or Request Response Information other than "
          "0 or 1",
    "[v5][connect][decoder]") {
  Bytes property = GENERATE(prop_byte(0x17, 2), prop_byte(0x17, 0xFF), prop_byte(0x19, 2), prop_byte(0x19, 0x80));

  Decoded result = decode_checked(a_new_server, connect_v5(props(property)));

  INFO("property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the server rejects Authentication Data without an Authentication Method",
    "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v5(props(prop_bin(0x16, raw("data")))));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the server rejects a property that CONNECT does not allow", "[v5][connect][decoder]") {
  Bytes property = GENERATE(prop_byte(0x01, 0),
      prop_u32(0x02, 1),
      prop_str(0x03, "t"),
      prop_str(0x08, "t"),
      prop_bin(0x09, raw("c")),
      prop_vbi(0x0B, 1),
      prop_str(0x12, "id"),
      prop_u16(0x13, 1),
      prop_u32(0x18, 1),
      prop_str(0x1A, "r"),
      prop_str(0x1C, "s"),
      prop_str(0x1F, "r"),
      prop_u16(0x23, 1),
      prop_byte(0x24, 1),
      prop_byte(0x25, 1),
      prop_byte(0x28, 1),
      prop_byte(0x29, 1),
      prop_byte(0x2A, 1));

  Decoded result = decode_checked(a_new_server, connect_v5(props(property)));

  INFO("property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin", "connect_properties_begin length=" +
                                                        std::to_string(property.size()) });
}

TEST_CASE("v5 CONNECT: the server rejects an unknown property identifier", "[v5][connect][decoder]") {
  Bytes property = GENERATE(hex("00 00"), hex("04 00"), hex("10 00"), hex("2b 00"), hex("7f 00"), hex("80 01 00"));

  Decoded result = decode_checked(a_new_server, connect_v5(props(property)));

  INFO("property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the server rejects a Will property that a Will does not allow", "[v5][connect][decoder]") {
  Bytes property = GENERATE(prop_u32(0x11, 1),
      prop_str(0x15, "m"),
      prop_byte(0x17, 1),
      prop_byte(0x19, 1),
      prop_u16(0x21, 1),
      prop_u16(0x22, 1),
      prop_u16(0x23, 1),
      prop_vbi(0x0B, 1),
      prop_u32(0x27, 100));
  Bytes payload = str("c") + props(property) + str("w") + bin(raw("x"));

  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x06, payload));

  INFO("will property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the server rejects a Will property repeated", "[v5][connect][decoder]") {
  Bytes property = GENERATE(prop_byte(0x01, 1),
      prop_u32(0x02, 1),
      prop_str(0x03, "t"),
      prop_str(0x08, "t"),
      prop_bin(0x09, raw("c")),
      prop_u32(0x18, 1));
  Bytes payload = str("c") + props(property + property) + str("w") + bin(raw("x"));

  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x06, payload));

  INFO("will property " << to_hex(property));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the server rejects a Payload Format Indicator other than 0 or 1", "[v5][connect][decoder]") {
  Bytes payload = str("c") + props(prop_byte(0x01, 2)) + str("w") + bin(raw("x"));

  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x06, payload));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the server rejects a wildcard in the Response Topic [MQTT-3.3.2-14]", "[v5][connect][decoder]") {
  Bytes payload = str("c") + props(prop_str(0x08, "reply/#")) + str("w") + bin(raw("x"));

  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x06, payload));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the server rejects a Property Length longer than the packet", "[v5][connect][decoder]") {
  Bytes bytes = packet(0x10, connect_head(0x02) + u16(60) + vbi(20) + prop_u32(0x11, 1));

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the server rejects a Property Length that ends inside a property", "[v5][connect][decoder]") {
  Bytes bytes = packet(0x10, connect_head(0x02) + u16(60) + vbi(3) + prop_u32(0x11, 1) + str("c"));

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the server rejects a Remaining Length shorter than the fields", "[v5][connect][decoder]") {
  Bytes bytes = connect_v5();
  bytes[1] = static_cast<uint8_t>(bytes[1] - 1);
  bytes.pop_back();

  Decoded result = decode_checked(a_new_server, bytes + hex("c0 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the server rejects a Remaining Length longer than the fields", "[v5][connect][decoder]") {
  Bytes bytes = packet(0x10, str("MQTT") + u8(5) + u8(0x02) + u16(60) + props() + str("c") + hex("00"));

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events ==
          Events{ "connect_begin", "connect_properties_begin length=0", "client_identifier=\"c\"" });
}

TEST_CASE("v5 CONNECT: the server rejects a CONNECT larger than its maximum packet size", "[v5][connect][decoder]") {
  Factory small_server = [] { return new_server([](mqtt_codec_settings &s) { s.maximum_packet_size = 20; }); };

  Decoded result = decode_checked(small_server, connect_v5());

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(result.consumed == 1);
  REQUIRE(result.events.empty());
}

TEST_CASE("v5 CONNECT: the server accepts a CONNECT equal to its maximum packet size", "[v5][connect][decoder]") {
  Factory small_server = [] { return new_server([](mqtt_codec_settings &s) { s.maximum_packet_size = 21; }); };

  Decoded result = decode_checked(small_server, connect_v5());

  REQUIRE(result.result == MQTT_RESULT_DONE);
}

TEST_CASE("v5 CONNECT: the server accepts packets that follow the CONNECT before it sends CONNACK",
    "[v5][connect][decoder]") {
  Decoded result = decode_checked(a_new_server, connect_v5() + hex("c0 00"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == "pingreq");
}

TEST_CASE("v5 CONNECT: the server rejects a packet other than AUTH or DISCONNECT after a CONNECT with an "
          "Authentication Method [MQTT-3.1.2-30]",
    "[v5][connect][decoder]") {
  Factory enhanced = [] { return server_after(connect_v5(props(prop_str(0x15, "SCRAM")))); };

  Decoded result = decode_checked(enhanced, hex("c0 00"));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

/**
 * ENCODER
 */

TEST_CASE("v5 CONNECT: the client encodes a minimal CONNECT", "[v5][connect][encoder]") {
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect_message(5)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("10 13 00 04 4d 51 54 54 05 02 00 3c 00 00 06 63 6c 69 65 6e 74"));
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
  REQUIRE(client->codec.protocol_version == 5);
}

TEST_CASE("v5 CONNECT: the client encodes every field in order [MQTT-3.1.3-1] [MQTT-2.2.2-1]",
    "[v5][connect][encoder]") {
  const mqtt_user_property connect_user[] = { { utf8("k"), utf8("v") } };
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x11) | MQTT_PROPERTY(0x15) | MQTT_PROPERTY(0x16) | MQTT_PROPERTY(0x17) |
                       MQTT_PROPERTY(0x19) | MQTT_PROPERTY(0x21) | MQTT_PROPERTY(0x22) | MQTT_PROPERTY(0x27);
  properties.session_expiry_interval = 30;
  properties.authentication_method = utf8("SCRAM");
  properties.authentication_data = binary("abc");
  properties.request_problem_information = 0;
  properties.request_response_information = 1;
  properties.receive_maximum = 10;
  properties.topic_alias_maximum = 5;
  properties.user_properties = connect_user;
  properties.user_properties_count = 1;
  properties.maximum_packet_size = 1024;

  const mqtt_user_property will_user[] = { { utf8("a"), utf8("b") } };
  mqtt_properties will_properties{};
  will_properties.present = MQTT_PROPERTY(0x01) | MQTT_PROPERTY(0x02) | MQTT_PROPERTY(0x03) | MQTT_PROPERTY(0x08) |
                            MQTT_PROPERTY(0x09) | MQTT_PROPERTY(0x18);
  will_properties.payload_format_indicator = 1;
  will_properties.message_expiry_interval = 100;
  will_properties.content_type = utf8("text/plain");
  will_properties.response_topic = utf8("reply/to");
  will_properties.correlation_data = binary("id");
  will_properties.will_delay_interval = 5;
  will_properties.user_properties = will_user;
  will_properties.user_properties_count = 1;

  mqtt_connect_message connect = connect_message(5);
  connect.properties = &properties;
  connect.will = 1;
  connect.will_qos = 1;
  connect.will_retain = 1;
  connect.will_properties = &will_properties;
  connect.will_topic = utf8("will/topic");
  connect.will_payload = binary("bye");
  connect.username_present = 1;
  connect.username = utf8("user");
  connect.password_present = 1;
  connect.password = binary("pass");
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == FULL_CONNECT);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 CONNECT: a server decodes what a client encodes", "[v5][connect][encoder][decoder]") {
  mqtt_connect_message connect = connect_message(5);
  connect.clean_start = 0;
  connect.keep_alive = 0;
  connect.username_present = 1;
  connect.username = utf8("u");
  EndpointPtr client = new_client();
  EndpointPtr server = new_server();

  Decoded result = send(*client, *server, message_of(connect));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=0",
                               "client_identifier=\"client\"",
                               "username=\"u\"",
                               "connect_end protocol_version=5 clean_start=0 will=0 will_qos=0 will_retain=0 "
                               "username=1 password=0 keep_alive=0" });
}

TEST_CASE("v5 CONNECT: the client asks for the size before it writes anything", "[v5][connect][encoder]") {
  EndpointPtr client = new_client();
  mqtt_message message = message_of(connect_message(5));
  mqtt_byte small[20];
  size_t length = 0;

  mqtt_result result = mqtt_codec_encode(&client->codec, &message, small, sizeof(small), &length);

  REQUIRE(result == MQTT_RESULT_BUFFER_TOO_SMALL);
  REQUIRE(length == 21);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
}

TEST_CASE("v5 CONNECT: the server cannot encode a CONNECT", "[v5][connect][encoder]") {
  EndpointPtr server = new_server();

  Encoded encoded = encode(*server, message_of(connect_message(5)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the client cannot encode a second CONNECT [MQTT-3.1.0-2]", "[v5][connect][encoder]") {
  EndpointPtr client = client_after(connect_message(5));

  Encoded encoded = encode(*client, message_of(connect_message(5)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

TEST_CASE("v5 CONNECT: the client cannot encode another packet before CONNECT [MQTT-3.1.0-1]",
    "[v5][connect][encoder]") {
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_PINGREQ));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
}

TEST_CASE("v5 CONNECT: the client cannot encode an unsupported protocol version", "[v5][connect][encoder]") {
  uint8_t version = GENERATE(0, 3, 6);
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect_message(version)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION);
}

TEST_CASE("v5 CONNECT: the client cannot encode Will QoS 3", "[v5][connect][encoder]") {
  mqtt_connect_message connect = connect_message(5);
  connect.will = 1;
  connect.will_qos = 3;
  connect.will_topic = utf8("w");
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the client cannot encode Will QoS or Will Retain without a Will [MQTT-3.1.2-11] "
          "[MQTT-3.1.2-13]",
    "[v5][connect][encoder]") {
  mqtt_connect_message connect = connect_message(5);
  int field = GENERATE(0, 1);
  if (field == 0) {
    connect.will_qos = 1;
  } else {
    connect.will_retain = 1;
  }
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the client cannot encode a Will Topic with a wildcard or no characters [MQTT-3.3.2-2]",
    "[v5][connect][encoder]") {
  const char *topic = GENERATE("a/+", "#", "");
  mqtt_connect_message connect = connect_message(5);
  connect.will = 1;
  connect.will_topic = utf8(topic);
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  INFO("will topic " << topic);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the client cannot encode ill-formed UTF-8 [MQTT-1.5.4-1] [MQTT-1.5.4-2]",
    "[v5][connect][encoder]") {
  static const Bytes bad = hex("63 00 64");
  static const Bytes surrogate = hex("ed a0 80");
  const Bytes &text = GENERATE(std::cref(bad), std::cref(surrogate));
  mqtt_connect_message connect = connect_message(5);
  connect.client_identifier = mqtt_utf8_string{ static_cast<mqtt_int2>(text.size()), text.data() };
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the client cannot encode a property that CONNECT does not allow", "[v5][connect][encoder]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x23);
  properties.topic_alias = 1;
  mqtt_connect_message connect = connect_message(5);
  connect.properties = &properties;
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 CONNECT: the client cannot encode a Receive Maximum or Maximum Packet Size of 0",
    "[v5][connect][encoder]") {
  mqtt_properties properties{};
  properties.present = GENERATE(MQTT_PROPERTY(0x21), MQTT_PROPERTY(0x27));
  mqtt_connect_message connect = connect_message(5);
  connect.properties = &properties;
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the client cannot encode Authentication Data without an Authentication Method",
    "[v5][connect][encoder]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x16);
  properties.authentication_data = binary("x");
  mqtt_connect_message connect = connect_message(5);
  connect.properties = &properties;
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the client cannot encode a packet other than AUTH or DISCONNECT before CONNACK after a "
          "CONNECT with an Authentication Method [MQTT-3.1.2-30]",
    "[v5][connect][encoder]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x15);
  properties.authentication_method = utf8("SCRAM");
  mqtt_connect_message connect = connect_message(5);
  connect.properties = &properties;
  EndpointPtr client = client_after(connect);

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_PINGREQ));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 CONNECT: the client can encode other packets before CONNACK without an Authentication Method",
    "[v5][connect][encoder]") {
  EndpointPtr client = client_after(connect_message(5));

  Encoded encoded = encode(*client, message_of(MQTT_PACKET_TYPE_PINGREQ));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("c0 00"));
}
