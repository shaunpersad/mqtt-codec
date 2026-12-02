#ifndef MQTT_CODEC_MQTT_H
#define MQTT_CODEC_MQTT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MQTT_MAX_INT2 65535u
#define MQTT_MAX_INT4 4294967295u
#define MQTT_MAX_INTV 268435455u
/* The largest packet: a fixed header byte, a 4-byte Remaining Length, and the largest Remaining Length. */
#define MQTT_MAX_PACKET_SIZE (MQTT_MAX_INTV + 5u)

#define MQTT_PROTOCOL_VERSION_3_1_1 4u
#define MQTT_PROTOCOL_VERSION_5 5u

/**
 * RESULTS
 *
 * The public functions return MQTT_RESULT_DONE, MQTT_RESULT_ERROR, MQTT_RESULT_CLOSE_CONNECTION, or
 * MQTT_RESULT_BUFFER_TOO_SMALL. The decoder uses MQTT_RESULT_CONTINUE and MQTT_RESULT_IGNORE internally.
 */
typedef enum mqtt_result {
  MQTT_RESULT_CONTINUE = -2,
  MQTT_RESULT_ERROR = -1,
  MQTT_RESULT_IGNORE = 0,
  MQTT_RESULT_DONE = 1,
  MQTT_RESULT_CLOSE_CONNECTION = 2,
  MQTT_RESULT_BUFFER_TOO_SMALL = 3
} mqtt_result;

/**
 * DATA TYPES
 */
typedef uint8_t mqtt_byte;
typedef uint16_t mqtt_int2;
typedef uint32_t mqtt_int4;
typedef uint32_t mqtt_intv;
typedef uint32_t mqtt_utf8_code_point;

/* Binary Data: at most 65,535 bytes. */
typedef struct {
  mqtt_int2 length;
  const mqtt_byte *data;
} mqtt_binary;

/* UTF-8 Encoded String: at most 65,535 bytes. */
typedef struct {
  mqtt_int2 length;
  const mqtt_byte *data;
} mqtt_utf8_string;

/* A UTF-8 String Pair, used by the User Property. */
typedef struct {
  mqtt_utf8_string name;
  mqtt_utf8_string value;
} mqtt_user_property;

/* A PUBLISH or Will payload, which has no 2-byte length prefix and can be larger than 65,535 bytes. */
typedef struct {
  size_t length;
  const mqtt_byte *data;
} mqtt_payload;

/**
 * REASON CODES
 *
 * MQTT 5.0 Reason Codes. A codec on an MQTT 3.1.1 connection reports errors with these values too.
 * A CONNACK on an MQTT 3.1.1 connection carries a Connect Return Code (0x00 to 0x05) instead.
 */
typedef enum mqtt_reason_code {
  MQTT_REASON_CODE_SUCCESS = 0x00u,
  MQTT_REASON_CODE_NORMAL_DISCONNECTION = 0x00u,
  MQTT_REASON_CODE_GRANTED_QOS_0 = 0x00u,
  MQTT_REASON_CODE_GRANTED_QOS_1 = 0x01u,
  MQTT_REASON_CODE_GRANTED_QOS_2 = 0x02u,
  MQTT_REASON_CODE_DISCONNECT_WITH_WILL_MESSAGE = 0x04u,
  MQTT_REASON_CODE_NO_MATCHING_SUBSCRIBERS = 0x10u,
  MQTT_REASON_CODE_NO_SUBSCRIPTION_EXISTED = 0x11u,
  MQTT_REASON_CODE_CONTINUE_AUTHENTICATION = 0x18u,
  MQTT_REASON_CODE_REAUTHENTICATE = 0x19u,
  MQTT_REASON_CODE_UNSPECIFIED_ERROR = 0x80u,
  MQTT_REASON_CODE_MALFORMED_PACKET = 0x81u,
  MQTT_REASON_CODE_PROTOCOL_ERROR = 0x82u,
  MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR = 0x83u,
  MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION = 0x84u,
  MQTT_REASON_CODE_CLIENT_IDENTIFIER_NOT_VALID = 0x85u,
  MQTT_REASON_CODE_BAD_USERNAME_OR_PASSWORD = 0x86u,
  MQTT_REASON_CODE_NOT_AUTHORIZED = 0x87u,
  MQTT_REASON_CODE_SERVER_UNAVAILABLE = 0x88u,
  MQTT_REASON_CODE_SERVER_BUSY = 0x89u,
  MQTT_REASON_CODE_BANNED = 0x8Au,
  MQTT_REASON_CODE_SERVER_SHUTTING_DOWN = 0x8Bu,
  MQTT_REASON_CODE_BAD_AUTHENTICATION_METHOD = 0x8Cu,
  MQTT_REASON_CODE_KEEP_ALIVE_TIMEOUT = 0x8Du,
  MQTT_REASON_CODE_SESSION_TAKEN_OVER = 0x8Eu,
  MQTT_REASON_CODE_TOPIC_FILTER_INVALID = 0x8Fu,
  MQTT_REASON_CODE_TOPIC_NAME_INVALID = 0x90u,
  MQTT_REASON_CODE_PACKET_IDENTIFIER_IN_USE = 0x91u,
  MQTT_REASON_CODE_PACKET_IDENTIFIER_NOT_FOUND = 0x92u,
  MQTT_REASON_CODE_RECEIVE_MAXIMUM_EXCEEDED = 0x93u,
  MQTT_REASON_CODE_TOPIC_ALIAS_INVALID = 0x94u,
  MQTT_REASON_CODE_PACKET_TOO_LARGE = 0x95u,
  MQTT_REASON_CODE_MESSAGE_RATE_TOO_HIGH = 0x96u,
  MQTT_REASON_CODE_QUOTA_EXCEEDED = 0x97u,
  MQTT_REASON_CODE_ADMINISTRATIVE_ACTION = 0x98u,
  MQTT_REASON_CODE_PAYLOAD_FORMAT_INVALID = 0x99u,
  MQTT_REASON_CODE_RETAIN_NOT_SUPPORTED = 0x9Au,
  MQTT_REASON_CODE_QOS_NOT_SUPPORTED = 0x9Bu,
  MQTT_REASON_CODE_USE_ANOTHER_SERVER = 0x9Cu,
  MQTT_REASON_CODE_SERVER_MOVED = 0x9Du,
  MQTT_REASON_CODE_SHARED_SUBSCRIPTIONS_NOT_SUPPORTED = 0x9Eu,
  MQTT_REASON_CODE_CONNECTION_RATE_EXCEEDED = 0x9Fu,
  MQTT_REASON_CODE_MAXIMUM_CONNECT_TIME = 0xA0u,
  MQTT_REASON_CODE_SUBSCRIPTION_IDENTIFIERS_NOT_SUPPORTED = 0xA1u,
  MQTT_REASON_CODE_WILDCARD_SUBSCRIPTIONS_NOT_SUPPORTED = 0xA2u
} mqtt_reason_code;

/* MQTT 3.1.1 Connect Return Codes. */
typedef enum mqtt_connect_return_code {
  MQTT_CONNECT_RETURN_CODE_ACCEPTED = 0x00u,
  MQTT_CONNECT_RETURN_CODE_UNACCEPTABLE_PROTOCOL_VERSION = 0x01u,
  MQTT_CONNECT_RETURN_CODE_IDENTIFIER_REJECTED = 0x02u,
  MQTT_CONNECT_RETURN_CODE_SERVER_UNAVAILABLE = 0x03u,
  MQTT_CONNECT_RETURN_CODE_BAD_USERNAME_OR_PASSWORD = 0x04u,
  MQTT_CONNECT_RETURN_CODE_NOT_AUTHORIZED = 0x05u
} mqtt_connect_return_code;

/* MQTT 3.1.1 SUBACK Return Code for a failed subscription. */
#define MQTT_SUBACK_RETURN_CODE_FAILURE 0x80u

/**
 * PROPERTY IDENTIFIERS
 */
typedef enum mqtt_property_identifier {
  MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR = 0x01u,
  MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL = 0x02u,
  MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE = 0x03u,
  MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC = 0x08u,
  MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA = 0x09u,
  MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER = 0x0Bu,
  MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL = 0x11u,
  MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER = 0x12u,
  MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE = 0x13u,
  MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD = 0x15u,
  MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA = 0x16u,
  MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION = 0x17u,
  MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL = 0x18u,
  MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION = 0x19u,
  MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION = 0x1Au,
  MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE = 0x1Cu,
  MQTT_PROPERTY_IDENTIFIER_REASON_STRING = 0x1Fu,
  MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM = 0x21u,
  MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM = 0x22u,
  MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS = 0x23u,
  MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS = 0x24u,
  MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE = 0x25u,
  MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY = 0x26u,
  MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE = 0x27u,
  MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE = 0x28u,
  MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE = 0x29u,
  MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE = 0x2Au
} mqtt_property_identifier;

/* The bit for a property in mqtt_properties.present. */
#define MQTT_PROPERTY(identifier) (((uint64_t)1u) << (identifier))

/**
 * PACKET TYPES
 */
typedef enum mqtt_packet_type {
  MQTT_PACKET_TYPE_CONNECT = 1,
  MQTT_PACKET_TYPE_CONNACK,
  MQTT_PACKET_TYPE_PUBLISH,
  MQTT_PACKET_TYPE_PUBACK,
  MQTT_PACKET_TYPE_PUBREC,
  MQTT_PACKET_TYPE_PUBREL,
  MQTT_PACKET_TYPE_PUBCOMP,
  MQTT_PACKET_TYPE_SUBSCRIBE,
  MQTT_PACKET_TYPE_SUBACK,
  MQTT_PACKET_TYPE_UNSUBSCRIBE,
  MQTT_PACKET_TYPE_UNSUBACK,
  MQTT_PACKET_TYPE_PINGREQ,
  MQTT_PACKET_TYPE_PINGRESP,
  MQTT_PACKET_TYPE_DISCONNECT,
  MQTT_PACKET_TYPE_AUTH
} mqtt_packet_type;

typedef struct {
  unsigned int qos : 2;
  unsigned int no_local : 1;
  unsigned int retain_as_published : 1;
  unsigned int retain_handling : 2;
} mqtt_subscription_options;

/**
 * DECODED PACKETS
 *
 * The decoder fills these fields as it reads them. A callback can read a field after the decoder has passed it.
 * Every field is final when the packet's end callback runs.
 */
typedef struct {
  mqtt_byte protocol_version;
  struct {
    unsigned int username : 1;
    unsigned int password : 1;
    unsigned int will_retain : 1;
    unsigned int will_qos : 2;
    unsigned int will : 1;
    unsigned int clean_start : 1; /* Clean Session in MQTT 3.1.1 */
  } flags;
  mqtt_int2 keep_alive;
} mqtt_connect_packet;

typedef struct {
  unsigned int session_present : 1;
  mqtt_byte reason_code; /* A Connect Return Code on an MQTT 3.1.1 connection. */
} mqtt_connack_packet;

typedef struct {
  struct {
    unsigned int dup : 1;
    unsigned int qos : 2;
    unsigned int retain : 1;
  } flags;
  mqtt_int2 packet_identifier; /* 0 for QoS 0. */
} mqtt_publish_packet;

/* PUBACK, PUBREC, PUBREL, and PUBCOMP. The Reason Code is 0x00 when the packet omits it. */
typedef struct {
  mqtt_int2 packet_identifier;
  mqtt_byte reason_code;
} mqtt_ack_packet;

/* SUBSCRIBE, SUBACK, UNSUBSCRIBE, and UNSUBACK. */
typedef struct {
  mqtt_int2 packet_identifier;
} mqtt_identified_packet;

/* DISCONNECT and AUTH. The Reason Code is 0x00 when the packet omits it. */
typedef struct {
  mqtt_byte reason_code;
} mqtt_reason_packet;

typedef struct {
  struct {
    mqtt_packet_type type;
    mqtt_byte flags;
  } header;
  mqtt_intv remaining_length; /* The value from the fixed header. */
  union {
    mqtt_connect_packet connect;
    mqtt_connack_packet connack;
    mqtt_publish_packet publish;
    mqtt_ack_packet puback;
    mqtt_ack_packet pubrec;
    mqtt_ack_packet pubrel;
    mqtt_ack_packet pubcomp;
    mqtt_identified_packet subscribe;
    mqtt_identified_packet suback;
    mqtt_identified_packet unsubscribe;
    mqtt_identified_packet unsuback;
    mqtt_reason_packet disconnect;
    mqtt_reason_packet auth;
  } body;
} mqtt_packet;

/**
 * MESSAGES TO ENCODE
 *
 * The caller owns every pointer in a message. The encoder reads them only during mqtt_codec_encode.
 */

/**
 * The properties of an MQTT 5.0 packet. Set the bit MQTT_PROPERTY(identifier) in `present` for each single
 * property to encode. Subscription Identifiers and User Properties are present when their count is not 0.
 * The encoder writes properties in increasing order of identifier, and repeated properties in array order.
 */
typedef struct {
  uint64_t present;
  mqtt_byte payload_format_indicator;
  mqtt_int4 message_expiry_interval;
  mqtt_utf8_string content_type;
  mqtt_utf8_string response_topic;
  mqtt_binary correlation_data;
  const mqtt_intv *subscription_identifiers;
  size_t subscription_identifiers_count;
  mqtt_int4 session_expiry_interval;
  mqtt_utf8_string assigned_client_identifier;
  mqtt_int2 server_keep_alive;
  mqtt_utf8_string authentication_method;
  mqtt_binary authentication_data;
  mqtt_byte request_problem_information;
  mqtt_int4 will_delay_interval;
  mqtt_byte request_response_information;
  mqtt_utf8_string response_information;
  mqtt_utf8_string server_reference;
  mqtt_utf8_string reason_string;
  mqtt_int2 receive_maximum;
  mqtt_int2 topic_alias_maximum;
  mqtt_int2 topic_alias;
  mqtt_byte maximum_qos;
  mqtt_byte retain_available;
  const mqtt_user_property *user_properties;
  size_t user_properties_count;
  mqtt_int4 maximum_packet_size;
  mqtt_byte wildcard_subscription_available;
  mqtt_byte subscription_identifier_available;
  mqtt_byte shared_subscription_available;
} mqtt_properties;

typedef struct {
  mqtt_byte protocol_version; /* MQTT_PROTOCOL_VERSION_3_1_1 or MQTT_PROTOCOL_VERSION_5 */
  unsigned int clean_start : 1;
  mqtt_int2 keep_alive;
  const mqtt_properties *properties; /* MQTT 5.0 only. NULL means no properties. */
  mqtt_utf8_string client_identifier;
  unsigned int will : 1;
  unsigned int will_qos : 2;
  unsigned int will_retain : 1;
  const mqtt_properties *will_properties; /* MQTT 5.0 only. NULL means no properties. */
  mqtt_utf8_string will_topic;
  mqtt_binary will_payload;
  unsigned int username_present : 1;
  mqtt_utf8_string username;
  unsigned int password_present : 1;
  mqtt_binary password;
} mqtt_connect_message;

typedef struct {
  unsigned int session_present : 1;
  mqtt_byte reason_code; /* A Connect Return Code on an MQTT 3.1.1 connection. */
  const mqtt_properties *properties;
} mqtt_connack_message;

/**
 * Set payload.data to NULL with a non-zero payload.length to encode everything except the payload.
 * The caller then sends payload.length bytes of payload itself, right after the encoded bytes.
 */
typedef struct {
  unsigned int dup : 1;
  unsigned int qos : 2;
  unsigned int retain : 1;
  mqtt_utf8_string topic_name;
  mqtt_int2 packet_identifier; /* Ignored for QoS 0. */
  const mqtt_properties *properties;
  mqtt_payload payload;
} mqtt_publish_message;

/* PUBACK, PUBREC, PUBREL, and PUBCOMP. */
typedef struct {
  mqtt_int2 packet_identifier;
  mqtt_byte reason_code;
  const mqtt_properties *properties;
} mqtt_ack_message;

typedef struct {
  mqtt_utf8_string topic_filter;
  mqtt_subscription_options options;
} mqtt_subscription;

typedef struct {
  mqtt_int2 packet_identifier;
  const mqtt_properties *properties;
  const mqtt_subscription *subscriptions;
  size_t subscriptions_count;
} mqtt_subscribe_message;

/* SUBACK and UNSUBACK. An MQTT 3.1.1 UNSUBACK has no Reason Codes. */
typedef struct {
  mqtt_int2 packet_identifier;
  const mqtt_properties *properties;
  const mqtt_byte *reason_codes;
  size_t reason_codes_count;
} mqtt_suback_message;

typedef struct {
  mqtt_int2 packet_identifier;
  const mqtt_properties *properties;
  const mqtt_utf8_string *topic_filters;
  size_t topic_filters_count;
} mqtt_unsubscribe_message;

/* DISCONNECT and AUTH. */
typedef struct {
  mqtt_byte reason_code;
  const mqtt_properties *properties;
} mqtt_reason_message;

typedef struct {
  mqtt_packet_type type;
  union {
    mqtt_connect_message connect;
    mqtt_connack_message connack;
    mqtt_publish_message publish;
    mqtt_ack_message puback;
    mqtt_ack_message pubrec;
    mqtt_ack_message pubrel;
    mqtt_ack_message pubcomp;
    mqtt_subscribe_message subscribe;
    mqtt_suback_message suback;
    mqtt_unsubscribe_message unsubscribe;
    mqtt_suback_message unsuback;
    mqtt_reason_message disconnect;
    mqtt_reason_message auth;
  } body;
} mqtt_message;

/**
 * CODEC
 */
typedef struct mqtt_codec mqtt_codec;
typedef struct mqtt_codec_settings mqtt_codec_settings;

/**
 * Callbacks return MQTT_RESULT_DONE to continue. Any other value stops the decoder with an error.
 * A callback can call mqtt_codec_fail first to set the Reason Code of that error.
 *
 * String, binary, and payload callbacks receive a field in one or more chunks. `length` is the size of this chunk.
 * `total_length` is the size of the whole field. A field of zero length produces one call with a length of 0.
 * The decoder checks each chunk before it delivers it. When the input arrives in parts, a chunk can arrive before a
 * later byte of the same field fails a check. Act on a field only after its chunks add up to `total_length`.
 *
 * A callback can encode a packet with mqtt_codec_encode. When that packet closes the connection (a DISCONNECT, or a
 * CONNACK that refuses), the decoder stops after the callback and returns MQTT_RESULT_CLOSE_CONNECTION.
 */
typedef mqtt_result (*mqtt_cb)(mqtt_codec *codec);
typedef mqtt_result (*mqtt_byte_cb)(mqtt_codec *codec, mqtt_byte value);
typedef mqtt_result (*mqtt_int2_cb)(mqtt_codec *codec, mqtt_int2 value);
typedef mqtt_result (*mqtt_int4_cb)(mqtt_codec *codec, mqtt_int4 value);
typedef mqtt_result (*mqtt_intv_cb)(mqtt_codec *codec, mqtt_intv value);
typedef mqtt_result (*mqtt_binary_cb)(mqtt_codec *codec, const mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);
typedef mqtt_result (*mqtt_utf8_string_cb)(
    mqtt_codec *codec, const mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);
typedef mqtt_result (*mqtt_payload_cb)(mqtt_codec *codec, const mqtt_byte *at, size_t length, size_t total_length);
typedef mqtt_result (*mqtt_subscription_options_cb)(mqtt_codec *codec, mqtt_subscription_options options);

/**
 * Every callback is optional.
 *
 * Each packet type has a begin callback and an end callback. The begin callback runs after the decoder reads the
 * fixed header. The end callback runs after the decoder reads the last byte of the packet. A properties_begin
 * callback runs when the packet contains a Property Length, and receives that length. The property callbacks
 * between it and the next field belong to that property list.
 *
 * The codec applies a packet to its state before the end callback runs:
 * - After a CONNECT, the state is CONNECTING and codec.protocol_version is set.
 * - After a CONNACK, the state is CONNECTED, or CLOSED for a refusal. send_quota uses the new Receive Maximum.
 * - After a PUBACK, a PUBCOMP, or a PUBREC that ends a flow, send_quota includes the released slot.
 * - After a DISCONNECT, the state is CLOSED.
 */
struct mqtt_codec_settings {

  /* The largest packet this codec accepts, in bytes. 0 means MQTT_MAX_PACKET_SIZE. */
  mqtt_int4 maximum_packet_size;

  /* Treat control characters and non-characters in UTF-8 strings as a Malformed Packet. */
  unsigned int reject_utf8_control_characters : 1;

  /* Treat a payload that is not valid UTF-8 as an error when its Payload Format Indicator is 1. */
  unsigned int validate_utf8_payloads : 1;

  mqtt_byte_cb on_property_payload_format_indicator;
  mqtt_int4_cb on_property_message_expiry_interval;
  mqtt_utf8_string_cb on_property_content_type;
  mqtt_utf8_string_cb on_property_response_topic;
  mqtt_binary_cb on_property_correlation_data;
  mqtt_intv_cb on_property_subscription_identifier;
  mqtt_int4_cb on_property_session_expiry_interval;
  mqtt_utf8_string_cb on_property_assigned_client_identifier;
  mqtt_int2_cb on_property_server_keep_alive;
  mqtt_utf8_string_cb on_property_authentication_method;
  mqtt_binary_cb on_property_authentication_data;
  mqtt_byte_cb on_property_request_problem_information;
  mqtt_int4_cb on_property_will_delay_interval;
  mqtt_byte_cb on_property_request_response_information;
  mqtt_utf8_string_cb on_property_response_information;
  mqtt_utf8_string_cb on_property_server_reference;
  mqtt_utf8_string_cb on_property_reason_string;
  mqtt_int2_cb on_property_receive_maximum;
  mqtt_int2_cb on_property_topic_alias_maximum;
  mqtt_int2_cb on_property_topic_alias;
  mqtt_byte_cb on_property_maximum_qos;
  mqtt_byte_cb on_property_retain_available;
  mqtt_utf8_string_cb on_property_user_property_name;
  mqtt_utf8_string_cb on_property_user_property_value;
  mqtt_int4_cb on_property_maximum_packet_size;
  mqtt_byte_cb on_property_wildcard_subscription_available;
  mqtt_byte_cb on_property_subscription_identifier_available;
  mqtt_byte_cb on_property_shared_subscription_available;

  mqtt_cb on_connect_begin;
  mqtt_intv_cb on_connect_properties_begin;
  mqtt_utf8_string_cb on_connect_client_identifier;
  mqtt_intv_cb on_connect_will_properties_begin;
  mqtt_utf8_string_cb on_connect_will_topic;
  mqtt_binary_cb on_connect_will_payload;
  mqtt_utf8_string_cb on_connect_username;
  mqtt_binary_cb on_connect_password;
  mqtt_cb on_connect_end;

  mqtt_cb on_connack_begin;
  mqtt_intv_cb on_connack_properties_begin;
  mqtt_cb on_connack_end;

  mqtt_cb on_publish_begin;
  mqtt_utf8_string_cb on_publish_topic_name;
  mqtt_intv_cb on_publish_properties_begin;
  mqtt_payload_cb on_publish_payload;
  mqtt_cb on_publish_end;

  mqtt_cb on_puback_begin;
  mqtt_intv_cb on_puback_properties_begin;
  mqtt_cb on_puback_end;

  mqtt_cb on_pubrec_begin;
  mqtt_intv_cb on_pubrec_properties_begin;
  mqtt_cb on_pubrec_end;

  mqtt_cb on_pubrel_begin;
  mqtt_intv_cb on_pubrel_properties_begin;
  mqtt_cb on_pubrel_end;

  mqtt_cb on_pubcomp_begin;
  mqtt_intv_cb on_pubcomp_properties_begin;
  mqtt_cb on_pubcomp_end;

  mqtt_cb on_subscribe_begin;
  mqtt_intv_cb on_subscribe_properties_begin;
  mqtt_utf8_string_cb on_subscribe_topic_filter;
  mqtt_subscription_options_cb on_subscribe_subscription_options;
  mqtt_cb on_subscribe_end;

  mqtt_cb on_suback_begin;
  mqtt_intv_cb on_suback_properties_begin;
  mqtt_byte_cb on_suback_reason_code;
  mqtt_cb on_suback_end;

  mqtt_cb on_unsubscribe_begin;
  mqtt_intv_cb on_unsubscribe_properties_begin;
  mqtt_utf8_string_cb on_unsubscribe_topic_filter;
  mqtt_cb on_unsubscribe_end;

  mqtt_cb on_unsuback_begin;
  mqtt_intv_cb on_unsuback_properties_begin;
  mqtt_byte_cb on_unsuback_reason_code;
  mqtt_cb on_unsuback_end;

  mqtt_cb on_pingreq;
  mqtt_cb on_pingresp;

  mqtt_cb on_disconnect_begin;
  mqtt_intv_cb on_disconnect_properties_begin;
  mqtt_cb on_disconnect_end;

  mqtt_cb on_auth_begin;
  mqtt_intv_cb on_auth_properties_begin;
  mqtt_cb on_auth_end;
};

typedef enum mqtt_codec_mode { MQTT_CODEC_MODE_SERVER, MQTT_CODEC_MODE_CLIENT } mqtt_codec_mode;

/**
 * The connection state. Each codec tracks its own side of one Network Connection.
 */
typedef enum mqtt_codec_connection_state {
  /* A client has not sent CONNECT. A server has not received CONNECT. */
  MQTT_CODEC_CONNECTION_STATE_NEW,
  /* A client sent CONNECT and waits for CONNACK. A server received CONNECT and has not sent CONNACK. */
  MQTT_CODEC_CONNECTION_STATE_CONNECTING,
  /* CONNACK with a Reason Code of 0x00 passed between the two sides. */
  MQTT_CODEC_CONNECTION_STATE_CONNECTED,
  /* The connection must close: a DISCONNECT passed, a CONNACK refused the connection, or the decoder failed. */
  MQTT_CODEC_CONNECTION_STATE_CLOSED
} mqtt_codec_connection_state;

/**
 * Limits and capabilities that one side announces. The codec keeps one copy for each direction.
 */
typedef struct {
  mqtt_int2 receive_maximum;
  mqtt_int4 maximum_packet_size;
  mqtt_int2 topic_alias_maximum;
  mqtt_byte maximum_qos;
  unsigned int retain_available : 1;
  unsigned int wildcard_subscription_available : 1;
  unsigned int subscription_identifiers_available : 1;
  unsigned int shared_subscription_available : 1;
} mqtt_codec_limits;

/* Private. The state of a Topic Name or Topic Filter check that reads one byte at a time. */
typedef struct {
  uint8_t kind;
  uint8_t prefix;
  unsigned int share_name : 1;
  unsigned int level_start : 1;
  unsigned int after_plus : 1;
  unsigned int after_hash : 1;
  unsigned int wildcard : 1;
  unsigned int shared : 1;
  mqtt_int2 length;
  mqtt_int2 share_name_length;
} mqtt_private_topic_state;

/**
 * The caller allocates this struct and must not read or change fields marked private.
 */
struct mqtt_codec {
  /* Public, read only. */
  mqtt_codec_mode mode;
  mqtt_codec_connection_state connection_state;
  /* 0 until a CONNECT passes. After the decoder rejects a CONNECT, the version of the CONNACK that can answer it. */
  mqtt_byte protocol_version;
  mqtt_codec_settings *settings;
  void *context;

  /* Public, read only. The limits that this side announced, which the decoder enforces. */
  mqtt_codec_limits local_limits;
  /* Public, read only. The limits that the peer announced, which the encoder enforces. */
  mqtt_codec_limits peer_limits;
  /* Public, read only. QoS 1 and QoS 2 PUBLISH packets this side can still send before an acknowledgement. */
  mqtt_int2 send_quota;

  /* Private. Connection details that later packets depend on. */
  struct {
    unsigned int clean_start : 1;
    unsigned int enhanced_authentication : 1;
    unsigned int request_problem_information : 1;
    unsigned int request_response_information : 1;
    unsigned int connect_session_expiry_zero : 1;
    unsigned int error_reply : 2;      /* The one packet the encoder can still send after a decoder error. */
    unsigned int authenticating : 1;   /* An enhanced authentication exchange is in progress. */
    unsigned int client_auth_turn : 1; /* The next AUTH of the exchange comes from the client. */
    unsigned int empty_client_identifier : 1;
    unsigned int will_qos : 2; /* 0 when the CONNECT had no Will. */
    unsigned int will_retain : 1;
    mqtt_int2 authentication_method_length;
    uint64_t authentication_method_hash;
  } session;

  struct {
    /* Public, read only. The error after mqtt_codec_decode returns MQTT_RESULT_ERROR. */
    mqtt_reason_code reason_code;
    mqtt_utf8_string reason_string;

    /* Public, read only. The packet that the decoder is reading. */
    mqtt_packet packet;

    /* Public, read only. The bytes of the last input that the decoder consumed. */
    size_t data_parsed;

    /* Private. */
    const mqtt_byte *data;
    size_t data_length;
    mqtt_result stop_result;
    unsigned int header_started : 1;
    unsigned int in_body : 1;
    unsigned int in_properties : 1;
    unsigned int fail_called : 1;
    unsigned int empty_client_identifier : 1;
    unsigned int padded_length : 1;
    unsigned int field_started : 1;
    unsigned int payload_started : 1;
    unsigned int saw_authentication_method : 1;
    unsigned int saw_authentication_data : 1;
    unsigned int saw_topic_alias : 1;
    unsigned int topic_name_empty : 1;
    unsigned int shared_subscription : 1;
    unsigned int string_pair_value : 1;
    mqtt_byte payload_format_indicator;
    uint16_t step;
    uint16_t properties_step;
    mqtt_intv bytes_remaining;
    mqtt_intv properties_remaining;
    mqtt_int2 inbound_quota_used;

    uint32_t number;
    uint8_t number_bytes;
    uint32_t items;

    mqtt_int2 field_length;
    mqtt_int2 field_read;
    unsigned int field_flags;
    size_t chunk_start;
    size_t payload_length;
    size_t payload_read;
    uint32_t utf8_state;
    mqtt_utf8_code_point utf8_code_point;
    uint64_t hash;
    mqtt_private_topic_state topic;

    mqtt_intv current_property;
    uint64_t seen_properties;
  } decoder;

  struct {
    /* Public, read only. The error after mqtt_codec_encode returns MQTT_RESULT_ERROR. */
    mqtt_reason_code reason_code;
    mqtt_utf8_string reason_string;

    /* Private. QoS 1 and QoS 2 PUBLISH packets sent and not yet acknowledged. */
    mqtt_int2 quota_used;
  } encoder;
};

#ifdef __cplusplus
}
#endif
#endif /* MQTT_CODEC_MQTT_H */
