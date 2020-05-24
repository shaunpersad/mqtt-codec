#include "mqtt_decode_unsuback.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_header_decode.h"
#include "../../_shared/mqtt_properties_emit.h"
#include "../../types/int2/mqtt_int2_decode.h"
#include "../../types/intv/mqtt_intv_decode.h"

static const uint64_t FLAG = 1u;
static const uint64_t unsuback_allowed_properties = (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
                                                    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);

mqtt_result mqtt_unsuback_decode_packet_identifier(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_int2_decode(byte, &codec->decoder.int2_value, &codec->decoder.int2_length);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.packet.body.unsuback.packet_identifier = codec->decoder.int2_value;
    result = mqtt_callback(codec->settings->on_unsuback_begin, codec);
    if (result == MQTT_RESULT_DONE) {
      if (codec->protocol_version == 5) {
        codec->decoder.state = mqtt_unsuback_decode_properties_length;
      } else {
        codec->decoder.state = mqtt_unsuback_decode_reason_code;
      }
    }
  }
  return result;
}

mqtt_result mqtt_unsuback_decode_properties_length(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_intv_decode(byte, &codec->decoder.intv_value, &codec->decoder.intv_length);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.properties_length = codec->decoder.intv_value;
    if (codec->decoder.properties_length > 0) {
      result = mqtt_intv_callback(codec->settings->on_unsuback_properties_begin, codec, codec->decoder.intv_value);
      if (result == MQTT_RESULT_DONE) {
        codec->decoder.allowed_properties = unsuback_allowed_properties;
        codec->decoder.state = mqtt_unsuback_decode_properties;
      }
    } else {
      result = mqtt_callback(codec->settings->on_unsuback_end, codec);
      if (result == MQTT_RESULT_DONE) {
        codec->decoder.state = mqtt_header_decode_first_byte;
      }
    }
  }
  return result;
}

mqtt_result mqtt_unsuback_decode_properties(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_properties_emit(codec, byte);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.state = mqtt_unsuback_decode_reason_code;
  }
  return result;
}

mqtt_result mqtt_unsuback_decode_reason_code(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_byte_callback(codec->settings->on_unsuback_reason_code, codec, byte);
  if (result == MQTT_RESULT_DONE) {
    if (codec->decoder.packet.remaining_length == 1) {
      result = mqtt_callback(codec->settings->on_unsuback_end, codec);
      if (result == MQTT_RESULT_DONE) {
        codec->decoder.state = mqtt_header_decode_first_byte;
      }
    }
  }
  return result;
}
