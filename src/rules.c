#include "internal.h"

#include <string.h>

mqtt_utf8_string mqtt_codec__text(const char *text) {
  mqtt_utf8_string string;
  string.length = (mqtt_int2)strlen(text);
  string.data = (const mqtt_byte *)text;
  return string;
}

/**
 * PROPERTIES
 */

mqtt_property_type mqtt_codec__property_type_of(mqtt_intv identifier) {
  switch (identifier) {
    case MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR:
    case MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION:
    case MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION:
    case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS:
    case MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE:
    case MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE:
    case MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE:
    case MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE:
      return MQTT_PROPERTY_TYPE_BYTE;
    case MQTT_PROPERTY_IDENTIFIER_SERVER_KEEP_ALIVE:
    case MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM:
    case MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM:
    case MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS:
      return MQTT_PROPERTY_TYPE_INT2;
    case MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL:
    case MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL:
    case MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL:
    case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE:
      return MQTT_PROPERTY_TYPE_INT4;
    case MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER:
      return MQTT_PROPERTY_TYPE_INTV;
    case MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE:
    case MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC:
    case MQTT_PROPERTY_IDENTIFIER_ASSIGNED_CLIENT_IDENTIFIER:
    case MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD:
    case MQTT_PROPERTY_IDENTIFIER_RESPONSE_INFORMATION:
    case MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE:
    case MQTT_PROPERTY_IDENTIFIER_REASON_STRING:
      return MQTT_PROPERTY_TYPE_UTF8_STRING;
    case MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA:
    case MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA:
      return MQTT_PROPERTY_TYPE_BINARY;
    case MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY:
      return MQTT_PROPERTY_TYPE_STRING_PAIR;
    default:
      return MQTT_PROPERTY_TYPE_UNKNOWN;
  }
}

#define P(identifier) MQTT_PROPERTY(MQTT_PROPERTY_IDENTIFIER_##identifier)

/* The rows of the property table in the MQTT 5.0 specification, by packet. */
uint64_t mqtt_codec__properties_allowed(mqtt_properties_context context) {
  switch (context) {
    case MQTT_PROPERTIES_CONNECT:
      return P(SESSION_EXPIRY_INTERVAL) | P(AUTHENTICATION_METHOD) | P(AUTHENTICATION_DATA) |
             P(REQUEST_PROBLEM_INFORMATION) | P(REQUEST_RESPONSE_INFORMATION) | P(RECEIVE_MAXIMUM) |
             P(TOPIC_ALIAS_MAXIMUM) | P(USER_PROPERTY) | P(MAXIMUM_PACKET_SIZE);
    case MQTT_PROPERTIES_WILL:
      return P(PAYLOAD_FORMAT_INDICATOR) | P(MESSAGE_EXPIRY_INTERVAL) | P(CONTENT_TYPE) | P(RESPONSE_TOPIC) |
             P(CORRELATION_DATA) | P(WILL_DELAY_INTERVAL) | P(USER_PROPERTY);
    case MQTT_PROPERTIES_CONNACK:
      return P(SESSION_EXPIRY_INTERVAL) | P(ASSIGNED_CLIENT_IDENTIFIER) | P(SERVER_KEEP_ALIVE) |
             P(AUTHENTICATION_METHOD) | P(AUTHENTICATION_DATA) | P(RESPONSE_INFORMATION) | P(SERVER_REFERENCE) |
             P(REASON_STRING) | P(RECEIVE_MAXIMUM) | P(TOPIC_ALIAS_MAXIMUM) | P(MAXIMUM_QOS) | P(RETAIN_AVAILABLE) |
             P(USER_PROPERTY) | P(MAXIMUM_PACKET_SIZE) | P(WILDCARD_SUBSCRIPTION_AVAILABLE) |
             P(SUBSCRIPTION_IDENTIFIER_AVAILABLE) | P(SHARED_SUBSCRIPTION_AVAILABLE);
    case MQTT_PROPERTIES_PUBLISH:
      return P(PAYLOAD_FORMAT_INDICATOR) | P(MESSAGE_EXPIRY_INTERVAL) | P(CONTENT_TYPE) | P(RESPONSE_TOPIC) |
             P(CORRELATION_DATA) | P(SUBSCRIPTION_IDENTIFIER) | P(TOPIC_ALIAS) | P(USER_PROPERTY);
    case MQTT_PROPERTIES_ACK:
    case MQTT_PROPERTIES_SUBACK:
    case MQTT_PROPERTIES_UNSUBACK:
      return P(REASON_STRING) | P(USER_PROPERTY);
    case MQTT_PROPERTIES_SUBSCRIBE:
      return P(SUBSCRIPTION_IDENTIFIER) | P(USER_PROPERTY);
    case MQTT_PROPERTIES_UNSUBSCRIBE:
      return P(USER_PROPERTY);
    case MQTT_PROPERTIES_DISCONNECT:
      return P(SESSION_EXPIRY_INTERVAL) | P(SERVER_REFERENCE) | P(REASON_STRING) | P(USER_PROPERTY);
    case MQTT_PROPERTIES_AUTH:
      return P(AUTHENTICATION_METHOD) | P(AUTHENTICATION_DATA) | P(REASON_STRING) | P(USER_PROPERTY);
  }
  return 0;
}

int mqtt_codec__property_repeatable(mqtt_intv identifier, mqtt_properties_context context) {
  return identifier == MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY ||
         (identifier == MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER && context == MQTT_PROPERTIES_PUBLISH);
}

mqtt_reason_code mqtt_codec__check_number_property(
    mqtt_intv identifier, uint32_t value, mqtt_int2 topic_alias_maximum) {
  switch (identifier) {
    case MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR:
    case MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION:
    case MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION:
    case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_QOS:
    case MQTT_PROPERTY_IDENTIFIER_RETAIN_AVAILABLE:
    case MQTT_PROPERTY_IDENTIFIER_WILDCARD_SUBSCRIPTION_AVAILABLE:
    case MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER_AVAILABLE:
    case MQTT_PROPERTY_IDENTIFIER_SHARED_SUBSCRIPTION_AVAILABLE:
      return value > 1 ? MQTT_REASON_CODE_PROTOCOL_ERROR : MQTT_REASON_CODE_SUCCESS;
    case MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM:
    case MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE:
      return value == 0 ? MQTT_REASON_CODE_PROTOCOL_ERROR : MQTT_REASON_CODE_SUCCESS;
    case MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER:
      return value == 0 || value > MQTT_MAX_INTV ? MQTT_REASON_CODE_PROTOCOL_ERROR : MQTT_REASON_CODE_SUCCESS;
    case MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS:
      return value == 0 || value > topic_alias_maximum ? MQTT_REASON_CODE_TOPIC_ALIAS_INVALID
                                                       : MQTT_REASON_CODE_SUCCESS;
    default:
      return MQTT_REASON_CODE_SUCCESS;
  }
}

int mqtt_codec__problem_information_forbidden(
    const mqtt_codec *codec, mqtt_properties_context context, mqtt_sender sender) {
  return sender == MQTT_SENDER_SERVER && !codec->session.request_problem_information &&
         context != MQTT_PROPERTIES_PUBLISH && context != MQTT_PROPERTIES_CONNACK &&
         context != MQTT_PROPERTIES_DISCONNECT;
}

/**
 * REASON CODES
 */

/* clang-format off */
static const mqtt_byte CONNACK_CODES[] = { 0x00, 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A,
  0x8C, 0x90, 0x95, 0x97, 0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9F };
static const mqtt_byte PUBACK_CODES[] = { 0x00, 0x80, 0x83, 0x87, 0x90, 0x91, 0x97, 0x99 };
static const mqtt_byte PUBACK_SERVER_CODES[] = { 0x10 };
static const mqtt_byte PUBREL_CODES[] = { 0x00, 0x92 };
static const mqtt_byte SUBACK_CODES[] = { 0x00, 0x01, 0x02, 0x80, 0x83, 0x87, 0x8F, 0x91, 0x97, 0x9E, 0xA1, 0xA2 };
static const mqtt_byte SUBACK_V311_CODES[] = { 0x00, 0x01, 0x02, 0x80 };
static const mqtt_byte UNSUBACK_CODES[] = { 0x00, 0x11, 0x80, 0x83, 0x87, 0x8F, 0x91 };
static const mqtt_byte DISCONNECT_CODES[] = { 0x00, 0x80, 0x81, 0x82, 0x83, 0x90, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98,
  0x99 };
static const mqtt_byte DISCONNECT_CLIENT_CODES[] = { 0x04 };
static const mqtt_byte DISCONNECT_SERVER_CODES[] = { 0x87, 0x89, 0x8B, 0x8D, 0x8E, 0x8F, 0x9A, 0x9B, 0x9C, 0x9D, 0x9E,
  0x9F, 0xA0, 0xA1, 0xA2 };
static const mqtt_byte AUTH_CODES[] = { 0x18 };
static const mqtt_byte AUTH_CLIENT_CODES[] = { 0x19 };
static const mqtt_byte AUTH_SERVER_CODES[] = { 0x00 };
/* clang-format on */

#define IN(list, code) in_list(list, sizeof(list), code)

static int in_list(const mqtt_byte *list, size_t count, mqtt_byte code) {
  size_t i;
  for (i = 0; i < count; i++) {
    if (list[i] == code) {
      return 1;
    }
  }
  return 0;
}

int mqtt_codec__reason_code_valid(mqtt_packet_type type, mqtt_byte reason_code, mqtt_byte version, mqtt_sender sender) {
  int client = sender == MQTT_SENDER_CLIENT;
  if (version == MQTT_PROTOCOL_VERSION_3_1_1) {
    switch (type) {
      case MQTT_PACKET_TYPE_CONNACK:
        return reason_code <= MQTT_CONNECT_RETURN_CODE_NOT_AUTHORIZED;
      case MQTT_PACKET_TYPE_SUBACK:
        return IN(SUBACK_V311_CODES, reason_code);
      default:
        return reason_code == 0;
    }
  }
  switch (type) {
    case MQTT_PACKET_TYPE_CONNACK:
      return IN(CONNACK_CODES, reason_code);
    case MQTT_PACKET_TYPE_PUBACK:
    case MQTT_PACKET_TYPE_PUBREC:
      return IN(PUBACK_CODES, reason_code) || (!client && IN(PUBACK_SERVER_CODES, reason_code));
    case MQTT_PACKET_TYPE_PUBREL:
    case MQTT_PACKET_TYPE_PUBCOMP:
      return IN(PUBREL_CODES, reason_code);
    case MQTT_PACKET_TYPE_SUBACK:
      return IN(SUBACK_CODES, reason_code);
    case MQTT_PACKET_TYPE_UNSUBACK:
      return IN(UNSUBACK_CODES, reason_code);
    case MQTT_PACKET_TYPE_DISCONNECT:
      return IN(DISCONNECT_CODES, reason_code) ||
             (client ? IN(DISCONNECT_CLIENT_CODES, reason_code) : IN(DISCONNECT_SERVER_CODES, reason_code));
    case MQTT_PACKET_TYPE_AUTH:
      return IN(AUTH_CODES, reason_code) ||
             (client ? IN(AUTH_CLIENT_CODES, reason_code) : IN(AUTH_SERVER_CODES, reason_code));
    default:
      return 0;
  }
}

int mqtt_codec__auth_reason_code_allowed(const mqtt_codec *codec, mqtt_byte reason_code, mqtt_sender sender) {
  int client = sender == MQTT_SENDER_CLIENT;
  int connected = codec->connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED;
  if (!codec->session.authenticating) {
    return client && connected && reason_code == MQTT_REASON_CODE_REAUTHENTICATE;
  }
  if (client != (int)codec->session.client_auth_turn) {
    return 0;
  }
  if (client) {
    return reason_code == MQTT_REASON_CODE_CONTINUE_AUTHENTICATION;
  }
  return reason_code == MQTT_REASON_CODE_CONTINUE_AUTHENTICATION ||
         (connected && reason_code == MQTT_REASON_CODE_SUCCESS);
}

void mqtt_codec__after_auth(mqtt_codec *codec, mqtt_byte reason_code) {
  if (reason_code == MQTT_REASON_CODE_REAUTHENTICATE) {
    codec->session.authenticating = 1;
    codec->session.client_auth_turn = 0;
  } else if (reason_code == MQTT_REASON_CODE_CONTINUE_AUTHENTICATION) {
    codec->session.client_auth_turn = !codec->session.client_auth_turn;
  } else {
    codec->session.authenticating = 0;
    codec->session.client_auth_turn = 0;
  }
}

/**
 * CONNECTION STATE
 */

/* 1 when the sender may ever send the packet type on a connection of this version. */
static int direction_allowed(mqtt_packet_type type, mqtt_sender sender, mqtt_byte version) {
  int client = sender == MQTT_SENDER_CLIENT;
  switch (type) {
    case MQTT_PACKET_TYPE_CONNECT:
    case MQTT_PACKET_TYPE_SUBSCRIBE:
    case MQTT_PACKET_TYPE_UNSUBSCRIBE:
    case MQTT_PACKET_TYPE_PINGREQ:
      return client;
    case MQTT_PACKET_TYPE_CONNACK:
    case MQTT_PACKET_TYPE_SUBACK:
    case MQTT_PACKET_TYPE_UNSUBACK:
    case MQTT_PACKET_TYPE_PINGRESP:
      return !client;
    case MQTT_PACKET_TYPE_DISCONNECT:
      return client || version == MQTT_PROTOCOL_VERSION_5;
    case MQTT_PACKET_TYPE_AUTH:
      return version == MQTT_PROTOCOL_VERSION_5;
    case MQTT_PACKET_TYPE_PUBLISH:
    case MQTT_PACKET_TYPE_PUBACK:
    case MQTT_PACKET_TYPE_PUBREC:
    case MQTT_PACKET_TYPE_PUBREL:
    case MQTT_PACKET_TYPE_PUBCOMP:
      return 1;
  }
  return 0;
}

mqtt_reason_code mqtt_codec__check_flow(const mqtt_codec *codec, mqtt_packet_type type, mqtt_sender sender) {
  int enhanced = codec->session.enhanced_authentication;
  switch (codec->connection_state) {
    case MQTT_CODEC_CONNECTION_STATE_NEW:
      if (type == MQTT_PACKET_TYPE_CONNECT && sender == MQTT_SENDER_CLIENT) {
        return MQTT_REASON_CODE_SUCCESS;
      }
      return MQTT_REASON_CODE_PROTOCOL_ERROR;
    case MQTT_CODEC_CONNECTION_STATE_CONNECTING:
      if (!direction_allowed(type, sender, codec->protocol_version) || type == MQTT_PACKET_TYPE_CONNECT) {
        return MQTT_REASON_CODE_PROTOCOL_ERROR;
      }
      if (sender == MQTT_SENDER_CLIENT) {
        if (enhanced && type != MQTT_PACKET_TYPE_AUTH && type != MQTT_PACKET_TYPE_DISCONNECT) {
          return MQTT_REASON_CODE_PROTOCOL_ERROR;
        }
        if (!enhanced && type == MQTT_PACKET_TYPE_AUTH) {
          return MQTT_REASON_CODE_PROTOCOL_ERROR;
        }
        return MQTT_REASON_CODE_SUCCESS;
      }
      if (type == MQTT_PACKET_TYPE_CONNACK || (enhanced && type == MQTT_PACKET_TYPE_AUTH)) {
        return MQTT_REASON_CODE_SUCCESS;
      }
      return MQTT_REASON_CODE_PROTOCOL_ERROR;
    case MQTT_CODEC_CONNECTION_STATE_CONNECTED:
      if (!direction_allowed(type, sender, codec->protocol_version) || type == MQTT_PACKET_TYPE_CONNECT ||
          type == MQTT_PACKET_TYPE_CONNACK || (type == MQTT_PACKET_TYPE_AUTH && !enhanced)) {
        return MQTT_REASON_CODE_PROTOCOL_ERROR;
      }
      return MQTT_REASON_CODE_SUCCESS;
    case MQTT_CODEC_CONNECTION_STATE_CLOSED:
      return MQTT_REASON_CODE_PROTOCOL_ERROR;
  }
  return MQTT_REASON_CODE_PROTOCOL_ERROR;
}

/**
 * UTF-8
 *
 * The decoder is the DFA by Bjoern Hoehrmann, which rejects overlong forms, surrogates, and code points above
 * U+10FFFF. See http://bjoern.hoehrmann.de/utf-8/decoder/dfa/ for details.
 *
 * Copyright (c) 2008-2010 Bjoern Hoehrmann <bjoern@hoehrmann.de>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
 * documentation files (the "Software"), to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and
 * to permit persons to whom the Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all copies or substantial portions of
 * the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO
 * THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
 * CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
 * IN THE SOFTWARE.
 */

#define UTF8_REJECT 12u

// clang-format off
static const uint8_t utf8d[] = {
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,  9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,
  7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,  7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,
  8,8,2,2,2,2,2,2,2,2,2,2,2,2,2,2,  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  10,3,3,3,3,3,3,3,3,3,3,3,3,4,3,3, 11,6,6,6,5,8,8,8,8,8,8,8,8,8,8,8,

  0,12,24,36,60,96,84,12,12,12,48,72, 12,12,12,12,12,12,12,12,12,12,12,12,
  12, 0,12,12,12,12,12, 0,12, 0,12,12, 12,24,12,12,12,12,12,24,12,24,12,12,
  12,12,12,12,12,12,12,24,12,12,12,12, 12,24,12,12,12,12,12,12,12,24,12,12,
  12,12,12,12,12,12,12,36,12,36,12,12, 12,36,12,12,12,12,12,36,12,36,12,12,
  12,36,12,12,12,12,12,12,12,12,12,12,
};
// clang-format on

static int is_control_or_noncharacter(mqtt_utf8_code_point c) {
  return (c >= 0x01u && c <= 0x1Fu) || (c >= 0x7Fu && c <= 0x9Fu) || (c >= 0xFDD0u && c <= 0xFDEFu) ||
         (c & 0xFFFEu) == 0xFFFEu;
}

int mqtt_codec__utf8_step(uint32_t *state, mqtt_utf8_code_point *code_point, mqtt_byte byte, unsigned int mode) {
  uint32_t type = utf8d[byte];
  *code_point = (*state != MQTT_UTF8_ACCEPT) ? (byte & 0x3Fu) | (*code_point << 6u) : (0xFFu >> type) & byte;
  *state = utf8d[256u + *state + type];
  if (*state == UTF8_REJECT) {
    return 1;
  }
  if (*state == MQTT_UTF8_ACCEPT) {
    if ((mode & MQTT_UTF8_STRING) && *code_point == 0) {
      return 1;
    }
    if ((mode & MQTT_UTF8_CONTROLS) && is_control_or_noncharacter(*code_point)) {
      return 1;
    }
  }
  return 0;
}

int mqtt_codec__utf8_check(const mqtt_byte *data, size_t length, unsigned int mode) {
  uint32_t state = MQTT_UTF8_ACCEPT;
  mqtt_utf8_code_point code_point = 0;
  size_t i;
  for (i = 0; i < length; i++) {
    if (mqtt_codec__utf8_step(&state, &code_point, data[i], mode)) {
      return 1;
    }
  }
  return state != MQTT_UTF8_ACCEPT;
}

/**
 * TOPICS
 *
 * Wildcards and separators are ASCII, and a multi-byte UTF-8 character never contains an ASCII byte, so the checks
 * read bytes.
 */

static const char SHARE_PREFIX[] = "$share/";
#define SHARE_PREFIX_LENGTH 7u
#define PREFIX_MISMATCH 0xFFu

static void reset_level(mqtt_private_topic_state *topic) {
  topic->level_start = 1;
  topic->after_plus = 0;
  topic->after_hash = 0;
  topic->length = 0;
}

void mqtt_codec__topic_init(mqtt_private_topic_state *topic, uint8_t kind) {
  memset(topic, 0, sizeof(*topic));
  topic->kind = kind;
  topic->prefix = kind == MQTT_TOPIC_FILTER_SHARED ? 0 : PREFIX_MISMATCH;
  reset_level(topic);
}

mqtt_reason_code mqtt_codec__topic_step(mqtt_private_topic_state *topic, mqtt_byte byte) {
  if (topic->prefix < SHARE_PREFIX_LENGTH) {
    if (byte == (mqtt_byte)SHARE_PREFIX[topic->prefix]) {
      topic->prefix++;
      if (topic->prefix == SHARE_PREFIX_LENGTH) {
        topic->shared = 1;
        topic->share_name = 1;
        return MQTT_REASON_CODE_SUCCESS;
      }
    } else {
      topic->prefix = PREFIX_MISMATCH;
    }
  }
  if (topic->share_name) {
    if (byte == '/') {
      if (topic->share_name_length == 0) {
        return MQTT_REASON_CODE_PROTOCOL_ERROR;
      }
      topic->share_name = 0;
      reset_level(topic);
      return MQTT_REASON_CODE_SUCCESS;
    }
    if (byte == '+' || byte == '#') {
      return MQTT_REASON_CODE_PROTOCOL_ERROR;
    }
    topic->share_name_length++;
    return MQTT_REASON_CODE_SUCCESS;
  }
  topic->length++;
  if (topic->kind == MQTT_TOPIC_NAME) {
    return byte == '+' || byte == '#' ? MQTT_REASON_CODE_PROTOCOL_ERROR : MQTT_REASON_CODE_SUCCESS;
  }
  if (topic->after_hash || (topic->after_plus && byte != '/')) {
    return MQTT_REASON_CODE_PROTOCOL_ERROR;
  }
  topic->after_plus = 0;
  if (byte == '+' || byte == '#') {
    if (!topic->level_start) {
      return MQTT_REASON_CODE_PROTOCOL_ERROR;
    }
    topic->wildcard = 1;
    topic->after_plus = byte == '+';
    topic->after_hash = byte == '#';
  }
  topic->level_start = byte == '/';
  return MQTT_REASON_CODE_SUCCESS;
}

mqtt_reason_code mqtt_codec__topic_finish(const mqtt_private_topic_state *topic) {
  if (topic->kind == MQTT_TOPIC_NAME) {
    return MQTT_REASON_CODE_SUCCESS;
  }
  if (topic->share_name || topic->length == 0) {
    return MQTT_REASON_CODE_PROTOCOL_ERROR;
  }
  return MQTT_REASON_CODE_SUCCESS;
}

/**
 * HASH
 *
 * FNV-1a, 64 bits. The codec compares Authentication Methods by hash, because it does not store them.
 */

uint64_t mqtt_codec__hash_step(uint64_t hash, mqtt_byte byte) {
  return (hash ^ byte) * 0x100000001b3u;
}

uint64_t mqtt_codec__hash(const mqtt_byte *data, size_t length) {
  uint64_t hash = MQTT_HASH_INIT;
  size_t i;
  for (i = 0; i < length; i++) {
    hash = mqtt_codec__hash_step(hash, data[i]);
  }
  return hash;
}
