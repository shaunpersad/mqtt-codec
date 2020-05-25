#include "mqtt_auth_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_decode_error.h"
#include "../../_shared/mqtt_header_decode.h"
#include "../../_shared/mqtt_properties_emit.h"
#include "../../types/intv/mqtt_intv_decode.h"

static const uint64_t FLAG = 1u;
static const uint64_t auth_allowed_properties = (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD) |
                                                (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA) |
                                                (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REASON_STRING) |
                                                (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);

const char *invalid_reason_code = "Invalid reason code found.";
const char *invalid_properties_length = "Could not decode properties length.";
const char *required_properties = "Properties length cannot be zero.";

mqtt_result mqtt_auth_decode_reason_code(mqtt_codec *codec, mqtt_byte byte) {
  switch (byte) {
    case MQTT_REASON_CODE_SUCCESS:
    case MQTT_REASON_CODE_CONTINUE_AUTHENTICATION:
    case MQTT_REASON_CODE_REAUTHENTICATE:
      codec->decoder.packet.body.auth.reason_code = byte;
      codec->decoder.state = mqtt_auth_decode_properties_length;
      return mqtt_callback(codec->settings->on_auth_begin, codec);
    default: break;
  }
  return mqtt_decode_error(codec, invalid_reason_code, MQTT_REASON_CODE_PROTOCOL_ERROR);
}

mqtt_result mqtt_auth_decode_properties_length(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_intv_emit(codec, byte, codec->settings->on_auth_properties_begin, MQTT_INTV_TYPE_PROPERTIES_LENGTH);
  if (result == MQTT_RESULT_DONE) {
    if (codec->decoder.intv_value == 0) {
      return mqtt_decode_error(codec, required_properties, MQTT_REASON_CODE_PROTOCOL_ERROR);
    }
    codec->decoder.properties_length = codec->decoder.intv_value;
    codec->decoder.allowed_properties = auth_allowed_properties;
    codec->decoder.state = mqtt_auth_decode_properties;
  }
  return result;
}

mqtt_result mqtt_auth_decode_properties(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_properties_emit(codec, byte);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.state = mqtt_header_decode_first_byte;
    result = mqtt_callback(codec->settings->on_auth_end, codec);
  }
  return result;
}