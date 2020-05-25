#include "mqtt_decode_error.h"

#include <string.h>

const char *error_callback = "The server encountered an error while parsing.";
const char *invalid_header_flags = "Invalid header flags found.";
const char *unrecognized_packet = "Unrecognized packet type.";
const char *already_received_connect = "Already received a connect packet.";
const char *cannot_receive_connect = "Clients cannot receive connect packets.";
const char *already_received_connack = "Already received a connack packet.";
const char *cannot_receive_connack = "Servers cannot receive connack packets.";
const char *packet_too_large = "Packet is too large.";
const char *packet_incorrect_length = "Invalid or incorrect packet length.";
const char *connect_packet_not_sent = "Connect packet must be sent first.";
const char *connack_packet_not_sent = "Connack packet must be sent first.";


static inline void set_reason_string(mqtt_codec *codec, const char *reason, mqtt_reason_code code) {
  codec->decoder.reason_code = code;
  if (codec->decoder.reason_string.length > 0) {
    return;
  }
  codec->decoder.reason_string.data = (mqtt_byte*)reason;
  codec->decoder.reason_string.length = strlen(reason);
}

mqtt_result mqtt_decode_error(mqtt_codec *codec, mqtt_decode_error_type type) {
  codec->decoder.error_type = type;
  switch (type) {
    case MQTT_DECODE_ERROR_CALLBACK:
      set_reason_string(codec, error_callback, MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR);
      break;
    case MQTT_DECODE_ERROR_INVALID_HEADER_FLAGS:
      set_reason_string(codec, invalid_header_flags, MQTT_REASON_CODE_MALFORMED_PACKET);
      break;
    case MQTT_DECODE_ERROR_UNRECOGNIZED_PACKET:
      set_reason_string(codec, unrecognized_packet, MQTT_REASON_CODE_MALFORMED_PACKET);
      break;
    case MQTT_DECODE_ERROR_ALREADY_RECEIVED_CONNECT:
      set_reason_string(codec, already_received_connect, MQTT_REASON_CODE_PROTOCOL_ERROR);
      break;
    case MQTT_DECODE_ERROR_CANNOT_RECEIVE_CONNECT:
      set_reason_string(codec, cannot_receive_connect, MQTT_REASON_CODE_PROTOCOL_ERROR);
      break;
    case MQTT_DECODE_ERROR_ALREADY_RECEIVED_CONNACK:
      set_reason_string(codec, already_received_connack, MQTT_REASON_CODE_PROTOCOL_ERROR);
      break;
    case MQTT_DECODE_ERROR_CANNOT_RECEIVE_CONNACK:
      set_reason_string(codec, cannot_receive_connack, MQTT_REASON_CODE_PROTOCOL_ERROR);
      break;
    case MQTT_DECODE_ERROR_PACKET_TOO_LARGE:
      set_reason_string(codec, packet_too_large, MQTT_REASON_CODE_PACKET_TOO_LARGE);
      break;
    case MQTT_DECODE_ERROR_PACKET_INCORRECT_LENGTH:
      set_reason_string(codec, packet_incorrect_length, MQTT_REASON_CODE_MALFORMED_PACKET);
      break;
    case MQTT_DECODE_ERROR_CONNECT_PACKET_NOT_SENT:
      set_reason_string(codec, connect_packet_not_sent, MQTT_REASON_CODE_PROTOCOL_ERROR);
      break;
    case MQTT_DECODE_ERROR_CONNACK_PACKET_NOT_SENT:
      set_reason_string(codec, connack_packet_not_sent, MQTT_REASON_CODE_PROTOCOL_ERROR);
      break;
  }
  return MQTT_RESULT_ERROR;
}