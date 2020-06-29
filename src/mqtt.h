#ifndef MQTT_CODEC_MQTT_H
#define MQTT_CODEC_MQTT_H
#ifdef __cplusplus
extern "C" {
#endif

#include <stdio.h>
#include <sys/types.h>

#if defined(_WIN32) && !defined(__MINGW32__) && (!defined(_MSC_VER) || _MSC_VER < 1600) && !defined(__WINE__)
#include <BaseTsd.h>
#include <stddef.h>
typedef __int8 int8_t;
typedef unsigned __int8 uint8_t;
typedef __int16 int16_t;
typedef unsigned __int16 uint16_t;
typedef __int32 int32_t;
typedef unsigned __int32 uint32_t;
typedef __int64 int64_t;
typedef unsigned __int64 uint64_t;
#else
#include <stdint.h>
#endif
#ifndef MQTT_MAX_BYTE
#define MQTT_MAX_BYTE 255
#endif
#ifndef MQTT_MAX_INT2
#define MQTT_MAX_INT2 65535
#endif
#ifndef MQTT_MAX_INT4
#define MQTT_MAX_INT4 4294967295
#endif
#ifndef MQTT_MAX_INTV
#define MQTT_MAX_INTV 268435455
#endif
#ifndef MQTT_MAX_PACKET_SIZE
#define MQTT_MAX_PACKET_SIZE (MQTT_MAX_INTV + 4 + 1) // + 4 for remaining length + 1 for type
#endif
#ifndef MQTT_MAX_RECEIVE_MAXIMUM
#define MQTT_MAX_RECEIVE_MAXIMUM MQTT_MAX_INT2
#endif
#ifndef MQTT_MAX_TOPIC_ALIAS_MAXIMUM
#define MQTT_MAX_TOPIC_ALIAS_MAXIMUM MQTT_MAX_INT2
#endif

/**
 * FUNCTION RESULTS
 */
typedef enum mqtt_result {
  MQTT_RESULT_CONTINUE = -2,
  MQTT_RESULT_ERROR = -1,
  MQTT_RESULT_IGNORE = 0,
  MQTT_RESULT_DONE = 1,
  MQTT_RESULT_CLOSE_CONNECTION = 2
} mqtt_result;

/**
 * BASIC TYPES
 */
typedef uint8_t mqtt_byte;
typedef uint16_t mqtt_int2;
typedef uint32_t mqtt_int4;
typedef uint32_t mqtt_intv;
typedef uint32_t mqtt_utf8_code_point;
typedef struct {
  mqtt_int2 length;
  mqtt_byte *data;
} mqtt_binary;
typedef struct {
  mqtt_int2 length;
  mqtt_byte *data;
} mqtt_utf8_string;
typedef struct {
  mqtt_utf8_string *name;
  mqtt_utf8_string *value;
} mqtt_utf8_string_pair;

/**
 * REASON CODES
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

/**
 * PACKETS
 */
/**
 * Choosing not to save the spec's protocol name (MQTT),
 * since it's a constant for 3.1.1 and 5, and that's what we support.
 */
typedef struct {
  uint8_t protocol_version; // saved both here and on the parser
  struct {
    unsigned int username : 1; // renamed from spec's "user name flag"
    unsigned int password : 1; // renamed from spec's "password flag"
    unsigned int will_retain : 1;
    unsigned int will_qos : 2;
    unsigned int will : 1;  // renamed from spec's "will flag"
    unsigned int clean : 1; // serves both 3.1.1's "clean session" and 5's "clean start"
    unsigned int reserved : 1;
  } flags;
  mqtt_int2 keep_alive;
} mqtt_connect_packet;

typedef struct {
  mqtt_reason_code connect_reason_code;
  struct {
    unsigned int session_present : 1;
  } flags;
} mqtt_connack_packet;

typedef struct {
  struct {
    unsigned int dup : 1;
    unsigned int qos : 2;
    unsigned int retain : 1;
  } flags; // these flags come from the fixed header, but are saved here for consistency
} mqtt_publish_packet;

typedef struct {
  mqtt_int2 packet_identifier;
  mqtt_reason_code reason_code;
} mqtt_puback_packet;

typedef struct {
  mqtt_int2 packet_identifier;
  mqtt_reason_code reason_code;
} mqtt_pubrec_packet;

typedef struct {
  mqtt_int2 packet_identifier;
  mqtt_reason_code reason_code;
} mqtt_pubrel_packet;

typedef struct {
  mqtt_int2 packet_identifier;
  mqtt_reason_code reason_code;
} mqtt_pubcomp_packet;

typedef struct {
  mqtt_int2 packet_identifier;
} mqtt_subscribe_packet;

typedef struct {
  unsigned int retain_handling : 2;
  unsigned int retain_as_published : 1;
  unsigned int no_local : 1;
  unsigned int qos : 2;
} mqtt_subscription_options;

typedef struct {
  mqtt_int2 packet_identifier;
} mqtt_suback_packet;

typedef struct {
  mqtt_int2 packet_identifier;
} mqtt_unsubscribe_packet;

typedef struct {
  mqtt_int2 packet_identifier;
} mqtt_unsuback_packet;

typedef struct {
  enum mqtt_reason_code reason_code;
} mqtt_disconnect_packet;

typedef struct {
  enum mqtt_reason_code reason_code;
} mqtt_auth_packet;

typedef struct {
  struct {
    mqtt_packet_type type : 4;
    unsigned int flags : 4;
  } header;
  mqtt_intv remaining_length;
  mqtt_intv declared_remaining_length;
  union {
    mqtt_connect_packet connect;
    mqtt_connack_packet connack;
    mqtt_publish_packet publish;
    mqtt_puback_packet puback;
    mqtt_pubrec_packet pubrec;
    mqtt_pubrel_packet pubrel;
    mqtt_pubcomp_packet pubcomp;
    mqtt_subscribe_packet subscribe;
    mqtt_suback_packet suback;
    mqtt_unsubscribe_packet unsubscribe;
    mqtt_unsuback_packet unsuback;
    mqtt_disconnect_packet disconnect;
    mqtt_auth_packet auth;
  } body;
} mqtt_packet;

enum mqtt_topic {
  MQTT_TOPIC_SEPARATOR = 0x2F,             // "/"
  MQTT_TOPIC_WILDCARD_SINGLE_LEVEL = 0x2B, // "+"
  MQTT_TOPIC_WILDCARD_MULTI_LEVEL = 0x23   // "#"
};

enum mqtt_payload_format { MQTT_PAYLOAD_FORMAT_UNSPECIFIED = 0x0, MQTT_PAYLOAD_FORMAT_UTF8 = 0x01 };

/**
 * CODEC
 */

typedef struct mqtt_codec mqtt_codec;
typedef struct mqtt_codec_settings mqtt_codec_settings;

typedef mqtt_result (*mqtt_byte_cb)(mqtt_codec *codec, mqtt_byte value);
typedef mqtt_result (*mqtt_int2_cb)(mqtt_codec *codec, mqtt_int2 value);
typedef mqtt_result (*mqtt_int4_cb)(mqtt_codec *codec, mqtt_int4 value);
typedef mqtt_result (*mqtt_intv_cb)(mqtt_codec *codec, mqtt_intv value);
typedef mqtt_result (*mqtt_binary_cb)(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);
typedef mqtt_result (*mqtt_utf8_string_cb)(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);
typedef mqtt_result (*mqtt_cb)(mqtt_codec *codec);
typedef mqtt_result (*mqtt_subscription_options_cb)(mqtt_codec *codec, mqtt_subscription_options options);
typedef mqtt_result (*mqtt_decoder_state)(mqtt_codec *codec, mqtt_byte byte);

struct mqtt_codec_settings {

  mqtt_int4 max_packet_size;
  mqtt_int2 receive_maximum;
  mqtt_int2 keep_alive;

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
  mqtt_utf8_string_cb on_connect_payload_client_identifier;
  mqtt_intv_cb on_connect_payload_will_properties_begin;
  mqtt_utf8_string_cb on_connect_payload_will_topic;
  mqtt_binary_cb on_connect_payload_will_payload;
  mqtt_utf8_string_cb on_connect_payload_username;
  mqtt_binary_cb on_connect_payload_password;
  mqtt_cb on_connect_end;

  mqtt_cb on_connack_begin;
  mqtt_intv_cb on_connack_properties_begin;
  mqtt_cb on_connack_end;

  mqtt_cb on_publish_begin;
  mqtt_utf8_string_cb on_publish_topic_name;
  mqtt_int2_cb on_publish_packet_identifier;
  mqtt_intv_cb on_publish_properties_begin;
  mqtt_binary_cb on_publish_payload;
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

typedef enum mqtt_codec_mode {
  MQTT_CODEC_MODE_SERVER,
  MQTT_CODEC_MODE_CLIENT
} mqtt_codec_mode;

typedef enum mqtt_codec_auth_state {
  MQTT_CODEC_AUTH_STATE_DISCONNECTED,
  MQTT_CODEC_AUTH_STATE_CLIENT_SENT_BASIC_CONNECT,
  MQTT_CODEC_AUTH_STATE_CLIENT_SENT_ENHANCED_CONNECT,
  MQTT_CODEC_AUTH_STATE_CLIENT_CONNECTED,
  MQTT_CODEC_AUTH_STATE_SERVER_RECEIVED_BASIC_CONNECT,
  MQTT_CODEC_AUTH_STATE_SERVER_RECEIVED_ENHANCED_CONNECT,
  MQTT_CODEC_AUTH_STATE_SERVER_CONNECTED,
} mqtt_codec_auth_state;

struct mqtt_codec {
  mqtt_codec_mode mode;
  mqtt_codec_auth_state auth_state;
  uint8_t protocol_version : 4;
  mqtt_codec_settings *settings;
  void *context;
  struct {

    // error reporting
    mqtt_reason_code reason_code;
    mqtt_utf8_string reason_string;

    // decoder state
    mqtt_decoder_state state;
    mqtt_byte *data;
    size_t data_parsed;
    size_t data_length;
    mqtt_packet packet;
    mqtt_int2 packets_received;

    // intv state
    mqtt_intv intv_value;
    uint8_t intv_length;

    // int2 state
    mqtt_int2 int2_value;
    uint8_t int2_length;

    // int4 state
    mqtt_int4 int4_value;
    uint8_t int4_length;

    // binary state
    mqtt_int2 binary_length;
    mqtt_int2 binary_total_size;
    uint8_t binary_total_size_length;
    size_t binary_start_index;
    unsigned int binary_start_index_set : 1;

    // utf8 string state
    uint32_t utf8_state;
    mqtt_utf8_code_point utf8_code_point;
    mqtt_utf8_code_point last_utf8_code_point;

    // utf8 string pair state
    size_t utf8_string_pair_length;

    // properties state
    mqtt_intv current_property;
    mqtt_intv properties_length;
    uint64_t seen_properties;
    uint64_t allowed_properties;

    // subscription state
    unsigned int shared_subscription : 1;

  } decoder;

  struct {
    mqtt_int2 send_quota;
    mqtt_int2 send_maximum;
    mqtt_int4 maximum_packet_size;
    mqtt_int2 topic_alias_maximum;
    mqtt_byte maximum_qos : 2;
    unsigned int retain_available : 1;
    unsigned int wildcard_subscription_available : 1;
    unsigned int subscription_identifiers_available : 1;
    unsigned int shared_subscription_available : 1;
  } encoder;
};

/**
 * Constants
 */

static const uint64_t MQTT_PROPERTIES_FLAG = 1u;
static const uint64_t MQTT_AUTH_PROPERTIES =
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);
static const uint64_t MQTT_CONNACK_PROPERTIES =
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA);

static const uint64_t MQTT_CONNECT_PROPERTIES =
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE);

static const uint64_t MQTT_CONNECT_WILL_PROPERTIES =
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);

static const uint64_t MQTT_DISCONNECT_PROPERTIES =
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE);

static const uint64_t MQTT_PUBACK_PROPERTIES =
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);

static const uint64_t MQTT_PUBCOMP_PROPERTIES =
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);

static const uint64_t MQTT_PUBLISH_PROPERTIES =
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE);

static const uint64_t MQTT_PUBREC_PROPERTIES =
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);

static const uint64_t MQTT_PUBREL_PROPERTIES =
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);

static const uint64_t MQTT_SUBACK_PROPERTIES =
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);

static const uint64_t MQTT_SUBSCRIBE_PROPERTIES =
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);

static const uint64_t MQTT_UNSUBACK_PROPERTIES =
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
    (MQTT_PROPERTIES_FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);

static const uint64_t MQTT_UNSUBSCRIBE_PROPERTIES = MQTT_PROPERTIES_FLAG
                                                    << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY;

static const char *MQTT_REASON_BAD_HEADER_FLAGS = "Invalid header flags found.";
static const char *MQTT_REASON_BAD_PACKET_TYPE = "Unrecognized packet type.";
static const char *MQTT_REASON_BAD_PACKET_LENGTH = "Invalid or incorrect packet length.";
static const char *MQTT_REASON_BAD_PROTOCOL_NAME = "Unsupported protocol name found.";
static const char *MQTT_REASON_BAD_PROTOCOL_VERSION = "Unsupported protocol version found.";
static const char *MQTT_REASON_BAD_REASON_CODE = "Invalid reason code found.";
static const char *MQTT_REASON_BAD_WILL_FLAGS = "Invalid will flags found.";
static const char *MQTT_REASON_BAD_KEEP_ALIVE = "Could not decode keep alive value.";
static const char *MQTT_REASON_BAD_PACKET_IDENTIFIER = "Could not decode packet identifier value.";
static const char *MQTT_REASON_BAD_SUBSCRIPTION_OPTIONS = "Invalid subscription options found.";
static const char *MQTT_REASON_BAD_PROPERTIES_LENGTH = "Invalid or incorrect properties length.";
static const char *MQTT_REASON_BAD_VALUE = "Value does not meet the expected constraints.";
static const char *MQTT_REASON_MISSING_TOPIC_FILTER = "At least one topic filter is required.";
static const char *MQTT_REASON_MISSING_PROPERTIES = "Properties length cannot be zero.";
static const char *MQTT_REASON_MISSING_REASON_CODE = "At least one reason code is required.";
static const char *MQTT_REASON_PROPERTY_NOT_ALLOWED = "A property was found that is not allowed in this packet type.";
static const char *MQTT_REASON_PROPERTY_NOT_REPEATABLE = "An illegally repeating property was found.";
static const char *MQTT_REASON_TOO_MANY_PACKETS = "The Receive Maximum was exceeded.";
static const char *MQTT_REASON_PACKET_TOO_LARGE = "Packet is too large.";
static const char *MQTT_REASON_CONNECT_ALREADY_RECEIVED = "Already received a connect packet.";
static const char *MQTT_REASON_CONNECT_NOT_ALLOWED = "Clients cannot receive connect packets.";
static const char *MQTT_REASON_CONNACK_ALREADY_RECEIVED = "Already received a connack packet.";
static const char *MQTT_REASON_CONNACK_NOT_ALLOWED = "Servers cannot receive connack packets.";
static const char *MQTT_REASON_CONNECT_NOT_SENT = "Connect packet must be sent first.";
static const char *MQTT_REASON_CONNACK_NOT_SENT = "Connack packet must be sent first.";
static const char *MQTT_REASON_DISCONNECT_WITHOUT_CONNECT = "A disconnect packet was received without a successful connection.";
static const char *MQTT_REASON_RESERVED_FLAG_SET = "Reserved flags cannot be set.";
static const char *MQTT_REASON_NO_AUTHENTICATION_METHOD = "No Authentication Method property was found.";
static const char *MQTT_REASON_CALLBACK_ERROR = "The server encountered an error while parsing.";

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_H
