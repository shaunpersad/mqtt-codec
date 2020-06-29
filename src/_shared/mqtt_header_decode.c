#include "mqtt_header_decode.h"

#include "../packets/auth/mqtt_auth_decode.h"
#include "../packets/connack/mqtt_connack_decode.h"
#include "../packets/connect/mqtt_connect_decode.h"
#include "../packets/disconnect/mqtt_disconnect_decode.h"
#include "../packets/puback/mqtt_puback_decode.h"
#include "../packets/pubcomp/mqtt_pubcomp_decode.h"
#include "../packets/publish/mqtt_publish_decode.h"
#include "../packets/pubrec/mqtt_pubrec_decode.h"
#include "../packets/pubrel/mqtt_pubrel_decode.h"
#include "../packets/suback/mqtt_suback_decode.h"
#include "../packets/subscribe/mqtt_subscribe_decode.h"
#include "../packets/unsuback/mqtt_decode_unsuback.h"
#include "../packets/unsubscribe/mqtt_unsubscribe_decode.h"
#include "../types/intv/mqtt_intv_decode.h"
#include "mqtt_callbacks.h"
#include "mqtt_decode_error.h"
#include "string.h"

static const mqtt_decoder_state packet_type_to_state[16] = { NULL,
  mqtt_connect_decode_protocol_name,
  mqtt_connack_decode_acknowledge_flags,
  mqtt_publish_decode_topic_name,
  mqtt_puback_decode_packet_identifier,
  mqtt_pubrec_decode_packet_identifier,
  mqtt_pubrel_decode_packet_identifier,
  mqtt_pubcomp_decode_packet_identifier,
  mqtt_subscribe_decode_packet_identifier,
  mqtt_suback_decode_packet_identifier,
  mqtt_unsubscribe_decode_packet_identifier,
  mqtt_unsuback_decode_packet_identifier,
  mqtt_header_decode_first_byte,
  mqtt_header_decode_first_byte,
  mqtt_disconnect_decode_reason_code,
  mqtt_auth_decode_reason_code };

mqtt_result mqtt_header_decode_first_byte(mqtt_codec *codec, mqtt_byte byte) {
  memset(&(codec->decoder.packet), 0, sizeof(codec->decoder.packet));
  codec->decoder.packet.header.flags = (byte & 0xFu);
  codec->decoder.packet.header.type = (mqtt_packet_type)(byte >> 4u);
  codec->decoder.packet.remaining_length = 1 + 1; // this byte + 1 to keep going
  codec->decoder.state = mqtt_header_decode_remaining_length;

  // handle auth state depending on the mode
  switch (codec->mode) {
    case MQTT_CODEC_MODE_SERVER:
      if (codec->auth_state == MQTT_CODEC_AUTH_STATE_DISCONNECTED && codec->decoder.packet.header.type != MQTT_PACKET_TYPE_CONNECT) {
        return mqtt_decode_error(codec, MQTT_REASON_CONNECT_NOT_SENT, MQTT_REASON_CODE_PROTOCOL_ERROR);
      }
      break;
    case MQTT_CODEC_MODE_CLIENT:
      switch (codec->auth_state) {
        case MQTT_CODEC_AUTH_STATE_CLIENT_SENT_BASIC_CONNECT:
          if (codec->decoder.packet.header.type != MQTT_PACKET_TYPE_CONNACK) {
            return mqtt_decode_error(codec, MQTT_REASON_CONNACK_NOT_SENT, MQTT_REASON_CODE_PROTOCOL_ERROR);
          }
          break;
        case MQTT_CODEC_AUTH_STATE_CLIENT_SENT_ENHANCED_CONNECT:
          if (codec->decoder.packet.header.type != MQTT_PACKET_TYPE_CONNACK && codec->decoder.packet.header.type != MQTT_PACKET_TYPE_AUTH) {
            return mqtt_decode_error(codec, MQTT_REASON_CONNACK_NOT_SENT, MQTT_REASON_CODE_PROTOCOL_ERROR);
          }
          break;
        case MQTT_CODEC_AUTH_STATE_DISCONNECTED:
          return mqtt_decode_error(codec, MQTT_REASON_CONNECT_NOT_SENT, MQTT_REASON_CODE_PROTOCOL_ERROR);
          break;
        default:
          break;
      }
      break;
    default:
      break;
  }

  // handle the packet type
  switch (codec->decoder.packet.header.type) {
    case MQTT_PACKET_TYPE_AUTH:
      if (codec->decoder.packet.header.flags) {
        return mqtt_decode_error(codec, MQTT_REASON_BAD_HEADER_FLAGS, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      if (codec->protocol_version < 5) {
        return mqtt_decode_error(codec, MQTT_REASON_BAD_PACKET_TYPE, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      break;
    case MQTT_PACKET_TYPE_CONNECT:
      if (codec->decoder.packet.header.flags) {
        return mqtt_decode_error(codec, MQTT_REASON_BAD_HEADER_FLAGS, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      if (codec->mode == MQTT_CODEC_MODE_CLIENT) {
        return mqtt_decode_error(codec, MQTT_REASON_CONNECT_NOT_ALLOWED, MQTT_REASON_CODE_PROTOCOL_ERROR);
      }
      if (codec->auth_state > MQTT_CODEC_AUTH_STATE_DISCONNECTED) {
        return mqtt_decode_error(codec, MQTT_REASON_CONNECT_ALREADY_RECEIVED, MQTT_REASON_CODE_PROTOCOL_ERROR);
      }
      codec->auth_state = MQTT_CODEC_AUTH_STATE_SERVER_RECEIVED_BASIC_CONNECT;
      break;
    case MQTT_PACKET_TYPE_CONNACK:
      if (codec->decoder.packet.header.flags) {
        return mqtt_decode_error(codec, MQTT_REASON_BAD_HEADER_FLAGS, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      if (codec->mode == MQTT_CODEC_MODE_SERVER) {
        return mqtt_decode_error(codec, MQTT_REASON_CONNACK_NOT_ALLOWED, MQTT_REASON_CODE_PROTOCOL_ERROR);
      }
      if (codec->auth_state == MQTT_CODEC_AUTH_STATE_CLIENT_CONNECTED) {
        return mqtt_decode_error(codec, MQTT_REASON_CONNACK_ALREADY_RECEIVED, MQTT_REASON_CODE_PROTOCOL_ERROR);
      }
      codec->auth_state = MQTT_CODEC_AUTH_STATE_CLIENT_CONNECTED;
      break;
    case MQTT_PACKET_TYPE_DISCONNECT:
      if (codec->decoder.packet.header.flags) {
        mqtt_decode_error(codec, MQTT_REASON_BAD_HEADER_FLAGS, MQTT_REASON_CODE_MALFORMED_PACKET);
        return MQTT_RESULT_CLOSE_CONNECTION;
      }
      if (codec->auth_state != MQTT_CODEC_AUTH_STATE_CLIENT_CONNECTED && codec->auth_state != MQTT_CODEC_AUTH_STATE_SERVER_CONNECTED) {
        mqtt_decode_error(codec, MQTT_REASON_DISCONNECT_WITHOUT_CONNECT, MQTT_REASON_CODE_PROTOCOL_ERROR);
        return MQTT_RESULT_CLOSE_CONNECTION;
      }
      break;
    case MQTT_PACKET_TYPE_PUBACK:
    case MQTT_PACKET_TYPE_PUBREC:
    case MQTT_PACKET_TYPE_PUBCOMP:
    case MQTT_PACKET_TYPE_SUBACK:
    case MQTT_PACKET_TYPE_UNSUBACK:
    case MQTT_PACKET_TYPE_PINGREQ:
    case MQTT_PACKET_TYPE_PINGRESP:
      if (codec->decoder.packet.header.flags) {
        return mqtt_decode_error(codec, MQTT_REASON_BAD_HEADER_FLAGS, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      break;
    case MQTT_PACKET_TYPE_PUBREL:
    case MQTT_PACKET_TYPE_SUBSCRIBE:
    case MQTT_PACKET_TYPE_UNSUBSCRIBE:
      if (codec->decoder.packet.header.flags != 0x2u) {
        return mqtt_decode_error(codec, MQTT_REASON_BAD_HEADER_FLAGS, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      break;
    case MQTT_PACKET_TYPE_PUBLISH:
      codec->decoder.packet.body.publish.flags.dup = (codec->decoder.packet.header.flags & 0x8u) >> 3u;
      codec->decoder.packet.body.publish.flags.qos = (codec->decoder.packet.header.flags & 0x6u) >> 1u;
      codec->decoder.packet.body.publish.flags.retain = codec->decoder.packet.header.flags & 0x1u;
      if (codec->decoder.packet.body.publish.flags.qos == 3u) {
        return mqtt_decode_error(codec, MQTT_REASON_BAD_HEADER_FLAGS, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      break;
    default:
      return mqtt_decode_error(codec, MQTT_REASON_BAD_PACKET_TYPE, MQTT_REASON_CODE_MALFORMED_PACKET);
  }
  return MQTT_RESULT_DONE;
}

mqtt_result mqtt_header_decode_remaining_length(mqtt_codec *codec, mqtt_byte byte) {
  uint8_t intv_length = 4;
  mqtt_result result = mqtt_intv_decode(byte, &codec->decoder.intv_value, &codec->decoder.intv_length);
  if (result == MQTT_RESULT_ERROR) {
    return mqtt_decode_error(codec, "Could not decode variable integer value.", MQTT_REASON_CODE_MALFORMED_PACKET);
  }
  if (result != MQTT_RESULT_DONE) {
    codec->decoder.packet.remaining_length = 1 + 1; // this byte + 1 to keep going
    return result;
  }
  if (codec->decoder.intv_value <= 127) {
    intv_length = 1;
  } else if (codec->decoder.intv_value <= 16383) {
    intv_length = 2;
  } else if (codec->decoder.intv_value <= 2097151) {
    intv_length = 3;
  }
  codec->decoder.packet.remaining_length = codec->decoder.intv_value + 1; // this byte + actual remaining
  codec->decoder.packet.declared_remaining_length = codec->decoder.intv_value;
  codec->decoder.state = packet_type_to_state[codec->decoder.packet.header.type];
  if ((codec->decoder.intv_value + intv_length + 1) > codec->settings->max_packet_size) {
    return mqtt_decode_error(codec, MQTT_REASON_PACKET_TOO_LARGE, MQTT_REASON_CODE_PACKET_TOO_LARGE);
  }
  switch (codec->decoder.packet.header.type) {
    case MQTT_PACKET_TYPE_PUBLISH:
      return mqtt_callback(codec->settings->on_publish_begin, codec);
    case MQTT_PACKET_TYPE_PINGREQ:
      if (codec->decoder.packet.declared_remaining_length != 0) {
        return mqtt_decode_error(codec, MQTT_REASON_BAD_PACKET_LENGTH, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      return mqtt_callback(codec->settings->on_pingreq, codec);
    case MQTT_PACKET_TYPE_PINGRESP:
      if (codec->decoder.packet.declared_remaining_length != 0) {
        return mqtt_decode_error(codec, MQTT_REASON_BAD_PACKET_LENGTH, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      return mqtt_callback(codec->settings->on_pingresp, codec);
    case MQTT_PACKET_TYPE_DISCONNECT:
      if (codec->decoder.packet.declared_remaining_length == 0) {
        result = mqtt_callback(codec->settings->on_disconnect_begin, codec);
        if (result == MQTT_RESULT_DONE) {
          mqtt_callback(codec->settings->on_disconnect_end, codec);
          return MQTT_RESULT_CLOSE_CONNECTION;
        }
      }
      if (codec->decoder.packet.declared_remaining_length > 0 && codec->protocol_version < 5) {
        return mqtt_decode_error(codec, MQTT_REASON_BAD_PACKET_LENGTH, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      break;
    default:
      break;
  }
  return result;
}