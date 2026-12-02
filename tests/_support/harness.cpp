#include "harness.h"

#include <catch_amalgamated.hpp>

#include <cstdio>

Endpoint::Endpoint(mqtt_codec_mode mode, const std::function<void(mqtt_codec_settings &)> &configure) {
  mqtt_codec_settings_init(&settings);
  Recorder::install(settings);
  if (configure) {
    configure(settings);
  }
  mqtt_codec_init(&codec, mode, &settings, &recorder);
}

bool operator==(const Decoded &left, const Decoded &right) {
  return left.result == right.result && left.reason_code == right.reason_code &&
         left.reason_string == right.reason_string && left.events == right.events &&
         left.consumed == right.consumed && left.state == right.state;
}

std::string reason_hex(int reason_code) {
  char buffer[8];
  std::snprintf(buffer, sizeof(buffer), "0x%02x", reason_code & 0xFF);
  return buffer;
}

std::ostream &operator<<(std::ostream &stream, const Decoded &d) {
  stream << "{ result=" << d.result << " reason_code=" << reason_hex(d.reason_code) << " reason_string=\""
         << d.reason_string << "\" consumed=" << d.consumed << " state=" << d.state << " events=[";
  for (size_t i = 0; i < d.events.size(); i++) {
    stream << (i ? ", " : "") << d.events[i];
  }
  return stream << "] }";
}

std::ostream &operator<<(std::ostream &stream, const Encoded &e) {
  return stream << "{ result=" << e.result << " reason_code=" << reason_hex(e.reason_code) << " bytes=["
                << to_hex(e.bytes) << "] }";
}

namespace {

/* Decodes the chunks in order on one endpoint, and checks that the result sticks after it stops. */
Decoded run(Endpoint &endpoint, const std::vector<Bytes> &chunks) {
  Decoded decoded;
  size_t start = endpoint.recorder.events.size();
  size_t offset = 0;
  bool stopped = false;
  for (const Bytes &chunk : chunks) {
    mqtt_result result = mqtt_codec_decode(&endpoint.codec, chunk.data(), chunk.size());
    if (stopped) {
      CHECK(result == decoded.result);
      CHECK(endpoint.codec.decoder.data_parsed == 0);
      continue;
    }
    decoded.result = result;
    offset += endpoint.codec.decoder.data_parsed;
    if (result != MQTT_RESULT_DONE) {
      stopped = true;
    }
  }
  decoded.consumed = offset;
  decoded.events.assign(endpoint.recorder.events.begin() + static_cast<long>(start), endpoint.recorder.events.end());
  if (decoded.result == MQTT_RESULT_ERROR) {
    decoded.reason_code = endpoint.codec.decoder.reason_code;
    const mqtt_utf8_string &reason = endpoint.codec.decoder.reason_string;
    if (reason.data) {
      decoded.reason_string.assign(reinterpret_cast<const char *>(reason.data), reason.length);
    }
  }
  decoded.state = endpoint.codec.connection_state;
  return decoded;
}

/* Split points to try. Long inputs use a sample, so the suite stays fast. */
std::vector<size_t> split_points(size_t size) {
  std::vector<size_t> points;
  for (size_t i = 1; i < size; i++) {
    if (size <= 512 || i <= 64 || i >= size - 64 || i % 97 == 0) {
      points.push_back(i);
    }
  }
  return points;
}

} // namespace

Decoded decode(Endpoint &endpoint, const Bytes &bytes) {
  return run(endpoint, { bytes });
}

Decoded decode_checked(const Factory &make, const Bytes &bytes) {
  EndpointPtr whole_endpoint = make();
  Decoded whole = run(*whole_endpoint, { bytes });
  for (size_t point : split_points(bytes.size())) {
    EndpointPtr endpoint = make();
    Decoded split = run(*endpoint,
        { Bytes(bytes.begin(), bytes.begin() + static_cast<long>(point)),
            Bytes(bytes.begin() + static_cast<long>(point), bytes.end()) });
    INFO("split after byte " << point << " of " << bytes.size());
    CHECK(split == whole);
  }
  if (bytes.size() > 1 && bytes.size() <= 4096) {
    EndpointPtr endpoint = make();
    std::vector<Bytes> singles;
    for (uint8_t byte : bytes) {
      singles.push_back({ byte });
    }
    INFO("one call per byte");
    CHECK(run(*endpoint, singles) == whole);
  }
  return whole;
}

Encoded encode(Endpoint &endpoint, const mqtt_message &message) {
  Encoded encoded;
  size_t length = 0;
  mqtt_result result = mqtt_codec_encode(&endpoint.codec, &message, nullptr, 0, &length);
  if (result == MQTT_RESULT_ERROR) {
    encoded.result = result;
    encoded.reason_code = endpoint.codec.encoder.reason_code;
    return encoded;
  }
  REQUIRE(result == MQTT_RESULT_BUFFER_TOO_SMALL);
  encoded.bytes.resize(length);
  size_t written = 0;
  encoded.result = mqtt_codec_encode(&endpoint.codec, &message, encoded.bytes.data(), length, &written);
  if (encoded.result == MQTT_RESULT_ERROR) {
    encoded.reason_code = endpoint.codec.encoder.reason_code;
    encoded.bytes.clear();
    return encoded;
  }
  CHECK(written == length);
  return encoded;
}

EndpointPtr new_server(const Configure &configure) {
  return EndpointPtr(new Endpoint(MQTT_CODEC_MODE_SERVER, configure));
}

EndpointPtr new_client(const Configure &configure) {
  return EndpointPtr(new Endpoint(MQTT_CODEC_MODE_CLIENT, configure));
}

EndpointPtr server_after(const Bytes &connect, const Configure &configure) {
  EndpointPtr server = new_server(configure);
  Decoded decoded = decode(*server, connect);
  INFO("setup: the server decodes the CONNECT " << decoded);
  REQUIRE(decoded.result == MQTT_RESULT_DONE);
  server->recorder.events.clear();
  return server;
}

EndpointPtr connected_server(const Bytes &connect, const mqtt_connack_message &connack, const Configure &configure) {
  EndpointPtr server = server_after(connect, configure);
  Encoded encoded = encode(*server, message_of(connack));
  INFO("setup: the server encodes the CONNACK " << encoded);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  return server;
}

EndpointPtr connected_server(uint8_t version, const Configure &configure) {
  return connected_server(version == 5 ? connect_v5() : connect_v311(), connack_message(), configure);
}

EndpointPtr client_after(const mqtt_connect_message &connect, const Configure &configure) {
  EndpointPtr client = new_client(configure);
  Encoded encoded = encode(*client, message_of(connect));
  INFO("setup: the client encodes the CONNECT " << encoded);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  return client;
}

EndpointPtr connected_client(const mqtt_connect_message &connect, const Bytes &connack, const Configure &configure) {
  EndpointPtr client = client_after(connect, configure);
  Decoded decoded = decode(*client, connack);
  INFO("setup: the client decodes the CONNACK " << decoded);
  REQUIRE(decoded.result == MQTT_RESULT_DONE);
  client->recorder.events.clear();
  return client;
}

EndpointPtr connected_client(uint8_t version, const Configure &configure) {
  return connected_client(connect_message(version), version == 5 ? connack_v5() : connack_v311(), configure);
}

Pair connected_pair(const mqtt_connect_message &connect,
    const mqtt_connack_message &connack,
    const Configure &client_configure,
    const Configure &server_configure) {
  Pair pair{ new_client(client_configure), new_server(server_configure) };
  Decoded connected = send(*pair.client, *pair.server, message_of(connect));
  INFO("setup: the server decodes the CONNECT " << connected);
  REQUIRE(connected.result == MQTT_RESULT_DONE);
  Decoded acknowledged = send(*pair.server, *pair.client, message_of(connack));
  INFO("setup: the client decodes the CONNACK " << acknowledged);
  REQUIRE(acknowledged.result == MQTT_RESULT_DONE);
  pair.client->recorder.events.clear();
  pair.server->recorder.events.clear();
  return pair;
}

Pair connected_pair(uint8_t version) {
  return connected_pair(connect_message(version), connack_message());
}

Decoded send(Endpoint &from, Endpoint &to, const mqtt_message &message) {
  Encoded encoded = encode(from, message);
  INFO("send: encode " << encoded);
  REQUIRE(encoded.result == MQTT_RESULT_DONE);
  return decode(to, encoded.bytes);
}

Bytes connect_v5(const Bytes &properties, uint8_t flags, const Bytes &payload) {
  return packet(0x10, str("MQTT") + u8(5) + u8(flags) + u16(60) + properties + payload);
}

Bytes connect_v311(uint8_t flags, const Bytes &payload) {
  return packet(0x10, str("MQTT") + u8(4) + u8(flags) + u16(60) + payload);
}

Bytes connack_v5(const Bytes &properties, uint8_t session_present, uint8_t reason_code) {
  return packet(0x20, u8(session_present) + u8(reason_code) + properties);
}

Bytes connack_v311(uint8_t session_present, uint8_t return_code) {
  return packet(0x20, u8(session_present) + u8(return_code));
}

mqtt_connect_message connect_message(uint8_t version) {
  mqtt_connect_message m{};
  m.protocol_version = version;
  m.clean_start = 1;
  m.keep_alive = 60;
  m.client_identifier = utf8("client");
  return m;
}

mqtt_connack_message connack_message() {
  return mqtt_connack_message{};
}

mqtt_message message_of(const mqtt_connect_message &body) {
  mqtt_message m{};
  m.type = MQTT_PACKET_TYPE_CONNECT;
  m.body.connect = body;
  return m;
}

mqtt_message message_of(const mqtt_connack_message &body) {
  mqtt_message m{};
  m.type = MQTT_PACKET_TYPE_CONNACK;
  m.body.connack = body;
  return m;
}

mqtt_message message_of(const mqtt_publish_message &body) {
  mqtt_message m{};
  m.type = MQTT_PACKET_TYPE_PUBLISH;
  m.body.publish = body;
  return m;
}

mqtt_message message_of(mqtt_packet_type type, const mqtt_ack_message &body) {
  mqtt_message m{};
  m.type = type;
  m.body.puback = body;
  return m;
}

mqtt_message message_of(const mqtt_subscribe_message &body) {
  mqtt_message m{};
  m.type = MQTT_PACKET_TYPE_SUBSCRIBE;
  m.body.subscribe = body;
  return m;
}

mqtt_message message_of(mqtt_packet_type type, const mqtt_suback_message &body) {
  mqtt_message m{};
  m.type = type;
  m.body.suback = body;
  return m;
}

mqtt_message message_of(const mqtt_unsubscribe_message &body) {
  mqtt_message m{};
  m.type = MQTT_PACKET_TYPE_UNSUBSCRIBE;
  m.body.unsubscribe = body;
  return m;
}

mqtt_message message_of(mqtt_packet_type type, const mqtt_reason_message &body) {
  mqtt_message m{};
  m.type = type;
  m.body.disconnect = body;
  return m;
}

mqtt_message message_of(mqtt_packet_type type) {
  mqtt_message m{};
  m.type = type;
  return m;
}

mqtt_utf8_string utf8(const char *text) {
  return mqtt_utf8_string{ static_cast<mqtt_int2>(std::strlen(text)), reinterpret_cast<const mqtt_byte *>(text) };
}

mqtt_utf8_string utf8(const std::string &text) {
  return mqtt_utf8_string{ static_cast<mqtt_int2>(text.size()), reinterpret_cast<const mqtt_byte *>(text.data()) };
}

mqtt_binary binary(const char *text) {
  return mqtt_binary{ static_cast<mqtt_int2>(std::strlen(text)), reinterpret_cast<const mqtt_byte *>(text) };
}

mqtt_binary binary(const Bytes &data) {
  return mqtt_binary{ static_cast<mqtt_int2>(data.size()), data.data() };
}

mqtt_payload payload_of(const char *text) {
  return mqtt_payload{ std::strlen(text), reinterpret_cast<const mqtt_byte *>(text) };
}

mqtt_payload payload_of(const Bytes &data) {
  return mqtt_payload{ data.size(), data.data() };
}
