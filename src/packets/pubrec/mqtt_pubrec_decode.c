#include "mqtt_pubrec_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_header_decode.h"
#include "../../_shared/mqtt_properties_emit.h"
#include "../../types/int2/mqtt_int2_decode.h"
#include "../../types/intv/mqtt_intv_decode.h"

static const uint64_t FLAG = 1u;
static const uint64_t pubrec_allowed_properties = (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
                                                  (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);

mqtt_result mqtt_pubrec_decode_packet_identifier(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_int2_decode(byte, &codec->decoder.int2_value, &codec->decoder.int2_length);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.packet.body.pubrec.packet_identifier = codec->decoder.int2_value;
    if (codec->decoder.packet.declared_remaining_length == 2 || codec->protocol_version == 4) {
      result = mqtt_callback(codec->settings->on_pubrec_begin, codec);
      if (result == MQTT_RESULT_DONE) {
        result = mqtt_callback(codec->settings->on_pubrec_end, codec);
        if (result == MQTT_RESULT_DONE) {
          codec->decoder.state = mqtt_header_decode_first_byte;
        }
      }
    } else {
      codec->decoder.state = mqtt_pubrec_decode_reason_code;
    }
  }
  return result;
}

mqtt_result mqtt_pubrec_decode_reason_code(mqtt_codec *codec, mqtt_byte byte) {
  codec->decoder.packet.body.pubrec.reason_code = byte;
  if ((byte >= MQTT_REASON_CODE_UNSPECIFIED_ERROR) && (codec->encoder.send_quota < codec->encoder.receive_maximum)) {
    codec->encoder.send_quota++;
  }
  mqtt_result result = mqtt_callback(codec->settings->on_pubrec_begin, codec);
  if (result == MQTT_RESULT_DONE) {
    if (codec->decoder.packet.declared_remaining_length < 4) {
      result = mqtt_callback(codec->settings->on_pubrec_end, codec);
      if (result == MQTT_RESULT_DONE) {
        codec->decoder.state = mqtt_header_decode_first_byte;
      }
    } else {
      codec->decoder.state = mqtt_pubrec_decode_properties_length;
    }
  }
  return result;
}

mqtt_result mqtt_pubrec_decode_properties_length(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_intv_decode(byte, &codec->decoder.intv_value, &codec->decoder.intv_length);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.properties_length = codec->decoder.intv_value;
    if (codec->decoder.properties_length > 0) {
      result = mqtt_intv_callback(codec->settings->on_pubrec_properties_begin, codec, codec->decoder.intv_value);
      if (result == MQTT_RESULT_DONE) {
        codec->decoder.allowed_properties = pubrec_allowed_properties;
        codec->decoder.state = mqtt_pubrec_decode_properties;
      }
    } else {
      result = mqtt_callback(codec->settings->on_pubrec_end, codec);
      if (result == MQTT_RESULT_DONE) {
        codec->decoder.state = mqtt_header_decode_first_byte;
      }
    }
  }
  return result;
}

mqtt_result mqtt_pubrec_decode_properties(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_properties_emit(codec, byte);
  if (result == MQTT_RESULT_DONE) {
    result = mqtt_callback(codec->settings->on_pubrec_end, codec);
    if (result == MQTT_RESULT_DONE) {
      codec->decoder.state = mqtt_header_decode_first_byte;
    }
  }
  return result;
}