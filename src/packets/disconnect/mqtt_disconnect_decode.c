#include "mqtt_disconnect_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_header_decode.h"
#include "../../_shared/mqtt_properties_emit.h"
#include "../../types/intv/mqtt_intv_decode.h"

static const uint64_t FLAG = 1u;
static const uint64_t disconnect_allowed_properties =
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SERVER_REFERENCE);

mqtt_result mqtt_disconnect_decode_reason_code(mqtt_codec *codec, mqtt_byte byte) {
  codec->decoder.packet.body.disconnect.reason_code = byte;
  mqtt_result result = mqtt_callback(codec->settings->on_disconnect_begin, codec);
  if (result == MQTT_RESULT_DONE) {
    if (codec->decoder.packet.declared_remaining_length < 2) {
      result = mqtt_callback(codec->settings->on_disconnect_end, codec);
      if (result == MQTT_RESULT_DONE) {
        codec->decoder.state = mqtt_header_decode_first_byte;
      }
    } else {
      codec->decoder.state = mqtt_disconnect_decode_properties_length;
    }
  }
  return result;
}

mqtt_result mqtt_disconnect_decode_properties_length(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_intv_decode(byte, &codec->decoder.intv_value, &codec->decoder.intv_length);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.properties_length = codec->decoder.intv_value;
    if (codec->decoder.properties_length > 0) {
      result = mqtt_intv_callback(codec->settings->on_disconnect_properties_begin, codec, codec->decoder.intv_value);
      if (result == MQTT_RESULT_DONE) {
        codec->decoder.allowed_properties = disconnect_allowed_properties;
        codec->decoder.state = mqtt_disconnect_decode_properties;
      }
    } else {
      result = mqtt_callback(codec->settings->on_disconnect_end, codec);
      if (result == MQTT_RESULT_DONE) {
        codec->decoder.state = mqtt_header_decode_first_byte;
      }
    }
  }
  return result;
}

mqtt_result mqtt_disconnect_decode_properties(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_properties_emit(codec, byte);
  if (result == MQTT_RESULT_DONE) {
    result = mqtt_callback(codec->settings->on_disconnect_end, codec);
    if (result == MQTT_RESULT_DONE) {
      codec->decoder.state = mqtt_header_decode_first_byte;
    }
  }
  return result;
}