#ifndef MQTT_CODEC_INTERNAL_H
#define MQTT_CODEC_INTERNAL_H

#include "mqtt_codec/mqtt_codec.h"

/*
 * The source files share these functions, so the functions have external linkage. Their names start with
 * mqtt_codec__ so that they cannot clash with a name in the application or in another MQTT library.
 */

/* The packets and parts of packets that can carry properties. */
typedef enum {
  MQTT_PROPERTIES_CONNECT,
  MQTT_PROPERTIES_WILL,
  MQTT_PROPERTIES_CONNACK,
  MQTT_PROPERTIES_PUBLISH,
  MQTT_PROPERTIES_ACK,
  MQTT_PROPERTIES_SUBSCRIBE,
  MQTT_PROPERTIES_SUBACK,
  MQTT_PROPERTIES_UNSUBSCRIBE,
  MQTT_PROPERTIES_UNSUBACK,
  MQTT_PROPERTIES_DISCONNECT,
  MQTT_PROPERTIES_AUTH
} mqtt_properties_context;

typedef enum {
  MQTT_PROPERTY_TYPE_UNKNOWN,
  MQTT_PROPERTY_TYPE_BYTE,
  MQTT_PROPERTY_TYPE_INT2,
  MQTT_PROPERTY_TYPE_INT4,
  MQTT_PROPERTY_TYPE_INTV,
  MQTT_PROPERTY_TYPE_UTF8_STRING,
  MQTT_PROPERTY_TYPE_BINARY,
  MQTT_PROPERTY_TYPE_STRING_PAIR
} mqtt_property_type;

/* The highest property identifier. Every identifier fits in the 64-bit property masks. */
#define MQTT_PROPERTY_IDENTIFIER_MAX 0x2Au

/* Who sends a packet. */
typedef enum { MQTT_SENDER_CLIENT, MQTT_SENDER_SERVER } mqtt_sender;

/**
 * RULES (rules.c)
 *
 * The rules that the decoder and the encoder share. Each check returns 0 when the input follows the rule, or the
 * Reason Code of the error.
 */

mqtt_utf8_string mqtt_codec__text(const char *text);

mqtt_property_type mqtt_codec__property_type_of(mqtt_intv identifier);
/* The properties that a context allows, as a mask of MQTT_PROPERTY bits. */
uint64_t mqtt_codec__properties_allowed(mqtt_properties_context context);
/* 1 when the property can appear more than once in the context. */
int mqtt_codec__property_repeatable(mqtt_intv identifier, mqtt_properties_context context);
/* The context for the properties of an acknowledgement or other packet type. */

/* 1 when the sender can use the Reason Code in the packet type on a connection of this version. */
int mqtt_codec__reason_code_valid(mqtt_packet_type type, mqtt_byte reason_code, mqtt_byte version, mqtt_sender sender);

/**
 * 1 when the sender can send an AUTH with this Reason Code now. The exchange takes turns [MQTT-4.12.0-3]. Only the
 * client starts one after the CONNACK, with Re-authenticate [MQTT-4.12.1-1]. The server ends a re-authentication
 * with Success, and ends the first authentication with the CONNACK.
 */
int mqtt_codec__auth_reason_code_allowed(const mqtt_codec *codec, mqtt_byte reason_code, mqtt_sender sender);
/* Records an AUTH that passed the checks, so that the next AUTH must come from the other side. */
void mqtt_codec__after_auth(mqtt_codec *codec, mqtt_byte reason_code);

/* Checks that a packet of this type can pass from the sender, given the connection state. */
mqtt_reason_code mqtt_codec__check_flow(const mqtt_codec *codec, mqtt_packet_type type, mqtt_sender sender);

/* Checks the value of a numeric property. `limit_topic_alias` is the Topic Alias Maximum that applies. */
mqtt_reason_code mqtt_codec__check_number_property(mqtt_intv identifier, uint32_t value, mqtt_int2 topic_alias_maximum);

/* 1 when Request Problem Information 0 forbids a Reason String or User Property in the context. */
int mqtt_codec__problem_information_forbidden(
    const mqtt_codec *codec, mqtt_properties_context context, mqtt_sender sender);

/**
 * UTF-8 (rules.c)
 */

#define MQTT_UTF8_ACCEPT 0u

/* Ways to check UTF-8. */
#define MQTT_UTF8_STRING 1u   /* A UTF-8 Encoded String: no U+0000. */
#define MQTT_UTF8_CONTROLS 2u /* Also reject control characters and non-characters. */

/* Reads one byte. Returns 0, or 1 when the bytes so far are not valid. */
int mqtt_codec__utf8_step(uint32_t *state, mqtt_utf8_code_point *code_point, mqtt_byte byte, unsigned int mode);
/* Checks a whole buffer. Returns 0, or 1 when it is not valid. */
int mqtt_codec__utf8_check(const mqtt_byte *data, size_t length, unsigned int mode);

/**
 * TOPICS (rules.c)
 */

#define MQTT_TOPIC_NAME 0u
#define MQTT_TOPIC_FILTER 1u
#define MQTT_TOPIC_FILTER_SHARED 2u /* An MQTT 5.0 Topic Filter, which can be a Shared Subscription. */

void mqtt_codec__topic_init(mqtt_private_topic_state *topic, uint8_t kind);
/* Reads one byte. Returns 0, or MQTT_REASON_CODE_PROTOCOL_ERROR when a wildcard or ShareName is not valid. */
mqtt_reason_code mqtt_codec__topic_step(mqtt_private_topic_state *topic, mqtt_byte byte);
/* Checks the end. Returns 0 or MQTT_REASON_CODE_PROTOCOL_ERROR. An empty Topic Name passes. */
mqtt_reason_code mqtt_codec__topic_finish(const mqtt_private_topic_state *topic);

/**
 * HASH (rules.c)
 */

#define MQTT_HASH_INIT 0xcbf29ce484222325u
uint64_t mqtt_codec__hash_step(uint64_t hash, mqtt_byte byte);
uint64_t mqtt_codec__hash(const mqtt_byte *data, size_t length);

/* The packet that mqtt_codec_encode accepts after the decoder found an error. */
#define MQTT_ERROR_REPLY_NONE 0u
#define MQTT_ERROR_REPLY_CONNACK 1u
#define MQTT_ERROR_REPLY_DISCONNECT 2u

/**
 * LIMITS (codec.c)
 */

void mqtt_codec__limits_default(mqtt_codec_limits *limits);
/* Updates send_quota from the peer's Receive Maximum and the PUBLISH packets in flight. */
void mqtt_codec__update_send_quota(mqtt_codec *codec);

/* The MQTT 3.1.1 Connect Return Code with the same meaning as the Reason Code, or -1 when there is none. */
int mqtt_codec__connect_return_code(mqtt_reason_code reason_code);

#endif // MQTT_CODEC_INTERNAL_H
