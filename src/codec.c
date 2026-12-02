#include "internal.h"

#include <string.h>

void mqtt_codec_settings_init(mqtt_codec_settings *settings) {
  memset(settings, 0, sizeof(*settings));
}

void mqtt_codec__limits_default(mqtt_codec_limits *limits) {
  memset(limits, 0, sizeof(*limits));
  limits->receive_maximum = MQTT_MAX_INT2;
  limits->maximum_packet_size = MQTT_MAX_PACKET_SIZE;
  limits->topic_alias_maximum = 0;
  limits->maximum_qos = 2;
  limits->retain_available = 1;
  limits->wildcard_subscription_available = 1;
  limits->subscription_identifiers_available = 1;
  limits->shared_subscription_available = 1;
}

void mqtt_codec_init(mqtt_codec *codec, mqtt_codec_mode mode, mqtt_codec_settings *settings, void *context) {
  memset(codec, 0, sizeof(*codec));
  codec->mode = mode;
  codec->connection_state = MQTT_CODEC_CONNECTION_STATE_NEW;
  codec->settings = settings;
  codec->context = context;
  mqtt_codec__limits_default(&codec->local_limits);
  mqtt_codec__limits_default(&codec->peer_limits);
  codec->session.request_problem_information = 1;
  codec->session.connect_session_expiry_zero = 1;
  codec->decoder.stop_result = MQTT_RESULT_DONE;
  mqtt_codec__update_send_quota(codec);
}

void mqtt_codec__update_send_quota(mqtt_codec *codec) {
  mqtt_int2 maximum = codec->peer_limits.receive_maximum;
  mqtt_int2 used = codec->encoder.quota_used;
  codec->send_quota = used >= maximum ? 0 : (mqtt_int2)(maximum - used);
}

mqtt_result mqtt_codec_fail(mqtt_codec *codec, mqtt_reason_code reason_code, const char *reason_string) {
  /* A decoder error needs a Reason Code from 0x80 to 0xFF. A C caller can pass any value the enum holds. */
  int code = (int)reason_code;
  codec->decoder.reason_code = code >= 0x80 && code <= 0xFF ? reason_code : MQTT_REASON_CODE_UNSPECIFIED_ERROR;
  codec->decoder.reason_string = mqtt_codec__text(reason_string ? reason_string : "");
  codec->decoder.fail_called = 1;
  return MQTT_RESULT_ERROR;
}

int mqtt_codec__connect_return_code(mqtt_reason_code reason_code) {
  switch (reason_code) {
    case MQTT_REASON_CODE_SUCCESS:
      return MQTT_CONNECT_RETURN_CODE_ACCEPTED;
    case MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION:
      return MQTT_CONNECT_RETURN_CODE_UNACCEPTABLE_PROTOCOL_VERSION;
    case MQTT_REASON_CODE_CLIENT_IDENTIFIER_NOT_VALID:
      return MQTT_CONNECT_RETURN_CODE_IDENTIFIER_REJECTED;
    case MQTT_REASON_CODE_SERVER_UNAVAILABLE:
    case MQTT_REASON_CODE_SERVER_BUSY:
      return MQTT_CONNECT_RETURN_CODE_SERVER_UNAVAILABLE;
    case MQTT_REASON_CODE_BAD_USERNAME_OR_PASSWORD:
    case MQTT_REASON_CODE_BAD_AUTHENTICATION_METHOD:
      return MQTT_CONNECT_RETURN_CODE_BAD_USERNAME_OR_PASSWORD;
    case MQTT_REASON_CODE_NOT_AUTHORIZED:
    case MQTT_REASON_CODE_BANNED:
      return MQTT_CONNECT_RETURN_CODE_NOT_AUTHORIZED;
    default:
      return -1;
  }
}

mqtt_connect_return_code mqtt_reason_code_to_connect_return_code(mqtt_reason_code reason_code) {
  int code = mqtt_codec__connect_return_code(reason_code);
  return code < 0 ? MQTT_CONNECT_RETURN_CODE_SERVER_UNAVAILABLE : (mqtt_connect_return_code)code;
}

/* The Reason Code to report when the packet cannot carry the decoder's own code. */
static mqtt_byte reply_fallback(mqtt_reason_code reason_code) {
  switch (reason_code) {
    case MQTT_REASON_CODE_BAD_AUTHENTICATION_METHOD:
    case MQTT_REASON_CODE_RECEIVE_MAXIMUM_EXCEEDED:
    case MQTT_REASON_CODE_TOPIC_ALIAS_INVALID:
      return MQTT_REASON_CODE_PROTOCOL_ERROR;
    default:
      return MQTT_REASON_CODE_UNSPECIFIED_ERROR;
  }
}

/* The size of each reply. A reply has no properties, so its size never changes. */
enum {
  REPLY_SIZE_CONNACK_V311 = 4, /* 20 02 00 rc */
  REPLY_SIZE_CONNACK_V5 = 5,   /* 20 03 00 rc 00 */
  REPLY_SIZE_DISCONNECT = 3    /* e0 01 rc */
};

static uint32_t reply_size(const mqtt_codec *codec) {
  if (codec->session.error_reply == MQTT_ERROR_REPLY_DISCONNECT) {
    return REPLY_SIZE_DISCONNECT;
  }
  return codec->protocol_version == MQTT_PROTOCOL_VERSION_5 ? REPLY_SIZE_CONNACK_V5 : REPLY_SIZE_CONNACK_V311;
}

int mqtt_codec_error_reply(const mqtt_codec *codec, mqtt_message *message) {
  mqtt_reason_code reason_code = codec->decoder.reason_code;
  mqtt_sender sender = codec->mode == MQTT_CODEC_MODE_SERVER ? MQTT_SENDER_SERVER : MQTT_SENDER_CLIENT;
  mqtt_byte code;
  memset(message, 0, sizeof(*message));
  if (codec->session.error_reply != MQTT_ERROR_REPLY_NONE &&
      reply_size(codec) > codec->peer_limits.maximum_packet_size) {
    return 0;
  }
  switch (codec->session.error_reply) {
    case MQTT_ERROR_REPLY_CONNACK:
      message->type = MQTT_PACKET_TYPE_CONNACK;
      if (codec->protocol_version != MQTT_PROTOCOL_VERSION_5) {
        message->body.connack.reason_code = (mqtt_byte)mqtt_reason_code_to_connect_return_code(reason_code);
        return 1;
      }
      code = (mqtt_byte)reason_code;
      message->body.connack.reason_code =
          mqtt_codec__reason_code_valid(MQTT_PACKET_TYPE_CONNACK, code, MQTT_PROTOCOL_VERSION_5, sender)
              ? code
              : reply_fallback(reason_code);
      return 1;
    case MQTT_ERROR_REPLY_DISCONNECT:
      message->type = MQTT_PACKET_TYPE_DISCONNECT;
      code = (mqtt_byte)reason_code;
      message->body.disconnect.reason_code =
          mqtt_codec__reason_code_valid(MQTT_PACKET_TYPE_DISCONNECT, code, MQTT_PROTOCOL_VERSION_5, sender)
              ? code
              : reply_fallback(reason_code);
      return 1;
    default:
      return 0;
  }
}
