#include "../../_support/harness.h"

#include <algorithm>
#include <catch_amalgamated.hpp>

using Events = std::vector<std::string>;

namespace {

const Factory a_new_server = [] {
  return new_server();
};
const Factory a_connected_server = [] {
  return connected_server(5);
};
const Factory a_connected_client = [] {
  return connected_client(5);
};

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
mqtt_publish_message publish_of(unsigned qos, mqtt_int2 packet_identifier, const mqtt_properties *properties = nullptr) {
  mqtt_publish_message publish{};
  publish.qos = qos & 3u;
  publish.topic_name = utf8("t");
  publish.packet_identifier = packet_identifier;
  publish.properties = properties;
  publish.payload = payload_of("x");
  return publish;
}

mqtt_ack_message ack_of(mqtt_int2 packet_identifier, const mqtt_properties *properties = nullptr) {
  mqtt_ack_message ack{};
  ack.packet_identifier = packet_identifier;
  ack.properties = properties;
  return ack;
}

const mqtt_subscription SUBSCRIPTION_A[] = { { utf8("a"), {} } };
const mqtt_utf8_string FILTER_A[] = { utf8("a") };
const mqtt_byte GRANTED_QOS_0[] = { 0x00 };
const mqtt_user_property USER_AB[] = { { utf8("a"), utf8("b") } };
const mqtt_intv SUBSCRIPTION_IDENTIFIER_1[] = { 1 };

mqtt_subscribe_message subscribe_of(mqtt_int2 packet_identifier, const mqtt_properties *properties = nullptr) {
  mqtt_subscribe_message subscribe{};
  subscribe.packet_identifier = packet_identifier;
  subscribe.properties = properties;
  subscribe.subscriptions = SUBSCRIPTION_A;
  subscribe.subscriptions_count = 1;
  return subscribe;
}

mqtt_unsubscribe_message unsubscribe_of(mqtt_int2 packet_identifier, const mqtt_properties *properties = nullptr) {
  mqtt_unsubscribe_message unsubscribe{};
  unsubscribe.packet_identifier = packet_identifier;
  unsubscribe.properties = properties;
  unsubscribe.topic_filters = FILTER_A;
  unsubscribe.topic_filters_count = 1;
  return unsubscribe;
}

mqtt_suback_message suback_of(mqtt_int2 packet_identifier, const mqtt_properties *properties = nullptr) {
  mqtt_suback_message suback{};
  suback.packet_identifier = packet_identifier;
  suback.properties = properties;
  suback.reason_codes = GRANTED_QOS_0;
  suback.reason_codes_count = 1;
  return suback;
}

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

/* A server that answered ENHANCED_CONNECT with AUTH 0x18, so the client can answer with AUTH 0x18 [MQTT-4.12.0-3]. */
EndpointPtr challenging_server() {
  static mqtt_properties method{};
  method.present = MQTT_PROPERTY(0x15);
  method.authentication_method = utf8("a");
  EndpointPtr server = server_after(ENHANCED_CONNECT);
  Encoded challenge = encode(*server, message_of(MQTT_PACKET_TYPE_AUTH, mqtt_reason_message{ 0x18, &method }));
  INFO("setup: the server encodes AUTH 0x18 " << challenge);
  REQUIRE(challenge.result == MQTT_RESULT_DONE);
  return server;
}

/* A client that received AUTH 0x18 after its CONNECT, so it can answer with AUTH 0x18. */
EndpointPtr challenged_client() {
  EndpointPtr client = client_after(enhanced_connect_message());
  Decoded challenge = decode(*client, packet(0xF0, u8(0x18) + props(prop_str(0x15, "a"))));
  INFO("setup: the client decodes AUTH 0x18 " << challenge);
  REQUIRE(challenge.result == MQTT_RESULT_DONE);
  client->recorder.events.clear();
  return client;
}

Bytes publish_bytes(uint8_t first_byte, mqtt_int2 packet_identifier) {
  return packet(first_byte, str("t") + u16(packet_identifier) + props() + raw("x"));
}

/* A server that sent a PUBLISH with this QoS and Packet Identifier. */
EndpointPtr server_that_sent(unsigned qos, mqtt_int2 packet_identifier) {
  EndpointPtr server = connected_server(5);
  must_encode(*server, message_of(publish_of(qos, packet_identifier)));
  return server;
}

EndpointPtr server_awaiting_puback(mqtt_int2 packet_identifier = 1) {
  return server_that_sent(1, packet_identifier);
}

EndpointPtr server_awaiting_pubrec(mqtt_int2 packet_identifier = 1) {
  return server_that_sent(2, packet_identifier);
}

EndpointPtr server_awaiting_pubrel(mqtt_int2 packet_identifier = 1) {
  EndpointPtr server = connected_server(5);
  must_decode(*server, publish_bytes(0x34, packet_identifier));
  must_encode(*server, message_of(MQTT_PACKET_TYPE_PUBREC, ack_of(packet_identifier)));
  return server;
}

EndpointPtr server_awaiting_pubcomp(mqtt_int2 packet_identifier = 1) {
  EndpointPtr server = server_awaiting_pubrec(packet_identifier);
  must_decode(*server, hex("50 02") + u16(packet_identifier));
  must_encode(*server, message_of(MQTT_PACKET_TYPE_PUBREL, ack_of(packet_identifier)));
  return server;
}

EndpointPtr client_awaiting_suback(mqtt_int2 packet_identifier = 1) {
  EndpointPtr client = connected_client(5);
  must_encode(*client, message_of(subscribe_of(packet_identifier)));
  return client;
}

EndpointPtr client_awaiting_unsuback(mqtt_int2 packet_identifier = 1) {
  EndpointPtr client = connected_client(5);
  must_encode(*client, message_of(unsubscribe_of(packet_identifier)));
  return client;
}

/* A server that received a PUBLISH with this QoS, so it can acknowledge it. */
EndpointPtr server_that_received(unsigned qos) {
  EndpointPtr server = connected_server(5);
  must_decode(*server, publish_bytes(static_cast<uint8_t>(0x30 | (qos << 1)), 1));
  return server;
}

/**
 * PROPERTY TABLE
 */

/* One property with a valid value, as the wire carries it and as the recorder reports it. */
struct Property {
  uint8_t identifier;
  Bytes bytes;
  std::string event;
};

const std::vector<Property> PROPERTIES = {
  { 0x01, prop_byte(0x01, 1), "property payload_format_indicator=1" },
  { 0x02, prop_u32(0x02, 10), "property message_expiry_interval=10" },
  { 0x03, prop_str(0x03, "a"), "property content_type=\"a\"" },
  { 0x08, prop_str(0x08, "a"), "property response_topic=\"a\"" },
  { 0x09, prop_bin(0x09, raw("a")), "property correlation_data=\"a\"" },
  { 0x0B, prop_vbi(0x0B, 1), "property subscription_identifier=1" },
  { 0x11, prop_u32(0x11, 10), "property session_expiry_interval=10" },
  { 0x12, prop_str(0x12, "a"), "property assigned_client_identifier=\"a\"" },
  { 0x13, prop_u16(0x13, 10), "property server_keep_alive=10" },
  { 0x15, prop_str(0x15, "a"), "property authentication_method=\"a\"" },
  { 0x16, prop_bin(0x16, raw("a")), "property authentication_data=\"a\"" },
  { 0x17, prop_byte(0x17, 1), "property request_problem_information=1" },
  { 0x18, prop_u32(0x18, 10), "property will_delay_interval=10" },
  { 0x19, prop_byte(0x19, 1), "property request_response_information=1" },
  { 0x1A, prop_str(0x1A, "a"), "property response_information=\"a\"" },
  { 0x1C, prop_str(0x1C, "a"), "property server_reference=\"a\"" },
  { 0x1F, prop_str(0x1F, "a"), "property reason_string=\"a\"" },
  { 0x21, prop_u16(0x21, 10), "property receive_maximum=10" },
  { 0x22, prop_u16(0x22, 10), "property topic_alias_maximum=10" },
  { 0x23, prop_u16(0x23, 1), "property topic_alias=1" },
  { 0x24, prop_byte(0x24, 1), "property maximum_qos=1" },
  { 0x25, prop_byte(0x25, 1), "property retain_available=1" },
  { 0x26, prop_user("a", "b"), "property user_property=\"a\"=\"b\"" },
  { 0x27, prop_u32(0x27, 100), "property maximum_packet_size=100" },
  { 0x28, prop_byte(0x28, 1), "property wildcard_subscription_available=1" },
  { 0x29, prop_byte(0x29, 1), "property subscription_identifier_available=1" },
  { 0x2A, prop_byte(0x2A, 1), "property shared_subscription_available=1" },
};

/* A valid value for every property. `only` picks which ones the encoder writes. */
mqtt_properties all_values() {
  mqtt_properties p{};
  p.payload_format_indicator = 1;
  p.message_expiry_interval = 10;
  p.content_type = utf8("a");
  p.response_topic = utf8("a");
  p.correlation_data = binary("a");
  p.session_expiry_interval = 10;
  p.assigned_client_identifier = utf8("a");
  p.server_keep_alive = 10;
  p.authentication_method = utf8("a");
  p.authentication_data = binary("a");
  p.request_problem_information = 1;
  p.will_delay_interval = 10;
  p.request_response_information = 1;
  p.response_information = utf8("a");
  p.server_reference = utf8("a");
  p.reason_string = utf8("a");
  p.receive_maximum = 10;
  p.topic_alias_maximum = 10;
  p.topic_alias = 1;
  p.maximum_qos = 1;
  p.retain_available = 1;
  p.maximum_packet_size = 100;
  p.wildcard_subscription_available = 1;
  p.subscription_identifier_available = 1;
  p.shared_subscription_available = 1;
  return p;
}

/* Valid values, with only these properties present. */
mqtt_properties only(const std::vector<uint8_t> &identifiers) {
  mqtt_properties p = all_values();
  for (uint8_t identifier : identifiers) {
    if (identifier == 0x0B) {
      p.subscription_identifiers = SUBSCRIPTION_IDENTIFIER_1;
      p.subscription_identifiers_count = 1;
    } else if (identifier == 0x26) {
      p.user_properties = USER_AB;
      p.user_properties_count = 1;
    } else {
      p.present |= MQTT_PROPERTY(identifier);
    }
  }
  return p;
}

/**
 * Where a property list sits in each packet, for the decoder. The packet is
 * packet(first_byte, head + props(lead + properties) + tail).
 */
struct Place {
  const char *name;
  Factory make;
  uint8_t first_byte;
  Bytes head;
  Bytes lead; /* Properties that must come first, for example the AUTH Authentication Method. */
  Bytes tail;
  Events before; /* The events before the properties_begin event. */
  std::string properties_event;
  Events lead_events;
  std::vector<uint8_t> allowed; /* From the MQTT 5.0 Properties table. */
};

std::vector<Place> places() {
  return {
    { "CONNECT",
        a_new_server,
        0x10,
        str("MQTT") + u8(5) + u8(0x02) + u16(60),
        {},
        str("c"),
        { "connect_begin" },
        "connect_properties_begin",
        {},
        { 0x11, 0x15, 0x16, 0x17, 0x19, 0x21, 0x22, 0x26, 0x27 } },
    { "Will Properties",
        a_new_server,
        0x10,
        str("MQTT") + u8(5) + u8(0x06) + u16(60) + props() + str("c"),
        {},
        str("w") + bin(raw("x")),
        { "connect_begin", "connect_properties_begin length=0", "client_identifier=\"c\"" },
        "will_properties_begin",
        {},
        { 0x01, 0x02, 0x03, 0x08, 0x09, 0x18, 0x26 } },
    { "CONNACK",
        [] {
          return client_after(connect_message(5));
        },
        0x20,
        hex("00 00"),
        {},
        {},
        { "connack_begin" },
        "connack_properties_begin",
        {},
        { 0x11, 0x12, 0x13, 0x15, 0x16, 0x1A, 0x1C, 0x1F, 0x21, 0x22, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A } },
    { "PUBLISH",
        a_connected_server,
        0x30,
        str("t"),
        {},
        raw("x"),
        { "publish_begin", "topic_name=\"t\"" },
        "publish_properties_begin",
        {},
        { 0x01, 0x02, 0x03, 0x08, 0x09, 0x0B, 0x23, 0x26 } },
    { "PUBACK",
        [] {
          return server_awaiting_puback();
        },
        0x40,
        u16(1) + u8(0),
        {},
        {},
        { "puback_begin" },
        "puback_properties_begin",
        {},
        { 0x1F, 0x26 } },
    { "PUBREC",
        [] {
          return server_awaiting_pubrec();
        },
        0x50,
        u16(1) + u8(0),
        {},
        {},
        { "pubrec_begin" },
        "pubrec_properties_begin",
        {},
        { 0x1F, 0x26 } },
    { "PUBREL",
        [] {
          return server_awaiting_pubrel();
        },
        0x62,
        u16(1) + u8(0),
        {},
        {},
        { "pubrel_begin" },
        "pubrel_properties_begin",
        {},
        { 0x1F, 0x26 } },
    { "PUBCOMP",
        [] {
          return server_awaiting_pubcomp();
        },
        0x70,
        u16(1) + u8(0),
        {},
        {},
        { "pubcomp_begin" },
        "pubcomp_properties_begin",
        {},
        { 0x1F, 0x26 } },
    { "SUBSCRIBE",
        a_connected_server,
        0x82,
        u16(1),
        {},
        str("a") + u8(0),
        { "subscribe_begin" },
        "subscribe_properties_begin",
        {},
        { 0x0B, 0x26 } },
    { "SUBACK",
        [] {
          return client_awaiting_suback();
        },
        0x90,
        u16(1),
        {},
        u8(0),
        { "suback_begin" },
        "suback_properties_begin",
        {},
        { 0x1F, 0x26 } },
    { "UNSUBSCRIBE",
        a_connected_server,
        0xA2,
        u16(1),
        {},
        str("a"),
        { "unsubscribe_begin" },
        "unsubscribe_properties_begin",
        {},
        { 0x26 } },
    { "UNSUBACK",
        [] {
          return client_awaiting_unsuback();
        },
        0xB0,
        u16(1),
        {},
        u8(0),
        { "unsuback_begin" },
        "unsuback_properties_begin",
        {},
        { 0x1F, 0x26 } },
    { "DISCONNECT",
        a_connected_server,
        0xE0,
        u8(0),
        {},
        {},
        { "disconnect_begin" },
        "disconnect_properties_begin",
        {},
        { 0x11, 0x1C, 0x1F, 0x26 } },
    { "AUTH",
        [] {
          return challenging_server();
        },
        0xF0,
        u8(0x18),
        prop_str(0x15, "a"),
        {},
        { "auth_begin" },
        "auth_properties_begin",
        { "property authentication_method=\"a\"" },
        { 0x15, 0x16, 0x1F, 0x26 } },
  };
}

bool allows(const std::vector<uint8_t> &allowed, uint8_t identifier) {
  return std::find(allowed.begin(), allowed.end(), identifier) != allowed.end();
}

struct Misplaced {
  Place place;
  Property property;
};

/* Every pair of a packet and a known property that the packet does not allow. */
std::vector<Misplaced> misplaced_properties() {
  std::vector<Misplaced> pairs;
  for (const Place &place : places()) {
    for (const Property &property : PROPERTIES) {
      if (!allows(place.allowed, property.identifier)) {
        pairs.push_back({ place, property });
      }
    }
  }
  return pairs;
}

/**
 * Where a property list sits in each message, for the encoder.
 */
struct Sender {
  const char *name;
  std::function<EndpointPtr()> make;
  std::function<mqtt_message(const mqtt_properties *)> message;
  std::vector<uint8_t> required; /* Properties the message needs, added to every test. */
  std::vector<uint8_t> allowed;
};

std::vector<Sender> senders() {
  return {
    { "CONNECT",
        [] {
          return new_client();
        },
        [](const mqtt_properties *p) {
          mqtt_connect_message connect = connect_message(5);
          connect.properties = p;
          return message_of(connect);
        },
        {},
        { 0x11, 0x15, 0x16, 0x17, 0x19, 0x21, 0x22, 0x26, 0x27 } },
    { "Will Properties",
        [] {
          return new_client();
        },
        [](const mqtt_properties *p) {
          mqtt_connect_message connect = connect_message(5);
          connect.will = 1;
          connect.will_topic = utf8("w");
          connect.will_payload = binary("x");
          connect.will_properties = p;
          return message_of(connect);
        },
        {},
        { 0x01, 0x02, 0x03, 0x08, 0x09, 0x18, 0x26 } },
    { "CONNACK",
        [] {
          return server_after(connect_v5());
        },
        [](const mqtt_properties *p) {
          mqtt_connack_message connack = connack_message();
          connack.properties = p;
          return message_of(connack);
        },
        {},
        { 0x11, 0x12, 0x13, 0x15, 0x16, 0x1A, 0x1C, 0x1F, 0x21, 0x22, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A } },
    { "PUBLISH",
        [] {
          return connected_client(5);
        },
        [](const mqtt_properties *p) {
          return message_of(publish_of(0, 0, p));
        },
        {},
        { 0x01, 0x02, 0x03, 0x08, 0x09, 0x0B, 0x23, 0x26 } },
    { "PUBACK",
        [] {
          return server_that_received(1);
        },
        [](const mqtt_properties *p) {
          return message_of(MQTT_PACKET_TYPE_PUBACK, ack_of(1, p));
        },
        {},
        { 0x1F, 0x26 } },
    { "PUBREC",
        [] {
          return server_that_received(2);
        },
        [](const mqtt_properties *p) {
          return message_of(MQTT_PACKET_TYPE_PUBREC, ack_of(1, p));
        },
        {},
        { 0x1F, 0x26 } },
    { "PUBREL",
        [] {
          EndpointPtr server = server_awaiting_pubrec();
          must_decode(*server, hex("50 02 00 01"));
          return server;
        },
        [](const mqtt_properties *p) {
          return message_of(MQTT_PACKET_TYPE_PUBREL, ack_of(1, p));
        },
        {},
        { 0x1F, 0x26 } },
    { "PUBCOMP",
        [] {
          EndpointPtr server = server_awaiting_pubrel();
          must_decode(*server, hex("62 02 00 01"));
          return server;
        },
        [](const mqtt_properties *p) {
          return message_of(MQTT_PACKET_TYPE_PUBCOMP, ack_of(1, p));
        },
        {},
        { 0x1F, 0x26 } },
    { "SUBSCRIBE",
        [] {
          return connected_client(5);
        },
        [](const mqtt_properties *p) {
          return message_of(subscribe_of(1, p));
        },
        {},
        { 0x0B, 0x26 } },
    { "SUBACK",
        [] {
          EndpointPtr server = connected_server(5);
          must_decode(*server, hex("82 07 00 01 00 00 01 61 00"));
          return server;
        },
        [](const mqtt_properties *p) {
          return message_of(MQTT_PACKET_TYPE_SUBACK, suback_of(1, p));
        },
        {},
        { 0x1F, 0x26 } },
    { "UNSUBSCRIBE",
        [] {
          return connected_client(5);
        },
        [](const mqtt_properties *p) {
          return message_of(unsubscribe_of(1, p));
        },
        {},
        { 0x26 } },
    { "UNSUBACK",
        [] {
          EndpointPtr server = connected_server(5);
          must_decode(*server, hex("a2 06 00 01 00 00 01 61"));
          return server;
        },
        [](const mqtt_properties *p) {
          return message_of(MQTT_PACKET_TYPE_UNSUBACK, suback_of(1, p));
        },
        {},
        { 0x1F, 0x26 } },
    { "DISCONNECT",
        [] {
          return connected_client(5);
        },
        [](const mqtt_properties *p) {
          return message_of(MQTT_PACKET_TYPE_DISCONNECT, mqtt_reason_message{ 0x00, p });
        },
        {},
        { 0x11, 0x1C, 0x1F, 0x26 } },
    { "AUTH",
        [] {
          return challenged_client();
        },
        [](const mqtt_properties *p) {
          return message_of(MQTT_PACKET_TYPE_AUTH, mqtt_reason_message{ 0x18, p });
        },
        { 0x15 },
        { 0x15, 0x16, 0x1F, 0x26 } },
  };
}

struct MisplacedSend {
  Sender sender;
  uint8_t identifier;
};

std::vector<MisplacedSend> misplaced_sends() {
  std::vector<MisplacedSend> pairs;
  for (const Sender &sender : senders()) {
    for (const Property &property : PROPERTIES) {
      if (!allows(sender.allowed, property.identifier)) {
        pairs.push_back({ sender, property.identifier });
      }
    }
  }
  return pairs;
}

Sender sender_named(const std::string &name) {
  std::vector<Sender> all = senders();
  return *std::find_if(all.begin(), all.end(), [&name](const Sender &s) {
    return name == s.name;
  });
}

/* The bytes each sender writes with no properties, for the packets that always carry a Property Length. */
Bytes empty_encoding(const std::string &name) {
  if (name == "CONNECT") {
    return hex("10 13 00 04 4d 51 54 54 05 02 00 3c 00 00 06 63 6c 69 65 6e 74");
  }
  if (name == "Will Properties") {
    return hex("10 1a 00 04 4d 51 54 54 05 06 00 3c 00 00 06 63 6c 69 65 6e 74 00 00 01 77 00 01 78");
  }
  if (name == "CONNACK") {
    return hex("20 03 00 00 00");
  }
  if (name == "PUBLISH") {
    return hex("30 05 00 01 74 00 78");
  }
  if (name == "SUBSCRIBE") {
    return hex("82 07 00 01 00 00 01 61 00");
  }
  if (name == "SUBACK") {
    return hex("90 04 00 01 00 00");
  }
  if (name == "UNSUBSCRIBE") {
    return hex("a2 06 00 01 00 00 01 61");
  }
  if (name == "UNSUBACK") {
    return hex("b0 04 00 01 00 00");
  }
  return {};
}

/* Single-byte identifiers that the MQTT 5.0 Properties table does not define. */
std::vector<int> unknown_identifiers() {
  std::vector<int> identifiers;
  for (int identifier = 0; identifier < 0x80; identifier++) {
    bool known = std::any_of(PROPERTIES.begin(), PROPERTIES.end(), [identifier](const Property &p) {
      return p.identifier == identifier;
    });
    if (!known) {
      identifiers.push_back(identifier);
    }
  }
  return identifiers;
}

} // namespace

/**
 * PROPERTY LENGTH
 */

TEST_CASE("v5 properties: the decoder rejects a packet with no Property Length where one is required "
          "[MQTT-2.2.2-1]",
    "[v5][properties][decoder]") {
  struct Case {
    const char *name;
    Factory make;
    Bytes bytes;
    size_t consumed;
    Events events;
  };
  Case c = GENERATE(values<Case>({
      { "PUBLISH", a_connected_server, hex("30 03 00 01 74"), 4, { "publish_begin", "topic_name=\"t\"" } },
      { "CONNACK",
          [] {
            return client_after(connect_message(5));
          },
          hex("20 02 00 00"),
          3,
          { "connack_begin" } },
      { "SUBSCRIBE", a_connected_server, hex("82 02 00 01"), 3, { "subscribe_begin" } },
      { "SUBACK",
          [] {
            return client_awaiting_suback();
          },
          hex("90 02 00 01"),
          3,
          { "suback_begin" } },
      { "UNSUBSCRIBE", a_connected_server, hex("a2 02 00 01"), 3, { "unsubscribe_begin" } },
      { "UNSUBACK",
          [] {
            return client_awaiting_unsuback();
          },
          hex("b0 02 00 01"),
          3,
          { "unsuback_begin" } },
  }));

  /* A PINGREQ follows, so a decoder that reads past the packet fails the test. */
  Decoded result = decode_checked(c.make, c.bytes + hex("c0 00"));

  INFO(c.name);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == c.consumed);
  REQUIRE(result.events == c.events);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 properties: the decoder accepts an acknowledgement or DISCONNECT that omits the Property Length "
          "[MQTT-2.2.2-1]",
    "[v5][properties][decoder]") {
  struct Case {
    const char *name;
    Factory make;
    Bytes bytes;
    mqtt_result result;
    Events events;
  };
  Case c = GENERATE(values<Case>({
      { "PUBACK",
          [] {
            return server_awaiting_puback();
          },
          hex("40 03 00 01 91"),
          MQTT_RESULT_DONE,
          { "puback_begin", "puback_end packet_identifier=1 reason_code=0x91" } },
      { "PUBREC",
          [] {
            return server_awaiting_pubrec();
          },
          hex("50 03 00 01 91"),
          MQTT_RESULT_DONE,
          { "pubrec_begin", "pubrec_end packet_identifier=1 reason_code=0x91" } },
      { "PUBREL",
          [] {
            return server_awaiting_pubrel();
          },
          hex("62 03 00 01 92"),
          MQTT_RESULT_DONE,
          { "pubrel_begin", "pubrel_end packet_identifier=1 reason_code=0x92" } },
      { "PUBCOMP",
          [] {
            return server_awaiting_pubcomp();
          },
          hex("70 03 00 01 92"),
          MQTT_RESULT_DONE,
          { "pubcomp_begin", "pubcomp_end packet_identifier=1 reason_code=0x92" } },
      { "DISCONNECT",
          a_connected_server,
          hex("e0 01 04"),
          MQTT_RESULT_CLOSE_CONNECTION,
          { "disconnect_begin", "disconnect_end reason_code=0x04" } },
  }));

  Decoded result = decode_checked(c.make, c.bytes);

  INFO(c.name);
  REQUIRE(result.result == c.result);
  REQUIRE(result.consumed == c.bytes.size());
  REQUIRE(result.events == c.events);
}

TEST_CASE(
    "v5 properties: the encoder writes a Property Length of 0 for no properties [MQTT-2.2.2-1]", "[v5][properties][encoder]") {
  static const mqtt_properties empty{};
  /* The acknowledgements, DISCONNECT, and AUTH can omit the Property Length. Another test covers them. */
  Sender sender = GENERATE(filter(
      [](const Sender &s) {
        return !empty_encoding(s.name).empty();
      },
      from_range(senders())));
  const mqtt_properties *properties = GENERATE(static_cast<const mqtt_properties *>(nullptr), &empty);
  EndpointPtr from = sender.make();

  Encoded encoded = encode(*from, sender.message(properties));

  INFO(sender.name << (properties ? " with empty properties" : " with NULL properties"));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == empty_encoding(sender.name));
}

TEST_CASE("v5 properties: the encoder omits the Property Length of an acknowledgement or DISCONNECT with no "
          "properties [MQTT-2.2.2-1]",
    "[v5][properties][encoder]") {
  struct Case {
    const char *name;
    std::function<EndpointPtr()> make;
    mqtt_message message;
    Bytes expected;
  };
  Case c = GENERATE(values<Case>({
      { "PUBACK 0x00",
          [] {
            return server_that_received(1);
          },
          message_of(MQTT_PACKET_TYPE_PUBACK, mqtt_ack_message{ 1, 0x00, nullptr }),
          hex("40 02 00 01") },
      { "PUBACK 0x10",
          [] {
            return server_that_received(1);
          },
          message_of(MQTT_PACKET_TYPE_PUBACK, mqtt_ack_message{ 1, 0x10, nullptr }),
          hex("40 03 00 01 10") },
      { "PUBREC 0x10",
          [] {
            return server_that_received(2);
          },
          message_of(MQTT_PACKET_TYPE_PUBREC, mqtt_ack_message{ 1, 0x10, nullptr }),
          hex("50 03 00 01 10") },
      { "DISCONNECT 0x00",
          [] {
            return connected_client(5);
          },
          message_of(MQTT_PACKET_TYPE_DISCONNECT, mqtt_reason_message{ 0x00, nullptr }),
          hex("e0 00") },
      { "DISCONNECT 0x04",
          [] {
            return connected_client(5);
          },
          message_of(MQTT_PACKET_TYPE_DISCONNECT, mqtt_reason_message{ 0x04, nullptr }),
          hex("e0 01 04") },
  }));
  EndpointPtr from = c.make();

  Encoded encoded = encode(*from, c.message);

  INFO(c.name);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == c.expected);
}

TEST_CASE("v5 properties: the server rejects a Property Length longer than the rest of the packet", "[v5][properties][decoder]") {
  auto c = GENERATE(values<std::pair<const char *, size_t>>({
      { "30 04 00 01 74 05", 5 },
      { "30 06 00 01 74 05 01 01", 5 },
      { "30 07 00 01 74 80 01 01 01", 6 },
  }));

  Decoded result = decode_checked(a_connected_server, hex(c.first) + hex("c0 00"));

  /* The error is the last byte of the Property Length, before the properties_begin callback. */
  INFO(c.first);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == c.second);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"t\"" });
}

TEST_CASE("v5 properties: the server reads the bytes after the Property Length as the payload", "[v5][properties][decoder]") {
  auto c = GENERATE(values<std::pair<const char *, Events>>({
      { "30 0b 00 01 74 02 01 01 02 00 00 00 05",
          { "publish_begin",
              "topic_name=\"t\"",
              "publish_properties_begin length=2",
              "property payload_format_indicator=1",
              "payload=\"\\x02\\x00\\x00\\x00\\x05\"",
              PUBLISH_END } },
      { "30 07 00 01 74 00 23 00 01",
          { "publish_begin", "topic_name=\"t\"", "publish_properties_begin length=0", "payload=\"#\\x00\\x01\"", PUBLISH_END } },
  }));

  Decoded result = decode_checked(a_connected_server, hex(c.first));

  INFO(c.first);
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == c.second);
}

TEST_CASE("v5 properties: the server rejects a Property Length that ends inside a property", "[v5][properties][decoder]") {
  /* The Property Length is 3: the Reason String identifier and its length, which asks for 5 bytes. */
  Factory make = [] {
    return server_awaiting_puback();
  };
  Bytes bytes = hex("40 08 00 01 00 03 1f 00 05 61");

  Decoded result = decode_checked(make, bytes);

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 8);
  REQUIRE(result.events == Events{ "puback_begin", "puback_properties_begin length=3" });
}

TEST_CASE(
    "v5 properties: the server rejects a Property Length that ends after a property identifier", "[v5][properties][decoder]") {
  Factory make = [] {
    return server_awaiting_puback();
  };
  Bytes bytes = hex("40 08 00 01 00 01 1f 00 01 61");

  Decoded result = decode_checked(make, bytes);

  /* The specification does not fix the byte where the decoder notices, so the offset is not checked. */
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events == Events{ "puback_begin", "puback_properties_begin length=1" });
}

/**
 * PROPERTY IDENTIFIERS
 */

TEST_CASE("v5 properties: the server rejects an unknown property identifier as a Malformed Packet", "[v5][properties][decoder]") {
  int identifier = GENERATE(from_range(unknown_identifiers()));
  Bytes bytes = packet(0x30, str("t") + props(u8(static_cast<uint8_t>(identifier)) + hex("00 00 00 00")) + raw("x"));

  Decoded result = decode_checked(a_connected_server, bytes);

  INFO("identifier " << identifier);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 6);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"t\"", "publish_properties_begin length=5" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 properties: the client rejects an unknown property identifier in a DISCONNECT", "[v5][properties][decoder]") {
  int identifier = GENERATE(0x00, 0x04, 0x14, 0x20, 0x2B, 0x7F);
  Bytes bytes = packet(0xE0, u8(0x80) + props(u8(static_cast<uint8_t>(identifier)) + hex("00")));

  Decoded result = decode_checked(a_connected_client, bytes);

  INFO("identifier " << identifier);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 4);
  REQUIRE(result.events == Events{ "disconnect_begin", "disconnect_properties_begin length=2" });
}

TEST_CASE("v5 properties: the server rejects a property identifier of more than one byte", "[v5][properties][decoder]") {
  /* 128, 16383, and 16384 are unknown. 0x81 0x00, 0x8b 0x00, and 0xa6 0x00 are 1, 11, and 38 not in the fewest bytes. */
  Bytes identifier = GENERATE(hex("80 01"), hex("ff 7f"), hex("80 80 01"), hex("81 00"), hex("8b 00"), hex("a6 00"));
  Bytes properties = identifier + hex("00 01 61 00 01 62");
  Bytes bytes = packet(0x30, str("t") + props(properties) + raw("x"));

  Decoded result = decode_checked(a_connected_server, bytes);

  /* The specification does not fix the byte where the decoder notices, so the offset is not checked. */
  INFO("identifier " << to_hex(identifier));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.events ==
          Events{ "publish_begin", "topic_name=\"t\"", "publish_properties_begin length=" + std::to_string(properties.size()) });
}

/**
 * PROPERTIES PER PACKET TYPE
 */

TEST_CASE("v5 properties: the decoder rejects a property that the packet type does not allow", "[v5][properties][decoder]") {
  Misplaced c = GENERATE(from_range(misplaced_properties()));
  const Place &place = c.place;
  Bytes list = place.lead + c.property.bytes;
  Bytes rest = place.head + props(list) + place.tail;
  Bytes bytes = packet(place.first_byte, rest);
  size_t identifier_offset = 1 + vbi(static_cast<uint32_t>(rest.size())).size() + place.head.size() +
                             vbi(static_cast<uint32_t>(list.size())).size() + place.lead.size();
  Events expected = place.before;
  expected.push_back(place.properties_event + " length=" + std::to_string(list.size()));
  expected.insert(expected.end(), place.lead_events.begin(), place.lead_events.end());

  Decoded result = decode_checked(place.make, bytes);

  INFO(place.name << " with " << to_hex(c.property.bytes));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == identifier_offset);
  REQUIRE(result.events == expected);
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 properties: the server decodes every property that CONNECT allows", "[v5][properties][decoder]") {
  Bytes list = prop_u32(0x11, 10) + prop_str(0x15, "a") + prop_bin(0x16, raw("a")) + prop_byte(0x17, 1) + prop_byte(0x19, 1) +
               prop_u16(0x21, 10) + prop_u16(0x22, 10) + prop_user("a", "b") + prop_u32(0x27, 100);

  Decoded result = decode_checked(a_new_server, connect_v5(props(list), 0x02, str("c")));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=" + std::to_string(list.size()),
                               "property session_expiry_interval=10",
                               "property authentication_method=\"a\"",
                               "property authentication_data=\"a\"",
                               "property request_problem_information=1",
                               "property request_response_information=1",
                               "property receive_maximum=10",
                               "property topic_alias_maximum=10",
                               "property user_property=\"a\"=\"b\"",
                               "property maximum_packet_size=100",
                               "client_identifier=\"c\"",
                               "connect_end protocol_version=5 clean_start=1 will=0 will_qos=0 will_retain=0 "
                               "username=0 password=0 keep_alive=60" });
}

TEST_CASE("v5 properties: the server decodes every property that Will Properties allow", "[v5][properties][decoder]") {
  Bytes list = prop_byte(0x01, 1) + prop_u32(0x02, 10) + prop_str(0x03, "a") + prop_str(0x08, "a") + prop_bin(0x09, raw("a")) +
               prop_u32(0x18, 10) + prop_user("a", "b");

  Decoded result = decode_checked(a_new_server, connect_v5(props(), 0x06, str("c") + props(list) + str("w") + bin(raw("x"))));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connect_begin",
                               "connect_properties_begin length=0",
                               "client_identifier=\"c\"",
                               "will_properties_begin length=" + std::to_string(list.size()),
                               "property payload_format_indicator=1",
                               "property message_expiry_interval=10",
                               "property content_type=\"a\"",
                               "property response_topic=\"a\"",
                               "property correlation_data=\"a\"",
                               "property will_delay_interval=10",
                               "property user_property=\"a\"=\"b\"",
                               "will_topic=\"w\"",
                               "will_payload=\"x\"",
                               "connect_end protocol_version=5 clean_start=1 will=1 will_qos=0 will_retain=0 "
                               "username=0 password=0 keep_alive=60" });
}

TEST_CASE("v5 properties: the client decodes every property that CONNACK allows", "[v5][properties][decoder]") {
  /* The CONNECT has an empty Client Identifier, carries an Authentication Method, and asks for Response
     Information, so the CONNACK can carry all three answers. */
  Factory make = [] {
    static mqtt_properties properties{};
    properties = only({ 0x15, 0x19 });
    mqtt_connect_message connect = connect_message(5);
    connect.client_identifier = utf8("");
    connect.properties = &properties;
    return client_after(connect);
  };
  Bytes list = prop_u32(0x11, 10) + prop_str(0x12, "a") + prop_u16(0x13, 10) + prop_str(0x15, "a") + prop_bin(0x16, raw("a")) +
               prop_str(0x1A, "a") + prop_str(0x1F, "a") + prop_u16(0x21, 10) + prop_u16(0x22, 10) + prop_byte(0x24, 1) +
               prop_byte(0x25, 1) + prop_user("a", "b") + prop_u32(0x27, 100) + prop_byte(0x28, 1) + prop_byte(0x29, 1) +
               prop_byte(0x2A, 1);

  Decoded result = decode_checked(make, connack_v5(props(list)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "connack_begin",
                               "connack_properties_begin length=" + std::to_string(list.size()),
                               "property session_expiry_interval=10",
                               "property assigned_client_identifier=\"a\"",
                               "property server_keep_alive=10",
                               "property authentication_method=\"a\"",
                               "property authentication_data=\"a\"",
                               "property response_information=\"a\"",
                               "property reason_string=\"a\"",
                               "property receive_maximum=10",
                               "property topic_alias_maximum=10",
                               "property maximum_qos=1",
                               "property retain_available=1",
                               "property user_property=\"a\"=\"b\"",
                               "property maximum_packet_size=100",
                               "property wildcard_subscription_available=1",
                               "property subscription_identifier_available=1",
                               "property shared_subscription_available=1",
                               "connack_end session_present=0 reason_code=0x00" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v5 properties: the client decodes a Server Reference in a CONNACK and a DISCONNECT", "[v5][properties][decoder]") {
  auto c = GENERATE_COPY(values<std::tuple<const char *, Factory, Bytes, Events>>({
      { "CONNACK",
          [] {
            return client_after(connect_message(5));
          },
          connack_v5(props(prop_str(0x1C, "a")), 0, 0x9C),
          { "connack_begin",
              "connack_properties_begin length=4",
              "property server_reference=\"a\"",
              "connack_end session_present=0 reason_code=0x9c" } },
      { "DISCONNECT",
          a_connected_client,
          packet(0xE0, u8(0x9D) + props(prop_str(0x1C, "a"))),
          { "disconnect_begin",
              "disconnect_properties_begin length=4",
              "property server_reference=\"a\"",
              "disconnect_end reason_code=0x9d" } },
  }));

  Decoded result = decode_checked(std::get<1>(c), std::get<2>(c));

  INFO(std::get<0>(c));
  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.events == std::get<3>(c));
}

TEST_CASE("v5 properties: the client decodes every property that PUBLISH allows", "[v5][properties][decoder]") {
  /* The CONNECT announces a Topic Alias Maximum, so the server can send a Topic Alias. */
  Factory make = [] {
    static mqtt_properties properties{};
    properties = only({ 0x22 });
    mqtt_connect_message connect = connect_message(5);
    connect.properties = &properties;
    return connected_client(connect, connack_v5());
  };
  Bytes list = prop_byte(0x01, 1) + prop_u32(0x02, 10) + prop_str(0x03, "a") + prop_str(0x08, "a") + prop_bin(0x09, raw("a")) +
               prop_vbi(0x0B, 1) + prop_u16(0x23, 1) + prop_user("a", "b");

  Decoded result = decode_checked(make, packet(0x30, str("t") + props(list) + raw("x")));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"t\"",
                               "publish_properties_begin length=" + std::to_string(list.size()),
                               "property payload_format_indicator=1",
                               "property message_expiry_interval=10",
                               "property content_type=\"a\"",
                               "property response_topic=\"a\"",
                               "property correlation_data=\"a\"",
                               "property subscription_identifier=1",
                               "property topic_alias=1",
                               "property user_property=\"a\"=\"b\"",
                               "payload=\"x\"",
                               PUBLISH_END });
}

TEST_CASE("v5 properties: the decoder accepts a Reason String and a User Property in each packet that allows them",
    "[v5][properties][decoder]") {
  struct Case {
    const char *name;
    Factory make;
    uint8_t first_byte;
    Bytes head;
    Bytes tail;
    Events before;
    std::string properties_event;
    Events after;
    mqtt_result result;
  };
  Case c = GENERATE(values<Case>({
      { "PUBACK",
          [] {
            return server_awaiting_puback();
          },
          0x40,
          u16(1) + u8(0),
          {},
          { "puback_begin" },
          "puback_properties_begin",
          { "puback_end packet_identifier=1 reason_code=0x00" },
          MQTT_RESULT_DONE },
      { "PUBREC",
          [] {
            return server_awaiting_pubrec();
          },
          0x50,
          u16(1) + u8(0),
          {},
          { "pubrec_begin" },
          "pubrec_properties_begin",
          { "pubrec_end packet_identifier=1 reason_code=0x00" },
          MQTT_RESULT_DONE },
      { "PUBREL",
          [] {
            return server_awaiting_pubrel();
          },
          0x62,
          u16(1) + u8(0),
          {},
          { "pubrel_begin" },
          "pubrel_properties_begin",
          { "pubrel_end packet_identifier=1 reason_code=0x00" },
          MQTT_RESULT_DONE },
      { "PUBCOMP",
          [] {
            return server_awaiting_pubcomp();
          },
          0x70,
          u16(1) + u8(0),
          {},
          { "pubcomp_begin" },
          "pubcomp_properties_begin",
          { "pubcomp_end packet_identifier=1 reason_code=0x00" },
          MQTT_RESULT_DONE },
      { "SUBACK",
          [] {
            return client_awaiting_suback();
          },
          0x90,
          u16(1),
          u8(0),
          { "suback_begin" },
          "suback_properties_begin",
          { "reason_code=0x00", "suback_end packet_identifier=1" },
          MQTT_RESULT_DONE },
      { "UNSUBACK",
          [] {
            return client_awaiting_unsuback();
          },
          0xB0,
          u16(1),
          u8(0),
          { "unsuback_begin" },
          "unsuback_properties_begin",
          { "reason_code=0x00", "unsuback_end packet_identifier=1" },
          MQTT_RESULT_DONE },
      { "DISCONNECT",
          a_connected_server,
          0xE0,
          u8(0),
          {},
          { "disconnect_begin" },
          "disconnect_properties_begin",
          { "disconnect_end reason_code=0x00" },
          MQTT_RESULT_CLOSE_CONNECTION },
  }));
  Bytes list = prop_str(0x1F, "a") + prop_user("a", "b");
  Events expected = c.before;
  expected.push_back(c.properties_event + " length=" + std::to_string(list.size()));
  expected.push_back("property reason_string=\"a\"");
  expected.push_back("property user_property=\"a\"=\"b\"");
  expected.insert(expected.end(), c.after.begin(), c.after.end());

  Decoded result = decode_checked(c.make, packet(c.first_byte, c.head + props(list) + c.tail));

  INFO(c.name);
  REQUIRE(result.result == c.result);
  REQUIRE(result.events == expected);
}

TEST_CASE("v5 properties: the server decodes the properties that SUBSCRIBE and UNSUBSCRIBE allow", "[v5][properties][decoder]") {
  Bytes subscribe = packet(0x82, u16(1) + props(prop_vbi(0x0B, 5) + prop_user("a", "b")) + str("a") + u8(0));
  Bytes unsubscribe = packet(0xA2, u16(2) + props(prop_user("a", "b")) + str("a"));

  Decoded result = decode_checked(a_connected_server, subscribe + unsubscribe);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "subscribe_begin",
                               "subscribe_properties_begin length=9",
                               "property subscription_identifier=5",
                               "property user_property=\"a\"=\"b\"",
                               "topic_filter=\"a\"",
                               "subscription_options qos=0 no_local=0 retain_as_published=0 retain_handling=0",
                               "subscribe_end packet_identifier=1",
                               "unsubscribe_begin",
                               "unsubscribe_properties_begin length=7",
                               "property user_property=\"a\"=\"b\"",
                               "topic_filter=\"a\"",
                               "unsubscribe_end packet_identifier=2" });
}

TEST_CASE("v5 properties: the server decodes every property that AUTH allows", "[v5][properties][decoder]") {
  Factory make = [] {
    return challenging_server();
  };
  Bytes list = prop_str(0x15, "a") + prop_bin(0x16, raw("a")) + prop_str(0x1F, "a") + prop_user("a", "b");

  Decoded result = decode_checked(make, packet(0xF0, u8(0x18) + props(list)));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "auth_begin",
                               "auth_properties_begin length=" + std::to_string(list.size()),
                               "property authentication_method=\"a\"",
                               "property authentication_data=\"a\"",
                               "property reason_string=\"a\"",
                               "property user_property=\"a\"=\"b\"",
                               "auth_end reason_code=0x18" });
}

TEST_CASE("v5 properties: the server decodes a Session Expiry Interval in a DISCONNECT", "[v5][properties][decoder]") {
  /* The CONNECT has a non-zero Session Expiry Interval, so the client can change it. */
  Factory make = [] {
    return connected_server(connect_v5(props(prop_u32(0x11, 10))), connack_message());
  };

  Decoded result = decode_checked(make, packet(0xE0, u8(0) + props(prop_u32(0x11, 20))));

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.events == Events{ "disconnect_begin",
                               "disconnect_properties_begin length=5",
                               "property session_expiry_interval=20",
                               "disconnect_end reason_code=0x00" });
}

TEST_CASE("v5 properties: the encoder refuses a property that the packet type does not allow", "[v5][properties][encoder]") {
  MisplacedSend c = GENERATE(from_range(misplaced_sends()));
  std::vector<uint8_t> identifiers = c.sender.required;
  identifiers.push_back(c.identifier);
  mqtt_properties properties = only(identifiers);
  EndpointPtr from = c.sender.make();
  mqtt_codec_connection_state state = from->codec.connection_state;

  Encoded encoded = encode(*from, c.sender.message(&properties));

  INFO(c.sender.name << " with property " << int(c.identifier));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(from->codec.connection_state == state);
}

TEST_CASE(
    "v5 properties: the client encodes every property that PUBLISH allows from a client, in order", "[v5][properties][encoder]") {
  mqtt_properties properties = only({ 0x01, 0x02, 0x03, 0x08, 0x09, 0x26 });
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message_of(publish_of(0, 0, &properties)));

  Bytes list = prop_byte(0x01, 1) + prop_u32(0x02, 10) + prop_str(0x03, "a") + prop_str(0x08, "a") + prop_bin(0x09, raw("a")) +
               prop_user("a", "b");
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0x30, str("t") + props(list) + raw("x")));
}

TEST_CASE("v5 properties: the server encodes the CONNACK properties that need no other CONNECT property, in order",
    "[v5][properties][encoder]") {
  mqtt_properties properties = only({ 0x11, 0x12, 0x13, 0x1F, 0x21, 0x22, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A });
  mqtt_connack_message connack = connack_message();
  connack.properties = &properties;
  /* An empty Client Identifier, so the server assigns one. */
  EndpointPtr server = server_after(connect_v5(props(), 0x02, str("")));

  Encoded encoded = encode(*server, message_of(connack));

  Bytes list = prop_u32(0x11, 10) + prop_str(0x12, "a") + prop_u16(0x13, 10) + prop_str(0x1F, "a") + prop_u16(0x21, 10) +
               prop_u16(0x22, 10) + prop_byte(0x24, 1) + prop_byte(0x25, 1) + prop_user("a", "b") + prop_u32(0x27, 100) +
               prop_byte(0x28, 1) + prop_byte(0x29, 1) + prop_byte(0x2A, 1);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == packet(0x20, hex("00 00") + props(list)));
}

TEST_CASE("v5 properties: the encoder writes a Reason String and a User Property in each packet that allows them",
    "[v5][properties][encoder]") {
  static const mqtt_properties properties = only({ 0x1F, 0x26 });
  Sender sender = GENERATE(filter(
      [](const Sender &s) {
        return allows(s.allowed, 0x1F) && s.allowed.size() == 2;
      },
      from_range(senders())));
  Bytes list = prop_str(0x1F, "a") + prop_user("a", "b");
  std::string name = sender.name;
  Bytes expected = name == "PUBACK"    ? packet(0x40, u16(1) + u8(0) + props(list))
                   : name == "PUBREC"  ? packet(0x50, u16(1) + u8(0) + props(list))
                   : name == "PUBREL"  ? packet(0x62, u16(1) + u8(0) + props(list))
                   : name == "PUBCOMP" ? packet(0x70, u16(1) + u8(0) + props(list))
                   : name == "SUBACK"  ? packet(0x90, u16(1) + props(list) + u8(0))
                                       : packet(0xB0, u16(1) + props(list) + u8(0));
  EndpointPtr from = sender.make();

  Encoded encoded = encode(*from, sender.message(&properties));

  INFO(sender.name);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == expected);
}

TEST_CASE("v5 properties: the client encodes the properties that SUBSCRIBE, UNSUBSCRIBE, DISCONNECT, and AUTH "
          "allow",
    "[v5][properties][encoder]") {
  struct Case {
    const char *name;
    std::vector<uint8_t> identifiers;
    Bytes expected;
  };
  Bytes user = prop_user("a", "b");
  Case c = GENERATE_COPY(values<Case>({
      { "SUBSCRIBE", { 0x0B, 0x26 }, packet(0x82, u16(1) + props(prop_vbi(0x0B, 1) + user) + str("a") + u8(0)) },
      { "UNSUBSCRIBE", { 0x26 }, packet(0xA2, u16(1) + props(user) + str("a")) },
      { "DISCONNECT", { 0x1F, 0x26 }, packet(0xE0, u8(0) + props(prop_str(0x1F, "a") + user)) },
      { "AUTH",
          { 0x15, 0x16, 0x1F, 0x26 },
          packet(0xF0, u8(0x18) + props(prop_str(0x15, "a") + prop_bin(0x16, raw("a")) + prop_str(0x1F, "a") + user)) },
  }));
  Sender sender = sender_named(c.name);
  mqtt_properties properties = only(c.identifiers);
  EndpointPtr from = sender.make();

  Encoded encoded = encode(*from, sender.message(&properties));

  INFO(c.name);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == c.expected);
}

/**
 * REPEATED PROPERTIES
 */

TEST_CASE("v5 properties: the server rejects a Reason String repeated in a PUBACK", "[v5][properties][decoder]") {
  Factory make = [] {
    return server_awaiting_puback();
  };
  Bytes list = prop_str(0x1F, "a") + prop_str(0x1F, "b");

  Decoded result = decode_checked(make, packet(0x40, u16(1) + u8(0) + props(list)));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 10);
  REQUIRE(result.events == Events{ "puback_begin", "puback_properties_begin length=8", "property reason_string=\"a\"" });
}

TEST_CASE("v5 properties: the decoder accepts repeated User Properties and PUBLISH Subscription Identifiers",
    "[v5][properties][decoder]") {
  Bytes list = prop_vbi(0x0B, 1) + prop_user("a", "1") + prop_vbi(0x0B, 2) + prop_user("a", "2");

  Decoded result = decode_checked(a_connected_client, packet(0x30, str("t") + props(list) + raw("x")));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"t\"",
                               "publish_properties_begin length=" + std::to_string(list.size()),
                               "property subscription_identifier=1",
                               "property user_property=\"a\"=\"1\"",
                               "property subscription_identifier=2",
                               "property user_property=\"a\"=\"2\"",
                               "payload=\"x\"",
                               PUBLISH_END });
}

/**
 * PACKET IDENTIFIER
 */

TEST_CASE("v5 packet identifier: the decoder reads the byte after a QoS 0 Topic Name as the Property Length "
          "[MQTT-2.2.1-2]",
    "[v5][packet_identifier][decoder]") {
  Factory make = GENERATE_COPY(a_connected_server, a_connected_client);

  Decoded result = decode_checked(make, hex("30 07 00 01 74 02 01 01 78"));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"t\"",
                               "publish_properties_begin length=2",
                               "property payload_format_indicator=1",
                               "payload=\"x\"",
                               PUBLISH_END });
}

TEST_CASE("v5 packet identifier: the encoder writes no Packet Identifier in a QoS 0 PUBLISH [MQTT-2.2.1-2]",
    "[v5][packet_identifier][encoder]") {
  bool from_client = GENERATE(true, false);
  EndpointPtr from = from_client ? connected_client(5) : connected_server(5);

  Encoded encoded = encode(*from, message_of(publish_of(0, 0x1234)));

  INFO((from_client ? "client" : "server"));
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("30 05 00 01 74 00 78"));
}

TEST_CASE("v5 packet identifier: the server decodes Packet Identifiers 1 and 65535 in a client PUBLISH, SUBSCRIBE, "
          "and UNSUBSCRIBE [MQTT-2.2.1-3]",
    "[v5][packet_identifier][decoder]") {
  mqtt_int2 identifier = GENERATE(mqtt_int2{ 1 }, mqtt_int2{ 65535 });
  std::string id = std::to_string(identifier);
  Bytes bytes = publish_bytes(0x32, identifier) + publish_bytes(0x34, identifier) +
                packet(0x82, u16(identifier) + props() + str("a") + u8(0)) + packet(0xA2, u16(identifier) + props() + str("a"));

  Decoded result = decode_checked(a_connected_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ "publish_begin",
                               "topic_name=\"t\"",
                               "publish_properties_begin length=0",
                               "payload=\"x\"",
                               "publish_end dup=0 qos=1 retain=0 packet_identifier=" + id,
                               "publish_begin",
                               "topic_name=\"t\"",
                               "publish_properties_begin length=0",
                               "payload=\"x\"",
                               "publish_end dup=0 qos=2 retain=0 packet_identifier=" + id,
                               "subscribe_begin",
                               "subscribe_properties_begin length=0",
                               "topic_filter=\"a\"",
                               "subscription_options qos=0 no_local=0 retain_as_published=0 retain_handling=0",
                               "subscribe_end packet_identifier=" + id,
                               "unsubscribe_begin",
                               "unsubscribe_properties_begin length=0",
                               "topic_filter=\"a\"",
                               "unsubscribe_end packet_identifier=" + id });
}

TEST_CASE("v5 packet identifier: the server rejects Packet Identifier 0 in a client PUBLISH, SUBSCRIBE, or "
          "UNSUBSCRIBE [MQTT-2.2.1-3]",
    "[v5][packet_identifier][decoder]") {
  auto c = GENERATE(values<std::tuple<const char *, Bytes, size_t, Events>>({
      { "PUBLISH QoS 1", publish_bytes(0x32, 0), 6, { "publish_begin", "topic_name=\"t\"" } },
      { "PUBLISH QoS 2", publish_bytes(0x34, 0), 6, { "publish_begin", "topic_name=\"t\"" } },
      { "SUBSCRIBE", packet(0x82, u16(0) + props() + str("a") + u8(0)), 3, { "subscribe_begin" } },
      { "UNSUBSCRIBE", packet(0xA2, u16(0) + props() + str("a")), 3, { "unsubscribe_begin" } },
  }));

  Decoded result = decode_checked(a_connected_server, std::get<1>(c));

  INFO(std::get<0>(c));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == std::get<2>(c));
  REQUIRE(result.events == std::get<3>(c));
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v5 packet identifier: the client cannot encode Packet Identifier 0 in a PUBLISH, SUBSCRIBE, or "
          "UNSUBSCRIBE [MQTT-2.2.1-3]",
    "[v5][packet_identifier][encoder]") {
  int kind = GENERATE(1, 2, 3, 4);
  mqtt_message message = kind == 1   ? message_of(publish_of(1, 0))
                         : kind == 2 ? message_of(publish_of(2, 0))
                         : kind == 3 ? message_of(subscribe_of(0))
                                     : message_of(unsubscribe_of(0));
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message);

  INFO("message " << kind);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(client->codec.send_quota == 65535);
}

TEST_CASE(
    "v5 packet identifier: the client encodes non-zero Packet Identifiers [MQTT-2.2.1-3]", "[v5][packet_identifier][encoder]") {
  int kind = GENERATE(1, 2, 3);
  mqtt_message message = kind == 1   ? message_of(publish_of(1, 65535))
                         : kind == 2 ? message_of(subscribe_of(65535))
                                     : message_of(unsubscribe_of(1));
  Bytes expected = kind == 1   ? hex("32 07 00 01 74 ff ff 00 78")
                   : kind == 2 ? hex("82 07 ff ff 00 00 01 61 00")
                               : hex("a2 06 00 01 00 00 01 61");
  EndpointPtr client = connected_client(5);

  Encoded encoded = encode(*client, message);

  INFO("message " << kind);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == expected);
}

TEST_CASE("v5 packet identifier: the client rejects Packet Identifier 0 in a server PUBLISH [MQTT-2.2.1-4]",
    "[v5][packet_identifier][decoder]") {
  uint8_t first_byte = static_cast<uint8_t>(GENERATE(0x32, 0x34));

  Decoded result = decode_checked(a_connected_client, publish_bytes(first_byte, 0));

  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 6);
  REQUIRE(result.events == Events{ "publish_begin", "topic_name=\"t\"" });
}

TEST_CASE("v5 packet identifier: the client decodes Packet Identifier 65535 in a server PUBLISH [MQTT-2.2.1-4]",
    "[v5][packet_identifier][decoder]") {
  Decoded result = decode_checked(a_connected_client, publish_bytes(0x32, 65535));

  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events.back() == "publish_end dup=0 qos=1 retain=0 packet_identifier=65535");
}

TEST_CASE("v5 packet identifier: the server cannot encode Packet Identifier 0 in a QoS 1 or QoS 2 PUBLISH "
          "[MQTT-2.2.1-4]",
    "[v5][packet_identifier][encoder]") {
  unsigned qos = GENERATE(1u, 2u);
  EndpointPtr server = connected_server(5);

  Encoded encoded = encode(*server, message_of(publish_of(qos, 0)));

  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(server->codec.send_quota == 65535);
}

TEST_CASE("v5 packet identifier: the server encodes a non-zero Packet Identifier in a QoS 2 PUBLISH [MQTT-2.2.1-4]",
    "[v5][packet_identifier][encoder]") {
  EndpointPtr server = connected_server(5);

  Encoded encoded = encode(*server, message_of(publish_of(2, 0x0102)));

  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  REQUIRE(encoded.bytes == hex("34 07 00 01 74 01 02 00 78"));
}

TEST_CASE("v5 packet identifier: the server rejects Packet Identifier 0 in a PUBACK, PUBREC, PUBREL, or PUBCOMP "
          "[MQTT-2.2.1-5]",
    "[v5][packet_identifier][decoder]") {
  auto c = GENERATE_COPY(values<std::tuple<const char *, Factory, uint8_t, std::string>>({
      { "PUBACK",
          [] {
            return server_awaiting_puback();
          },
          0x40,
          "puback_begin" },
      { "PUBREC",
          [] {
            return server_awaiting_pubrec();
          },
          0x50,
          "pubrec_begin" },
      { "PUBREL",
          [] {
            return server_awaiting_pubrel();
          },
          0x62,
          "pubrel_begin" },
      { "PUBCOMP",
          [] {
            return server_awaiting_pubcomp();
          },
          0x70,
          "pubcomp_begin" },
  }));
  Bytes rest = GENERATE(hex("00 00"), hex("00 00 00"), hex("00 00 00 00"));

  Decoded result = decode_checked(std::get<1>(c), packet(std::get<2>(c), rest));

  INFO(std::get<0>(c) << " " << to_hex(rest));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ std::get<3>(c) });
}

TEST_CASE("v5 packet identifier: the server decodes Packet Identifier 65535 in a PUBACK, PUBREC, PUBREL, and "
          "PUBCOMP [MQTT-2.2.1-5]",
    "[v5][packet_identifier][decoder]") {
  auto c = GENERATE_COPY(values<std::tuple<const char *, Factory, uint8_t, std::string>>({
      { "PUBACK",
          [] {
            return server_awaiting_puback(65535);
          },
          0x40,
          "puback" },
      { "PUBREC",
          [] {
            return server_awaiting_pubrec(65535);
          },
          0x50,
          "pubrec" },
      { "PUBREL",
          [] {
            return server_awaiting_pubrel(65535);
          },
          0x62,
          "pubrel" },
      { "PUBCOMP",
          [] {
            return server_awaiting_pubcomp(65535);
          },
          0x70,
          "pubcomp" },
  }));
  const std::string &name = std::get<3>(c);

  Decoded result = decode_checked(std::get<1>(c), packet(std::get<2>(c), hex("ff ff")));

  INFO(std::get<0>(c));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == Events{ name + "_begin", name + "_end packet_identifier=65535 reason_code=0x00" });
}

TEST_CASE("v5 packet identifier: the encoder cannot send Packet Identifier 0 in a PUBACK, PUBREC, PUBREL, or "
          "PUBCOMP [MQTT-2.2.1-5]",
    "[v5][packet_identifier][encoder]") {
  Sender sender = GENERATE(filter(
      [](const Sender &s) {
        std::string name = s.name;
        return name == "PUBACK" || name == "PUBREC" || name == "PUBREL" || name == "PUBCOMP";
      },
      from_range(senders())));
  EndpointPtr from = sender.make();
  mqtt_message message = sender.message(nullptr);
  message.body.puback.packet_identifier = 0;

  Encoded encoded = encode(*from, message);

  INFO(sender.name);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v5 packet identifier: the client rejects Packet Identifier 0 in a SUBACK or UNSUBACK [MQTT-2.2.1-6]",
    "[v5][packet_identifier][decoder]") {
  auto c = GENERATE_COPY(values<std::tuple<const char *, Factory, Bytes, std::string>>({
      { "SUBACK",
          [] {
            return client_awaiting_suback();
          },
          hex("90 04 00 00 00 00"),
          "suback_begin" },
      { "UNSUBACK",
          [] {
            return client_awaiting_unsuback();
          },
          hex("b0 04 00 00 00 00"),
          "unsuback_begin" },
  }));

  Decoded result = decode_checked(std::get<1>(c), std::get<2>(c));

  INFO(std::get<0>(c));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 3);
  REQUIRE(result.events == Events{ std::get<3>(c) });
}

TEST_CASE("v5 packet identifier: the client decodes Packet Identifier 65535 in a SUBACK and UNSUBACK [MQTT-2.2.1-6]",
    "[v5][packet_identifier][decoder]") {
  auto c = GENERATE_COPY(values<std::tuple<const char *, Factory, Bytes, Events>>({
      { "SUBACK",
          [] {
            return client_awaiting_suback(65535);
          },
          hex("90 04 ff ff 00 00"),
          { "suback_begin", "suback_properties_begin length=0", "reason_code=0x00", "suback_end packet_identifier=65535" } },
      { "UNSUBACK",
          [] {
            return client_awaiting_unsuback(65535);
          },
          hex("b0 04 ff ff 00 00"),
          { "unsuback_begin",
              "unsuback_properties_begin length=0",
              "reason_code=0x00",
              "unsuback_end packet_identifier=65535" } },
  }));

  Decoded result = decode_checked(std::get<1>(c), std::get<2>(c));

  INFO(std::get<0>(c));
  REQUIRE(result.result == MQTT_RESULT_DONE);
  REQUIRE(result.events == std::get<3>(c));
}

TEST_CASE("v5 packet identifier: the server cannot encode Packet Identifier 0 in a SUBACK or UNSUBACK "
          "[MQTT-2.2.1-6]",
    "[v5][packet_identifier][encoder]") {
  Sender sender = GENERATE(filter(
      [](const Sender &s) {
        std::string name = s.name;
        return name == "SUBACK" || name == "UNSUBACK";
      },
      from_range(senders())));
  EndpointPtr from = sender.make();
  mqtt_message message = sender.message(nullptr);
  message.body.suback.packet_identifier = 0;

  Encoded encoded = encode(*from, message);

  INFO(sender.name);
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}
