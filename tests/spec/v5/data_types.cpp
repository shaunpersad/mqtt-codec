#include "../../_catch/catch.hpp"
#include "../../_support/harness.h"

using Events = std::vector<std::string>;

/**
 * The data types have no direct API, so these tests reach them through packet fields:
 * - Two Byte Integer: the CONNECT Keep Alive and the Topic Alias Maximum property.
 * - Four Byte Integer: the Session Expiry Interval and Message Expiry Interval properties.
 * - Variable Byte Integer: the Subscription Identifier property and the Property Length.
 * - UTF-8 Encoded String: the CONNECT Client Identifier, the PUBLISH Topic Name, and string properties.
 * - Binary Data: the CONNECT Password and the Correlation Data property.
 * - UTF-8 String Pair: the User Property.
 *
 * A decoder error is reported at the first byte where the input can no longer be well-formed.
 */

namespace {

const Factory a_new_server = [] { return new_server(); };
const Factory a_connected_server = [] { return connected_server(5); };
const Factory a_connected_client = [] { return connected_client(5); };
const Factory a_strict_server = [] {
  return new_server([](mqtt_codec_settings &s) { s.reject_utf8_control_characters = 1; });
};

const std::string MINIMAL_END = "connect_end protocol_version=5 clean_start=1 will=0 will_qos=0 will_retain=0 "
                                "username=0 password=0 keep_alive=60";
const std::string PUBLISH_END = "publish_end dup=0 qos=0 retain=0 packet_identifier=0";

/* In a CONNECT built by connect_v5(props(), flags, payload) with a 1-byte Remaining Length, the payload starts here. */
const size_t CONNECT_PAYLOAD_OFFSET = 13;
/* The first byte of the Client Identifier character data, after its 2-byte length. */
const size_t CLIENT_IDENTIFIER_OFFSET = CONNECT_PAYLOAD_OFFSET + 2;

/* A CONNECT whose Client Identifier has these raw bytes as its character data. */
Bytes connect_with_client_identifier(const Bytes &text) {
  return connect_v5(props(), 0x02, u16(static_cast<uint16_t>(text.size())) + text);
}

/* A QoS 0 PUBLISH with Topic Name "t", these properties, and payload "x". */
Bytes publish_with(const Bytes &properties) {
  return packet(0x30, str("t") + props(properties) + raw("x"));
}

std::string as_string(const Bytes &bytes) {
  return std::string(bytes.begin(), bytes.end());
}

mqtt_utf8_string view(const Bytes &bytes) {
  return mqtt_utf8_string{ static_cast<mqtt_int2>(bytes.size()), bytes.data() };
}

struct Ill {
  const char *what;
  Bytes text;
  size_t bad; /* The index of the first byte that makes the text ill-formed. */
};

/* Ill-formed UTF-8 that is not a surrogate and not U+0000. */
const std::vector<Ill> ILL_FORMED = {
  { "a lone continuation byte", hex("80"), 0 },
  { "a lone continuation byte 0xBF", hex("bf"), 0 },
  { "a continuation byte after ASCII", hex("61 80"), 1 },
  { "an overlong U+0000 in 2 bytes", hex("c0 80"), 0 },
  { "an overlong U+007F in 2 bytes", hex("c1 bf"), 0 },
  { "an overlong U+0000 in 3 bytes", hex("e0 80 80"), 1 },
  { "an overlong U+07FF in 3 bytes", hex("e0 9f bf"), 1 },
  { "an overlong U+0000 in 4 bytes", hex("f0 80 80 80"), 1 },
  { "an overlong U+FFFF in 4 bytes", hex("f0 8f bf bf"), 1 },
  { "a code point above U+10FFFF", hex("f4 90 80 80"), 1 },
  { "the lead byte 0xF5", hex("f5 80 80 80"), 0 },
  { "a 5-byte sequence", hex("f8 88 80 80 80"), 0 },
  { "a 6-byte sequence", hex("fc 84 80 80 80 80"), 0 },
  { "the byte 0xFE", hex("fe"), 0 },
  { "the byte 0xFF", hex("ff"), 0 },
  { "ASCII in place of the 2nd byte of 2", hex("c3 28"), 1 },
  { "ASCII in place of the 2nd byte of 3", hex("e2 28 a1"), 1 },
  { "ASCII in place of the 3rd byte of 3", hex("e2 82 28"), 2 },
  { "ASCII in place of the 2nd byte of 4", hex("f0 28 8c bc"), 1 },
  { "ASCII in place of the 3rd byte of 4", hex("f0 90 28 bc"), 2 },
  { "ASCII in place of the 4th byte of 4", hex("f0 90 8c 28"), 3 },
  { "a new lead byte inside a sequence", hex("e2 c3 a9"), 1 },
  { "a 2-byte sequence cut off by the end of the string", hex("c3"), 0 },
  { "a 3-byte sequence cut off by the end of the string", hex("e2 82"), 1 },
  { "a 4-byte sequence cut off by the end of the string", hex("f0 90 80"), 2 },
  { "a lead byte at the end of the string", hex("61 e2"), 1 },
  { "a cut-off sequence after a whole one", hex("c3 a9 c3"), 2 },
};

/* Encoded surrogates, U+D800 to U+DFFF. */
const std::vector<Ill> SURROGATES = {
  { "U+D800", hex("ed a0 80"), 1 },
  { "U+DBFF", hex("ed af bf"), 1 },
  { "U+DC00", hex("ed b0 80"), 1 },
  { "U+DFFF", hex("ed bf bf"), 1 },
  { "a surrogate pair in CESU-8 form", hex("ed a0 80 ed b0 80"), 1 },
  { "U+D800 after ASCII", hex("61 ed a0 80"), 2 },
};

/* Encoded U+0000. */
const std::vector<Ill> NULLS = {
  { "U+0000 alone", hex("00"), 0 },
  { "U+0000 between letters", hex("61 00 62"), 1 },
  { "U+0000 at the end", hex("61 62 00"), 2 },
};

/* Control characters and non-characters. A receiver MAY treat them as a Malformed Packet. */
const std::vector<Ill> DISALLOWED = {
  { "U+0001", hex("01"), 0 },
  { "U+0009 (tab)", hex("09"), 0 },
  { "U+001F", hex("1f"), 0 },
  { "U+007F", hex("61 7f"), 1 },
  { "U+0080", hex("c2 80"), 1 },
  { "U+009F", hex("c2 9f"), 1 },
  { "U+FDD0", hex("ef b7 90"), 2 },
  { "U+FDEF", hex("ef b7 af"), 2 },
  { "U+FFFE", hex("ef bf be"), 2 },
  { "U+FFFF", hex("ef bf bf"), 2 },
  { "U+1FFFE", hex("f0 9f bf be"), 3 },
  { "U+1FFFF", hex("f0 9f bf bf"), 3 },
  { "U+FFFFF", hex("f3 bf bf bf"), 3 },
  { "U+10FFFF", hex("f4 8f bf bf"), 3 },
};

struct Valid {
  const char *what;
  Bytes text;
};

/* Well-formed UTF-8 with no control characters or non-characters. */
const std::vector<Valid> WELL_FORMED = {
  { "an empty string", {} },
  { "ASCII", hex("41 7e 20") },
  { "U+00A0, the first 2-byte character after the controls", hex("c2 a0") },
  { "U+00E9", hex("c3 a9") },
  { "U+07FF, the last 2-byte code point", hex("df bf") },
  { "U+0800, the first 3-byte code point", hex("e0 a0 80") },
  { "U+20AC", hex("e2 82 ac") },
  { "U+D7FF, the last code point before the surrogates", hex("ed 9f bf") },
  { "U+E000, the first code point after the surrogates", hex("ee 80 80") },
  { "U+FDCF, just before the non-characters", hex("ef b7 8f") },
  { "U+FDF0, just after the non-characters", hex("ef b7 b0") },
  { "U+FFFD", hex("ef bf bd") },
  { "U+10000, the first 4-byte code point", hex("f0 90 80 80") },
  { "the specification example A U+2A6D4", hex("41 f0 aa 9b 94") },
  { "U+1FFFD", hex("f0 9f bf bd") },
  { "U+10FFFD", hex("f4 8f bf bd") },
  { "the byte order mark U+FEFF", hex("ef bb bf") },
};

/* The message fields of a client CONNECT whose Client Identifier is `text`. */
mqtt_connect_message connect_with(const Bytes &text) {
  mqtt_connect_message connect = connect_message(5);
  connect.client_identifier = view(text);
  return connect;
}

/* A Subscription Identifier in the SUBSCRIBE that a client encodes, with Packet Identifier 1 and filter "a". */
Encoded encode_subscription_identifier(Endpoint &client, mqtt_intv value) {
  mqtt_properties properties{};
  properties.subscription_identifiers = &value;
  properties.subscription_identifiers_count = 1;
  mqtt_subscription subscription{};
  subscription.topic_filter = utf8("a");
  mqtt_subscribe_message subscribe{};
  subscribe.packet_identifier = 1;
  subscribe.properties = &properties;
  subscribe.subscriptions = &subscription;
  subscribe.subscriptions_count = 1;
  return encode(client, message_of(subscribe));
}

mqtt_publish_message publish_message(const mqtt_properties *properties) {
  mqtt_publish_message publish{};
  publish.topic_name = utf8("t");
  publish.properties = properties;
  publish.payload = payload_of("x");
  return publish;
}

} // namespace

/**
 * TWO BYTE INTEGER
 */

TEST_CASE("v5 data types: the server decodes a Two Byte Integer property in big-endian order",
    "[v5][data_types][decoder]") {
  auto c = GENERATE(values<std::pair<const char *, int>>({
      { "00 00", 0 },
      { "00 01", 1 },
      { "00 ff", 255 },
      { "01 00", 256 },
      { "12 34", 4660 },
      { "ff ff", 65535 },
  }));
  Bytes property = u8(0x22) + hex(c.first);

  Decoded result = decode_checked(a_new_server, connect_v5(props(property)));

  INFO("Topic Alias Maximum " << c.first);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=3",
                               "property topic_alias_maximum=" + std::to_string(c.second),
                               "client_identifier=\"client\"",
                               MINIMAL_END });
}

TEST_CASE("v5 data types: the server decodes the Keep Alive at both ends of the Two Byte Integer range",
    "[v5][data_types][decoder]") {
  auto c = GENERATE(values<std::pair<const char *, int>>({ { "00 00", 0 }, { "ff ff", 65535 } }));
  Bytes bytes = packet(0x10, str("MQTT") + u8(5) + u8(0x02) + hex(c.first) + props() + str("c"));

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=0",
                               "client_identifier=\"c\"",
                               "connect_end protocol_version=5 clean_start=1 will=0 will_qos=0 will_retain=0 "
                               "username=0 password=0 keep_alive=" +
                                   std::to_string(c.second) });
}

TEST_CASE("v5 data types: the server rejects a Two Byte Integer property cut off by the Property Length",
    "[v5][data_types][decoder]") {
  /* The Property Length covers the identifier and one byte of the value. */
  Bytes bytes = packet(0x10, str("MQTT") + u8(5) + u8(0x02) + u16(60) + hex("02 22 00") + str("c"));

  Decoded result = decode_checked(a_new_server, bytes);

  /* The specification does not fix the byte where the decoder notices, so the offset is not checked. */
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin", "connect_properties_begin length=2" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 data types: the client encodes a Two Byte Integer in big-endian order", "[v5][data_types][encoder]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x22);
  properties.topic_alias_maximum = 0xFFFF;
  mqtt_connect_message connect = connect_message(5);
  connect.keep_alive = 0x0102;
  connect.properties = &properties;
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("10 16 00 04 4d 51 54 54 05 02 01 02 03 22 ff ff 00 06 63 6c 69 65 6e 74"));
}

/**
 * FOUR BYTE INTEGER
 */

TEST_CASE("v5 data types: the server decodes a Four Byte Integer property in big-endian order",
    "[v5][data_types][decoder]") {
  auto c = GENERATE(values<std::pair<const char *, std::string>>({
      { "00 00 00 00", "0" },
      { "00 00 00 01", "1" },
      { "00 00 01 00", "256" },
      { "01 02 03 04", "16909060" },
      { "ff ff ff ff", "4294967295" },
  }));
  Bytes property = u8(0x11) + hex(c.first);

  Decoded result = decode_checked(a_new_server, connect_v5(props(property)));

  INFO("Session Expiry Interval " << c.first);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=5",
                               "property session_expiry_interval=" + c.second,
                               "client_identifier=\"client\"",
                               MINIMAL_END });
}

TEST_CASE("v5 data types: the server rejects a Four Byte Integer property cut off by the Property Length",
    "[v5][data_types][decoder]") {
  Bytes bytes = packet(0x10, str("MQTT") + u8(5) + u8(0x02) + u16(60) + hex("04 11 00 00 00") + str("c"));

  Decoded result = decode_checked(a_new_server, bytes);

  /* The specification does not fix the byte where the decoder notices, so the offset is not checked. */
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin", "connect_properties_begin length=4" });
}

TEST_CASE("v5 data types: the client encodes a Four Byte Integer in big-endian order", "[v5][data_types][encoder]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x02);
  properties.message_expiry_interval = 0x01020304;
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(publish_message(&properties)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("30 0a 00 01 74 05 02 01 02 03 04 78"));
}

TEST_CASE("v5 data types: the client encodes the largest Four Byte Integer", "[v5][data_types][encoder]") {
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x11);
  properties.session_expiry_interval = 0xFFFFFFFF;
  mqtt_connect_message connect = connect_message(5);
  connect.properties = &properties;
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("10 18 00 04 4d 51 54 54 05 02 00 3c 05 11 ff ff ff ff 00 06 63 6c 69 65 6e 74"));
}

/**
 * VARIABLE BYTE INTEGER
 */

TEST_CASE("v5 data types: the client decodes a Variable Byte Integer of 1 to 4 bytes [MQTT-1.5.5-1]",
    "[v5][data_types][decoder]") {
  auto c = GENERATE(values<std::pair<const char *, std::string>>({
      { "01", "1" },
      { "7f", "127" },
      { "80 01", "128" },
      { "ff 7f", "16383" },
      { "80 80 01", "16384" },
      { "ff ff 7f", "2097151" },
      { "80 80 80 01", "2097152" },
      { "ff ff ff 7f", "268435455" },
  }));
  Bytes encoded = hex(c.first);

  Decoded result = decode_checked(a_connected_client, publish_with(u8(0x0B) + encoded));

  INFO("Subscription Identifier " << c.first);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"t\"",
                               "publish_properties_begin length=" + std::to_string(1 + encoded.size()),
                               "property subscription_identifier=" + c.second,
                               "payload=\"x\"",
                               PUBLISH_END });
}

TEST_CASE("v5 data types: the client rejects a Variable Byte Integer not in the fewest bytes [MQTT-1.5.5-1]",
    "[v5][data_types][decoder]") {
  auto c = GENERATE(values<std::pair<const char *, size_t>>({
      { "80 00", 1 },
      { "81 00", 1 },
      { "ff 00", 1 },
      { "80 80 00", 2 },
      { "80 81 00", 2 },
      { "ff ff 00", 2 },
      { "80 80 80 00", 3 },
      { "ff ff ff 00", 3 },
  }));
  Bytes encoded = hex(c.first);
  Bytes bytes = publish_with(u8(0x0B) + encoded);
  /* Fixed header (2), Topic Name (3), Property Length (1), identifier (1). */
  const size_t value_offset = 7;

  Decoded result = decode_checked(a_connected_client, bytes);

  INFO("Subscription Identifier " << c.first);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == value_offset + c.second);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"t\"",
                               "publish_properties_begin length=" + std::to_string(1 + encoded.size()) });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 data types: the client rejects a Variable Byte Integer of 5 bytes", "[v5][data_types][decoder]") {
  Bytes encoded = GENERATE(hex("80 80 80 80 01"), hex("ff ff ff ff 7f"), hex("81 80 80 80 00"));
  Bytes bytes = publish_with(u8(0x0B) + encoded);

  Decoded result = decode_checked(a_connected_client, bytes);

  /* The 4th byte asks for a 5th, so the 4th byte is the error. */
  INFO("Subscription Identifier " << to_hex(encoded));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 7 + 3);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"t\"", "publish_properties_begin length=6" });
}

TEST_CASE("v5 data types: the client rejects a Variable Byte Integer cut off by the Property Length",
    "[v5][data_types][decoder]") {
  /* The Property Length is 2: the identifier, then a byte that asks for one more. */
  Bytes bytes = packet(0x30, str("t") + hex("02 0b 80") + raw("x"));

  Decoded result = decode_checked(a_connected_client, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"t\"", "publish_properties_begin length=2" });
}

TEST_CASE("v5 data types: the server decodes a Property Length of 1, 2, and 3 bytes [MQTT-1.5.5-1]",
    "[v5][data_types][decoder]") {
  auto c = GENERATE(values<std::pair<size_t, const char *>>({
      { 127, "7f" },
      { 128, "80 01" },
      { 16383, "ff 7f" },
      { 16384, "80 80 01" },
  }));
  /* A User Property with name "k" takes 1 + 2 + 1 + 2 bytes plus its value. */
  std::string value(c.first - 6, 'v');
  Bytes properties = prop_user("k", value);
  Bytes bytes = packet(0x30, str("t") + hex(c.second) + properties + raw("x"));

  Decoded result = decode_checked(a_connected_server, bytes);

  INFO("Property Length " << c.first);
  REQUIRE(properties.size() == c.first);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"t\"",
                               "publish_properties_begin length=" + std::to_string(c.first),
                               "property user_property=\"k\"=\"" + value + "\"",
                               "payload=\"x\"",
                               PUBLISH_END });
}

TEST_CASE("v5 data types: the server rejects a Property Length not in the fewest bytes [MQTT-1.5.5-1]",
    "[v5][data_types][decoder]") {
  auto c = GENERATE(values<std::pair<const char *, size_t>>({ { "80 00", 1 }, { "81 00", 1 }, { "80 80 00", 2 } }));
  Bytes length = hex(c.first);
  Bytes bytes = packet(0x30, str("t") + length + raw("x"));
  /* Fixed header (2) and Topic Name (3). */
  const size_t length_offset = 5;

  Decoded result = decode_checked(a_connected_server, bytes);

  INFO("Property Length " << c.first);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == length_offset + c.second);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"t\"" });
}

TEST_CASE("v5 data types: the client encodes a Variable Byte Integer in the fewest bytes [MQTT-1.5.5-1]",
    "[v5][data_types][encoder]") {
  auto c = GENERATE(values<std::pair<mqtt_intv, const char *>>({
      { 1, "01" },
      { 127, "7f" },
      { 128, "80 01" },
      { 16383, "ff 7f" },
      { 16384, "80 80 01" },
      { 2097151, "ff ff 7f" },
      { 2097152, "80 80 80 01" },
      { 268435455, "ff ff ff 7f" },
  }));
  Bytes value = hex(c.second);
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode_subscription_identifier(*client, c.first);

  INFO("Subscription Identifier " << c.first);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0x82, u16(1) + u8(static_cast<uint8_t>(1 + value.size())) + u8(0x0B) + value +
                                            str("a") + u8(0x00)));
}

TEST_CASE("v5 data types: the client cannot encode a Variable Byte Integer above 268,435,455",
    "[v5][data_types][encoder]") {
  mqtt_intv value = GENERATE(268435456u, 0xFFFFFFFFu);
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode_subscription_identifier(*client, value);

  INFO("Subscription Identifier " << value);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 data types: the client encodes a 2-byte Property Length [MQTT-1.5.5-1]", "[v5][data_types][encoder]") {
  std::string value(122, 'v');
  const mqtt_user_property user[] = { { utf8("k"), utf8(value) } };
  mqtt_properties properties{};
  properties.user_properties = user;
  properties.user_properties_count = 1;
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(publish_message(&properties)));

  /* Remaining Length 3 + 2 + 128 + 1 = 134 (0x86 0x01). Property Length 128 (0x80 0x01). */
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("30 86 01 00 01 74 80 01 26 00 01 6b 00 7a") + raw(value) + raw("x"));
}

/**
 * UTF-8 ENCODED STRING
 */

TEST_CASE("v5 data types: the server accepts well-formed UTF-8 of 1 to 4 bytes per character",
    "[v5][data_types][decoder]") {
  Valid c = GENERATE(from_range(WELL_FORMED));

  Decoded result = decode_checked(a_new_server, connect_with_client_identifier(c.text));

  INFO(c.what);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=0",
                               "client_identifier=" + quote(as_string(c.text)),
                               MINIMAL_END });
}

TEST_CASE("v5 data types: the server rejects ill-formed UTF-8 as a Malformed Packet [MQTT-1.5.4-1]",
    "[v5][data_types][decoder]") {
  Ill c = GENERATE(from_range(ILL_FORMED));

  Decoded result = decode_checked(a_new_server, connect_with_client_identifier(c.text));

  INFO(c.what << ": " << to_hex(c.text));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == CLIENT_IDENTIFIER_OFFSET + c.bad);
  REQUIRE(result.events == Events{ "connect_begin", "connect_properties_begin length=0" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 data types: the server rejects an encoded surrogate as a Malformed Packet [MQTT-1.5.4-1]",
    "[v5][data_types][decoder]") {
  Ill c = GENERATE(from_range(SURROGATES));

  Decoded result = decode_checked(a_new_server, connect_with_client_identifier(c.text));

  INFO(c.what << ": " << to_hex(c.text));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == CLIENT_IDENTIFIER_OFFSET + c.bad);
  REQUIRE(result.events == Events{ "connect_begin", "connect_properties_begin length=0" });
}

TEST_CASE("v5 data types: the server rejects an encoded U+0000 as a Malformed Packet [MQTT-1.5.4-2]",
    "[v5][data_types][decoder]") {
  Ill c = GENERATE(from_range(NULLS));

  Decoded result = decode_checked(a_new_server, connect_with_client_identifier(c.text));

  INFO(c.what << ": " << to_hex(c.text));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == CLIENT_IDENTIFIER_OFFSET + c.bad);
  REQUIRE(result.events == Events{ "connect_begin", "connect_properties_begin length=0" });
}

TEST_CASE("v5 data types: the client rejects ill-formed UTF-8 in a Topic Name and a string property [MQTT-1.5.4-1] "
          "[MQTT-1.5.4-2]",
    "[v5][data_types][decoder]") {
  Bytes text = GENERATE(hex("ed a0 80"), hex("00"), hex("c3"), hex("ff"));
  int field = GENERATE(0, 1, 2);
  /* Topic Name, Content Type, and Response Topic. */
  Bytes topic = field == 0 ? u16(static_cast<uint16_t>(text.size())) + text : str("t");
  Bytes properties = field == 0 ? Bytes{} : u8(field == 1 ? 0x03 : 0x08) + u16(static_cast<uint16_t>(text.size())) + text;
  Bytes bytes = packet(0x30, topic + props(properties) + raw("x"));
  Events before = field == 0 ? Events{ "publish_begin" }
                             : Events{ "publish_begin",
                                   "topic_name=\"t\"",
                                   "publish_properties_begin length=" + std::to_string(properties.size()) };

  Decoded result = decode_checked(a_connected_client, bytes);

  INFO("field " << field << ", text " << to_hex(text));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == before);
}

TEST_CASE("v5 data types: the server rejects a string length that runs past the end of the packet",
    "[v5][data_types][decoder]") {
  /* The Topic Name asks for 3 bytes, and the Remaining Length leaves 2. */
  Bytes bytes = hex("30 04 00 03 74 6f") + hex("c0 00");

  Decoded result = decode_checked(a_connected_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ "publish_begin" });
}

TEST_CASE("v5 data types: the server rejects a string length that runs past the Property Length",
    "[v5][data_types][decoder]") {
  /* The Content Type asks for 5 bytes, and the Property Length leaves 1. The packet has more bytes after it. */
  Bytes bytes = packet(0x30, str("t") + hex("04 03 00 05 61") + raw("bcdex"));

  Decoded result = decode_checked(a_connected_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 8);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"t\"", "publish_properties_begin length=4" });
}

TEST_CASE("v5 data types: the server accepts a UTF-8 Encoded String of 65,535 bytes", "[v5][data_types][decoder]") {
  std::string text(65535, 'a');
  Bytes bytes = connect_v5(props(), 0x02, hex("ff ff") + raw(text));

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=0",
                               "client_identifier=\"" + text + "\"",
                               MINIMAL_END });
}

TEST_CASE("v5 data types: the server keeps a byte order mark anywhere in a string [MQTT-1.5.4-3]",
    "[v5][data_types][decoder]") {
  Bytes text = GENERATE(hex("ef bb bf"), hex("61 ef bb bf 62"), hex("61 ef bb bf"), hex("ef bb bf ef bb bf"));

  Decoded result = decode_checked(a_new_server, connect_with_client_identifier(text));

  INFO("text " << to_hex(text));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=0",
                               "client_identifier=" + quote(as_string(text)),
                               MINIMAL_END });
}

TEST_CASE("v5 data types: the client keeps a byte order mark in a Topic Name and a User Property [MQTT-1.5.4-3]",
    "[v5][data_types][decoder]") {
  Bytes bom = hex("ef bb bf");
  Bytes user = u8(0x26) + u16(3) + bom + u16(4) + bom + raw("v");
  Bytes bytes = packet(0x30, u16(4) + bom + raw("t") + props(user) + raw("x"));

  Decoded result = decode_checked(a_connected_client, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"\\xef\\xbb\\xbft\"",
                               "publish_properties_begin length=" + std::to_string(user.size()),
                               "property user_property=\"\\xef\\xbb\\xbf\"=\"\\xef\\xbb\\xbfv\"",
                               "payload=\"x\"",
                               PUBLISH_END });
}

TEST_CASE("v5 data types: the server accepts control characters and non-characters by default",
    "[v5][data_types][decoder]") {
  Ill c = GENERATE(from_range(DISALLOWED));

  Decoded result = decode_checked(a_new_server, connect_with_client_identifier(c.text));

  INFO(c.what << ": " << to_hex(c.text));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=0",
                               "client_identifier=" + quote(as_string(c.text)),
                               MINIMAL_END });
}

TEST_CASE("v5 data types: with reject_utf8_control_characters, the server rejects control characters and "
          "non-characters",
    "[v5][data_types][decoder]") {
  Ill c = GENERATE(from_range(DISALLOWED));

  Decoded result = decode_checked(a_strict_server, connect_with_client_identifier(c.text));

  INFO(c.what << ": " << to_hex(c.text));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == CLIENT_IDENTIFIER_OFFSET + c.bad);
  REQUIRE(result.events == Events{ "connect_begin", "connect_properties_begin length=0" });
}

TEST_CASE("v5 data types: with reject_utf8_control_characters, the server accepts every other character",
    "[v5][data_types][decoder]") {
  Valid c = GENERATE(from_range(WELL_FORMED));

  Decoded result = decode_checked(a_strict_server, connect_with_client_identifier(c.text));

  INFO(c.what);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=0",
                               "client_identifier=" + quote(as_string(c.text)),
                               MINIMAL_END });
}

TEST_CASE("v5 data types: with reject_utf8_control_characters, the server rejects a control character in a User "
          "Property",
    "[v5][data_types][decoder]") {
  Bytes user = u8(0x26) + str("k") + u16(2) + hex("61 01");
  /* Fixed header (2), variable header up to the Property Length (10), Property Length (1), identifier (1),
     name (3), value length (2), "a" (1). */
  const size_t control_offset = 2 + 10 + 1 + 1 + 3 + 2 + 1;

  Decoded result = decode_checked(a_strict_server, connect_v5(props(user)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == control_offset);
  REQUIRE(result.events == Events{ "connect_begin", "connect_properties_begin length=8" });
}

TEST_CASE("v5 data types: the client encodes multibyte UTF-8 and a byte order mark as given [MQTT-1.5.4-3]",
    "[v5][data_types][encoder]") {
  static const Bytes text = hex("ef bb bf 41 c3 a9 e2 82 ac f0 aa 9b 94");
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect_with(text)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("10 1a 00 04 4d 51 54 54 05 02 00 3c 00 00 0d") + text);
}

TEST_CASE("v5 data types: the client encodes a UTF-8 Encoded String of 65,535 bytes", "[v5][data_types][encoder]") {
  static const Bytes text = repeat('a', 65535);
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect_with(text)));

  /* Remaining Length 10 + 1 + 2 + 65535 = 65548 (0x8c 0x80 0x04). */
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("10 8c 80 04 00 04 4d 51 54 54 05 02 00 3c 00 ff ff") + text);
}

TEST_CASE("v5 data types: the client encodes control characters and non-characters by default",
    "[v5][data_types][encoder]") {
  static const Bytes text = hex("01 7f c2 80 ef bf bf");
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect_with(text)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("10 14 00 04 4d 51 54 54 05 02 00 3c 00 00 07") + text);
}

TEST_CASE("v5 data types: the client cannot encode ill-formed UTF-8 [MQTT-1.5.4-1] [MQTT-1.5.4-2]",
    "[v5][data_types][encoder]") {
  Ill c = GENERATE(from_range(ILL_FORMED), from_range(SURROGATES), from_range(NULLS));
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect_with(c.text)));

  INFO(c.what << ": " << to_hex(c.text));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_NEW);
}

TEST_CASE("v5 data types: the client cannot encode ill-formed UTF-8 in a Topic Name or a string property "
          "[MQTT-1.5.4-1] [MQTT-1.5.4-2]",
    "[v5][data_types][encoder]") {
  static const Bytes surrogate = hex("ed b0 80");
  static const Bytes null = hex("61 00");
  const Bytes &text = GENERATE(std::cref(surrogate), std::cref(null));
  int field = GENERATE(0, 1, 2);
  mqtt_properties properties{};
  mqtt_publish_message publish = publish_message(&properties);
  /* Topic Name, Content Type, and Response Topic. */
  publish.topic_name = field == 0 ? view(text) : utf8("t");
  properties.present = field == 1 ? MQTT_PROPERTY(0x03) : field == 2 ? MQTT_PROPERTY(0x08) : 0;
  properties.content_type = view(text);
  properties.response_topic = view(text);
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(publish));

  INFO("field " << field << ", text " << to_hex(text));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
}

TEST_CASE("v5 data types: the server cannot encode ill-formed UTF-8 in a Reason String [MQTT-1.5.4-1]",
    "[v5][data_types][encoder]") {
  static const Bytes text = hex("72 c3");
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x1F);
  properties.reason_string = view(text);
  mqtt_connack_message connack = connack_message();
  connack.properties = &properties;
  EndpointPtr server = server_after(connect_v5());

  Encoded encoded = encode(*server, message_of(connack));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(server->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
}

/**
 * BINARY DATA
 */

TEST_CASE("v5 data types: the server accepts any bytes in Binary Data", "[v5][data_types][decoder]") {
  Bytes data = hex("00 ff ed a0 80 c0 80 fe");
  Bytes bytes = connect_v5(props(), 0x42, str("c") + bin(data));

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=0",
                               "client_identifier=\"c\"",
                               "password=\"\\x00\\xff\\xed\\xa0\\x80\\xc0\\x80\\xfe\"",
                               "connect_end protocol_version=5 clean_start=1 will=0 will_qos=0 will_retain=0 "
                               "username=0 password=1 keep_alive=60" });
}

TEST_CASE("v5 data types: the client accepts empty and binary Correlation Data", "[v5][data_types][decoder]") {
  auto c = GENERATE(values<std::pair<const char *, std::string>>({
      { "00 00", "\"\"" },
      { "00 03 00 ff 00", "\"\\x00\\xff\\x00\"" },
  }));
  Bytes property = u8(0x09) + hex(c.first);

  Decoded result = decode_checked(a_connected_client, publish_with(property));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"t\"",
                               "publish_properties_begin length=" + std::to_string(property.size()),
                               "property correlation_data=" + c.second,
                               "payload=\"x\"",
                               PUBLISH_END });
}

TEST_CASE("v5 data types: the server accepts Binary Data of 65,535 bytes", "[v5][data_types][decoder]") {
  Bytes data = repeat(0xFF, 65535);
  Bytes bytes = connect_v5(props(), 0x42, str("c") + hex("ff ff") + data);

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=0",
                               "client_identifier=\"c\"",
                               "password=" + quote(as_string(data)),
                               "connect_end protocol_version=5 clean_start=1 will=0 will_qos=0 will_retain=0 "
                               "username=0 password=1 keep_alive=60" });
}

TEST_CASE("v5 data types: the server rejects a Binary Data length that runs past the Property Length",
    "[v5][data_types][decoder]") {
  /* The Correlation Data asks for 5 bytes, and the Property Length leaves 1. */
  Bytes bytes = packet(0x30, str("t") + hex("04 09 00 05 61") + raw("bcdex"));

  Decoded result = decode_checked(a_connected_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 8);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"t\"", "publish_properties_begin length=4" });
}

TEST_CASE("v5 data types: the server rejects a Binary Data length that runs past the end of the packet",
    "[v5][data_types][decoder]") {
  /* The Password asks for 4 bytes, and the packet ends after its length. */
  Bytes bytes = connect_v5(props(), 0x42, str("c") + hex("00 04"));

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == bytes.size() - 1);
  REQUIRE(result.events == Events{ "connect_begin", "connect_properties_begin length=0", "client_identifier=\"c\"" });
}

TEST_CASE("v5 data types: the client encodes any bytes as Binary Data", "[v5][data_types][encoder]") {
  static const Bytes data = hex("00 ff ed a0 80");
  mqtt_properties properties{};
  properties.present = MQTT_PROPERTY(0x09);
  properties.correlation_data = binary(data);
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(publish_message(&properties)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("30 0d 00 01 74 08 09 00 05 00 ff ed a0 80 78"));
}

TEST_CASE("v5 data types: the client encodes Binary Data of 65,535 bytes", "[v5][data_types][encoder]") {
  static const Bytes data = repeat(0x5A, 65535);
  mqtt_connect_message connect = connect_message(5);
  connect.client_identifier = utf8("c");
  connect.password_present = 1;
  connect.password = binary(data);
  EndpointPtr client = new_client();

  Encoded encoded = encode(*client, message_of(connect));

  /* Remaining Length 10 + 1 + 3 + 2 + 65535 = 65551 (0x8f 0x80 0x04). */
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("10 8f 80 04 00 04 4d 51 54 54 05 42 00 3c 00 00 01 63 ff ff") + data);
}

/**
 * UTF-8 STRING PAIR
 */

TEST_CASE("v5 data types: the server decodes a UTF-8 String Pair with empty and multibyte strings [MQTT-1.5.7-1]",
    "[v5][data_types][decoder]") {
  Bytes properties = prop_user("", "") + u8(0x26) + u16(2) + hex("c3 a9") + u16(4) + hex("f0 aa 9b 94");

  Decoded result = decode_checked(a_new_server, connect_v5(props(properties)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=" + std::to_string(properties.size()),
                               "property user_property=\"\"=\"\"",
                               "property user_property=\"\\xc3\\xa9\"=\"\\xf0\\xaa\\x9b\\x94\"",
                               "client_identifier=\"client\"",
                               MINIMAL_END });
}

TEST_CASE("v5 data types: the server rejects a UTF-8 String Pair with an ill-formed name or value [MQTT-1.5.7-1]",
    "[v5][data_types][decoder]") {
  auto text = GENERATE(values<std::pair<const char *, size_t>>({
      { "ff", 0 },
      { "ed a0 80", 1 },
      { "61 00", 1 },
      { "c3", 0 },
  }));
  bool in_name = GENERATE(true, false);
  Bytes bad = hex(text.first);
  Bytes bad_string = u16(static_cast<uint16_t>(bad.size())) + bad;
  Bytes user = u8(0x26) + (in_name ? bad_string + str("v") : str("k") + bad_string);
  /* Fixed header (2), variable header up to the Property Length (10), Property Length (1), identifier (1). */
  const size_t name_offset = 2 + 10 + 1 + 1;
  size_t bad_offset = in_name ? name_offset + 2 + text.second : name_offset + 3 + 2 + text.second;

  Decoded result = decode_checked(a_new_server, connect_v5(props(user)));

  INFO((in_name ? "name " : "value ") << text.first);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == bad_offset);
  REQUIRE(result.events ==
          Events{ "connect_begin", "connect_properties_begin length=" + std::to_string(user.size()) });
}

TEST_CASE("v5 data types: the server rejects a UTF-8 String Pair with no value [MQTT-1.5.7-1]",
    "[v5][data_types][decoder]") {
  /* The Property Length ends after the name. */
  Bytes bytes = packet(0x10, str("MQTT") + u8(5) + u8(0x02) + u16(60) + hex("04 26 00 01 6b") + str("c"));

  Decoded result = decode_checked(a_new_server, bytes);

  /* The specification does not fix the byte where the decoder notices, so the offset is not checked. */
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "connect_begin", "connect_properties_begin length=4" });
}

TEST_CASE("v5 data types: the client encodes a UTF-8 String Pair [MQTT-1.5.7-1]", "[v5][data_types][encoder]") {
  static const Bytes value = hex("e2 82 ac");
  const mqtt_user_property user[] = { { utf8(""), view(value) } };
  mqtt_properties properties{};
  properties.user_properties = user;
  properties.user_properties_count = 1;
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(publish_message(&properties)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("30 0d 00 01 74 08 26 00 00 00 03 e2 82 ac 78"));
}

TEST_CASE("v5 data types: the client cannot encode a UTF-8 String Pair with an ill-formed name or value "
          "[MQTT-1.5.7-1]",
    "[v5][data_types][encoder]") {
  static const Bytes surrogate = hex("ed a0 80");
  static const Bytes null = hex("00");
  static const Bytes cut = hex("e2 82");
  const Bytes &bad = GENERATE(std::cref(surrogate), std::cref(null), std::cref(cut));
  bool in_name = GENERATE(true, false);
  const mqtt_user_property user[] = { { in_name ? view(bad) : utf8("k"), in_name ? utf8("v") : view(bad) } };
  mqtt_properties properties{};
  properties.user_properties = user;
  properties.user_properties_count = 1;
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(publish_message(&properties)));

  INFO((in_name ? "name " : "value ") << to_hex(bad));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(client->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}
