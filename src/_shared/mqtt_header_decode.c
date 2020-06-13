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

static const char *reason_invalid_header_flags = "Invalid header flags found.";
static const char *reason_unrecognized_packet = "Unrecognized packet type.";
static const char *reason_already_received_connect = "Already received a connect packet.";
static const char *reason_cannot_receive_connect = "Clients cannot receive connect packets.";
static const char *reason_already_received_connack = "Already received a connack packet.";
static const char *reason_cannot_receive_connack = "Servers cannot receive connack packets.";
static const char *reason_packet_too_large = "Packet is too large.";
static const char *reason_packet_incorrect_length = "Invalid or incorrect packet length.";
static const char *reason_connect_packet_not_sent = "Connect packet must be sent first.";
static const char *reason_connack_packet_not_sent = "Connack packet must be sent first.";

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

static inline mqtt_result valid_header_flags(mqtt_codec *codec) {
  switch (codec->decoder.packet.header.type) {
    case MQTT_PACKET_TYPE_AUTH:
      if (codec->decoder.packet.header.flags) {
        return mqtt_decode_error(codec, reason_invalid_header_flags, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      if (codec->protocol_version < 5) {
        return mqtt_decode_error(codec, reason_unrecognized_packet, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      break;
    case MQTT_PACKET_TYPE_CONNECT:
      if (codec->decoder.packet.header.flags) {
        return mqtt_decode_error(codec, reason_invalid_header_flags, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      switch (codec->state) {
        case MQTT_CODEC_STATE_SERVER_RECEIVED_CONNECT:
          return mqtt_decode_error(codec, reason_already_received_connect, MQTT_REASON_CODE_PROTOCOL_ERROR);
        case MQTT_CODEC_STATE_CLIENT_RECEIVED_CONNACK:
          return mqtt_decode_error(codec, reason_cannot_receive_connect, MQTT_REASON_CODE_PROTOCOL_ERROR);
        default:
          codec->state = MQTT_CODEC_STATE_SERVER_RECEIVED_CONNECT;
          break;
      }
      break;
    case MQTT_PACKET_TYPE_CONNACK:
      if (codec->decoder.packet.header.flags) {
        return mqtt_decode_error(codec, reason_invalid_header_flags, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      switch (codec->state) {
        case MQTT_CODEC_STATE_SERVER_RECEIVED_CONNECT:
          return mqtt_decode_error(codec, reason_cannot_receive_connack, MQTT_REASON_CODE_PROTOCOL_ERROR);
        case MQTT_CODEC_STATE_CLIENT_RECEIVED_CONNACK:
          return mqtt_decode_error(codec, reason_already_received_connack, MQTT_REASON_CODE_PROTOCOL_ERROR);
        default:
          codec->state = MQTT_CODEC_STATE_CLIENT_RECEIVED_CONNACK;
          break;
      }
    case MQTT_PACKET_TYPE_PUBACK:
    case MQTT_PACKET_TYPE_PUBREC:
    case MQTT_PACKET_TYPE_PUBCOMP:
    case MQTT_PACKET_TYPE_SUBACK:
    case MQTT_PACKET_TYPE_UNSUBACK:
    case MQTT_PACKET_TYPE_PINGREQ:
    case MQTT_PACKET_TYPE_PINGRESP:
    case MQTT_PACKET_TYPE_DISCONNECT:
      if (codec->decoder.packet.header.flags) {
        return mqtt_decode_error(codec, reason_invalid_header_flags, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      break;
    case MQTT_PACKET_TYPE_PUBREL:
    case MQTT_PACKET_TYPE_SUBSCRIBE:
    case MQTT_PACKET_TYPE_UNSUBSCRIBE:
      if (codec->decoder.packet.header.flags != 0x2u) {
        return mqtt_decode_error(codec, reason_invalid_header_flags, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      break;
    case MQTT_PACKET_TYPE_PUBLISH:
      codec->decoder.packet.body.publish.flags.dup = (codec->decoder.packet.header.flags & 0x8u) >> 3u;
      codec->decoder.packet.body.publish.flags.qos = (codec->decoder.packet.header.flags & 0x6u) >> 1u;
      codec->decoder.packet.body.publish.flags.retain = codec->decoder.packet.header.flags & 0x1u;
      if (codec->decoder.packet.body.publish.flags.qos == 3u) {
        return mqtt_decode_error(codec, reason_invalid_header_flags, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      break;
    default:
      return mqtt_decode_error(codec, reason_unrecognized_packet, MQTT_REASON_CODE_MALFORMED_PACKET);
  }
  switch (codec->state) {
    case MQTT_CODEC_STATE_CLIENT_SENT_CONNECT:
      if (codec->decoder.packet.header.type != MQTT_PACKET_TYPE_AUTH) {
        return mqtt_decode_error(codec, reason_connack_packet_not_sent, MQTT_REASON_CODE_PROTOCOL_ERROR);
      }
      break;
    case MQTT_CODEC_STATE_NONE:
      return mqtt_decode_error(codec, reason_connect_packet_not_sent, MQTT_REASON_CODE_PROTOCOL_ERROR);
    default:
      break;
  }
  return MQTT_RESULT_DONE;
}

mqtt_result mqtt_header_decode_first_byte(mqtt_codec *codec, mqtt_byte byte) {
  memset(&(codec->decoder.packet), 0, sizeof(codec->decoder.packet));
  codec->decoder.packet.header.flags = (byte & 0xFu);
  codec->decoder.packet.header.type = (mqtt_packet_type)(byte >> 4u);
  codec->decoder.packet.remaining_length = 2; // this byte + one for starting remaining length
  codec->decoder.state = mqtt_header_decode_remaining_length;
  return valid_header_flags(codec);
}

mqtt_result mqtt_header_decode_remaining_length(mqtt_codec *codec, mqtt_byte byte) {
  uint8_t intv_length = 4;
  mqtt_result result = mqtt_intv_decode(byte, &codec->decoder.intv_value, &codec->decoder.intv_length);
  if (result == MQTT_RESULT_ERROR) {
    return mqtt_decode_error(codec, "Could not decode variable integer value.", MQTT_REASON_CODE_MALFORMED_PACKET);
  }
  if (result != MQTT_RESULT_DONE) {
    return result;
  }
  if (codec->decoder.intv_value <= 127) {
    intv_length = 1;
  } else if (codec->decoder.intv_value <= 16383) {
    intv_length = 2;
  } else if (codec->decoder.intv_value <= 2097151) {
    intv_length = 3;
  }
  codec->decoder.packet.remaining_length = codec->decoder.intv_value + 1; // this byte + remaining
  codec->decoder.packet.declared_remaining_length = codec->decoder.intv_value;
  codec->decoder.state = packet_type_to_state[codec->decoder.packet.header.type];
  if ((codec->decoder.intv_value + intv_length + 1) > codec->settings->max_packet_size) {
    return mqtt_decode_error(codec, reason_packet_too_large, MQTT_REASON_CODE_PACKET_TOO_LARGE);
  }
  switch (codec->decoder.packet.header.type) {
    case MQTT_PACKET_TYPE_PUBLISH:
      return mqtt_callback(codec->settings->on_publish_begin, codec);
    case MQTT_PACKET_TYPE_PINGREQ:
      if (codec->decoder.packet.declared_remaining_length != 0) {
        return mqtt_decode_error(codec, reason_packet_incorrect_length, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      return mqtt_callback(codec->settings->on_pingreq, codec);
    case MQTT_PACKET_TYPE_PINGRESP:
      if (codec->decoder.packet.declared_remaining_length != 0) {
        return mqtt_decode_error(codec, reason_packet_incorrect_length, MQTT_REASON_CODE_MALFORMED_PACKET);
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
        return mqtt_decode_error(codec, reason_packet_incorrect_length, MQTT_REASON_CODE_MALFORMED_PACKET);
      }
      break;
    default:
      break;
  }
  return result;
}