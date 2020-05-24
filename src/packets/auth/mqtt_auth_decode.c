#include "mqtt_auth_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_header_decode.h"
#include "../../_shared/mqtt_properties_emit.h"
#include "../../types/intv/mqtt_intv_decode.h"

static const uint64_t FLAG = 1u;
static const uint64_t auth_allowed_properties = (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD) |
                                                (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA) |
                                                (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
                                                (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);

mqtt_result mqtt_auth_decode_reason_code(mqtt_codec *codec, mqtt_byte byte) {
  codec->decoder.packet.body.auth.reason_code = byte;
  codec->decoder.state = mqtt_auth_decode_properties_length;
  return mqtt_callback(codec->settings->on_auth_begin, codec);
}

mqtt_result mqtt_auth_decode_properties_length(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_intv_decode(byte, &codec->decoder.intv_value, &codec->decoder.intv_length);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.properties_length = codec->decoder.intv_value;
    result = mqtt_intv_callback(codec->settings->on_auth_properties_begin, codec, codec->decoder.intv_value);
    if (result == MQTT_RESULT_DONE) {
      codec->decoder.allowed_properties = auth_allowed_properties;
      codec->decoder.state = mqtt_auth_decode_properties;
    }
  }
  return result;
}

mqtt_result mqtt_auth_decode_properties(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_properties_emit(codec, byte);
  if (result == MQTT_RESULT_DONE) {
    result = mqtt_callback(codec->settings->on_auth_end, codec);
    if (result == MQTT_RESULT_DONE) {
      codec->decoder.state = mqtt_header_decode_first_byte;
    }
  }
  return result;
}