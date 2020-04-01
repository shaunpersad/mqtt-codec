#include "mqtt_header_decode_remaining_length.h"

#include "../../types/intv/mqtt_intv_decode.h"

static inline int valid_header_flags(mqtt_packet *packet) {
  switch (packet->header.type) {
  case MQTT_PACKET_TYPE_CONNECT:
  case MQTT_PACKET_TYPE_CONNACK:
  case MQTT_PACKET_TYPE_PUBACK:
  case MQTT_PACKET_TYPE_PUBREC:
  case MQTT_PACKET_TYPE_PUBCOMP:
  case MQTT_PACKET_TYPE_SUBACK:
  case MQTT_PACKET_TYPE_UNSUBACK:
  case MQTT_PACKET_TYPE_PINGREQ:
  case MQTT_PACKET_TYPE_PINGRESP:
  case MQTT_PACKET_TYPE_DISCONNECT:
  case MQTT_PACKET_TYPE_AUTH:
    if (packet->header.flags) {
      return MQTT_RESULT_ERROR;
    }
    break;
  case MQTT_PACKET_TYPE_PUBREL:
  case MQTT_PACKET_TYPE_SUBSCRIBE:
  case MQTT_PACKET_TYPE_UNSUBSCRIBE:
    if (packet->header.flags != 2u) {
      return MQTT_RESULT_ERROR;
    }
    break;
  default: break;
  }
  return MQTT_RESULT_DONE;
}

mqtt_result mqtt_header_decode_remaining_length(mqtt_codec *codec, const mqtt_codec_settings *settings, const mqtt_byte byte) {
  int result = mqtt_intv_decode(byte, &codec->decoder.intv_value, &codec->decoder.intv_length);
  if (result == MQTT_RESULT_DONE) {
    result = valid_header_flags(&codec->decoder.packet);
    if (result == MQTT_RESULT_DONE) {
      codec->decoder.packet.remaining_length = codec->decoder.intv_value;
      switch (codec->decoder.packet.header.type) {
      case MQTT_PACKET_TYPE_CONNECT:
        codec->decoder.state = MQTT_DECODER_STATE_CONNECT_PROTOCOL_NAME;
        break;
      default:
        codec->decoder.reason_code = MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR;
        result = MQTT_RESULT_ERROR;
        break;
      }
    }
  }
  return result;
}