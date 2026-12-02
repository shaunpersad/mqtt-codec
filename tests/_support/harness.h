#ifndef MQTT_CODEC_TESTS_HARNESS_H
#define MQTT_CODEC_TESTS_HARNESS_H

#include "bytes.h"
#include "mqtt_codec/mqtt_codec.h"
#include "recorder.h"

#include <cstring>
#include <functional>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

/**
 * One side of a connection: a codec, its settings, and a recorder for its callbacks.
 * The codec keeps pointers to the settings and the recorder, so an Endpoint never moves.
 */
struct Endpoint {
  mqtt_codec codec{};
  mqtt_codec_settings settings{};
  Recorder recorder;

  Endpoint(mqtt_codec_mode mode, const std::function<void(mqtt_codec_settings &)> &configure);
  Endpoint(const Endpoint &) = delete;
  Endpoint &operator=(const Endpoint &) = delete;
};

using EndpointPtr = std::unique_ptr<Endpoint>;
using Configure = std::function<void(mqtt_codec_settings &)>;
using Factory = std::function<EndpointPtr()>;

/* The outcome of decoding some bytes. `events` holds only the events from those bytes. */
struct Decoded {
  mqtt_result result = MQTT_RESULT_DONE;
  int reason_code = 0;
  std::string reason_string;
  std::vector<std::string> events;
  size_t consumed = 0; /* The offset of the failing byte for an error, else the bytes consumed. */
  mqtt_codec_connection_state state = MQTT_CODEC_CONNECTION_STATE_NEW;
};

bool operator==(const Decoded &left, const Decoded &right);
std::ostream &operator<<(std::ostream &stream, const Decoded &decoded);

/* The outcome of encoding one message. */
struct Encoded {
  mqtt_result result = MQTT_RESULT_DONE;
  int reason_code = 0;
  Bytes bytes;
};

std::ostream &operator<<(std::ostream &stream, const Encoded &encoded);

/**
 * DECODING
 */

/* Decodes the bytes in one call. */
Decoded decode(Endpoint &endpoint, const Bytes &bytes);

/**
 * Decodes the bytes on a new endpoint from `make`, then repeats the decode on more new endpoints: once for each
 * split of the bytes into two calls, and once with one call per byte. It checks that every run gives the same
 * outcome, and that the codec keeps its result after an error or a close. Returns the outcome of the single call.
 */
Decoded decode_checked(const Factory &make, const Bytes &bytes);

/**
 * ENCODING
 */

/* Encodes the message. It first asks for the size with a NULL buffer, then encodes into a buffer of that size. */
Encoded encode(Endpoint &endpoint, const mqtt_message &message);

/**
 * ENDPOINTS IN A KNOWN STATE
 */

EndpointPtr new_server(const Configure &configure = {});
EndpointPtr new_client(const Configure &configure = {});

/* A server that decoded this CONNECT. */
EndpointPtr server_after(const Bytes &connect, const Configure &configure = {});
/* A server that decoded this CONNECT and encoded this CONNACK. */
EndpointPtr connected_server(const Bytes &connect, const mqtt_connack_message &connack, const Configure &configure = {});
/* A server connected with the default CONNECT and CONNACK for the version. */
EndpointPtr connected_server(uint8_t version, const Configure &configure = {});

/* A client that encoded this CONNECT. */
EndpointPtr client_after(const mqtt_connect_message &connect, const Configure &configure = {});
/* A client that encoded this CONNECT and decoded this CONNACK. */
EndpointPtr connected_client(const mqtt_connect_message &connect, const Bytes &connack, const Configure &configure = {});
/* A client connected with the default CONNECT and CONNACK for the version. */
EndpointPtr connected_client(uint8_t version, const Configure &configure = {});

/* A client and a server that completed CONNECT and CONNACK with each other. */
struct Pair {
  EndpointPtr client;
  EndpointPtr server;
};
Pair connected_pair(const mqtt_connect_message &connect,
    const mqtt_connack_message &connack,
    const Configure &client_configure = {},
    const Configure &server_configure = {});
Pair connected_pair(uint8_t version);

/* Encodes on `from`, requires success, and decodes the bytes on `to`. */
Decoded send(Endpoint &from, Endpoint &to, const mqtt_message &message);

/**
 * DEFAULT PACKETS
 */

/* A CONNECT with protocol name "MQTT", the given flags, Keep Alive 60, and the given rest of the packet. */
Bytes connect_v5(const Bytes &properties = props(), uint8_t flags = 0x02, const Bytes &payload = str("client"));
Bytes connect_v311(uint8_t flags = 0x02, const Bytes &payload = str("client"));
Bytes connack_v5(const Bytes &properties = props(), uint8_t session_present = 0, uint8_t reason_code = 0);
Bytes connack_v311(uint8_t session_present = 0, uint8_t return_code = 0);

/* Clean Start 1, Keep Alive 60, Client Identifier "client", and nothing else. */
mqtt_connect_message connect_message(uint8_t version);
/* Session Present 0 and Reason Code 0x00. */
mqtt_connack_message connack_message();

mqtt_message message_of(const mqtt_connect_message &body);
mqtt_message message_of(const mqtt_connack_message &body);
mqtt_message message_of(const mqtt_publish_message &body);
mqtt_message message_of(mqtt_packet_type type, const mqtt_ack_message &body); /* PUBACK to PUBCOMP */
mqtt_message message_of(const mqtt_subscribe_message &body);
mqtt_message message_of(mqtt_packet_type type, const mqtt_suback_message &body); /* SUBACK or UNSUBACK */
mqtt_message message_of(const mqtt_unsubscribe_message &body);
mqtt_message message_of(mqtt_packet_type type, const mqtt_reason_message &body); /* DISCONNECT or AUTH */
mqtt_message message_of(mqtt_packet_type type);                                  /* PINGREQ or PINGRESP */

/* Views of a string literal or other storage that outlives the message. */
mqtt_utf8_string utf8(const char *text);
mqtt_utf8_string utf8(const std::string &text);
mqtt_binary binary(const char *text);
mqtt_binary binary(const Bytes &data);
mqtt_payload payload_of(const char *text);
mqtt_payload payload_of(const Bytes &data);

std::string reason_hex(int reason_code);

#endif // MQTT_CODEC_TESTS_HARNESS_H
