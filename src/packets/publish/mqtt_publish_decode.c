#include "mqtt_publish_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_header_decode.h"
#include "../../_shared/mqtt_properties_emit.h"
#include "../../types/binary/mqtt_binary_decode.h"
#include "../../types/int2/mqtt_int2_decode.h"
#include "../../types/intv/mqtt_intv_decode.h"
#include "../../types/utf8_string/mqtt_utf8_string_decode.h"

static const uint64_t FLAG = 1u;
static const uint64_t publish_allowed_properties =
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE);

mqtt_result mqtt_publish_decode_topic_name(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_utf8_string_emit(codec, byte, codec->settings->on_publish_topic_name, 1);
  if (result == MQTT_RESULT_DONE) {
    if (codec->decoder.packet.body.publish.flags.qos > 0) {
      codec->decoder.state = mqtt_publish_decode_packet_identifier;
    } else if (codec->protocol_version == 5) {
      codec->decoder.state = mqtt_publish_decode_properties_length;
    } else {
      codec->decoder.state = mqtt_publish_decode_payload;
    }
  }
  return result;
}

mqtt_result mqtt_publish_decode_packet_identifier(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_int2_emit(codec, byte, codec->settings->on_publish_packet_identifier);
  if (result == MQTT_RESULT_DONE) {
    if (!mqtt_util_bitset_add(&codec->decoder.packet_identifiers, codec->decoder.int2_value)) {
      codec->decoder.reason_code = MQTT_REASON_CODE_PROTOCOL_ERROR;
      return MQTT_RESULT_ERROR;
    }
    if (codec->decoder.packet_identifiers.length > codec->settings->receive_maximum) {
      codec->decoder.reason_code = MQTT_REASON_CODE_RECEIVE_MAXIMUM_EXCEEDED;
      return MQTT_RESULT_ERROR;
    }
    if (codec->protocol_version == 5) {
      codec->decoder.state = mqtt_publish_decode_properties_length;
    } else {
      codec->decoder.state = mqtt_publish_decode_payload;
    }
  }
  return result;
}

mqtt_result mqtt_publish_decode_properties_length(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_intv_decode(byte, &codec->decoder.intv_value, &codec->decoder.intv_length);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.properties_length = codec->decoder.intv_value;
    if (codec->decoder.properties_length > 0) {
      result = mqtt_intv_callback(codec->settings->on_publish_properties_begin, codec, codec->decoder.intv_value);
      if (result == MQTT_RESULT_DONE) {
        codec->decoder.allowed_properties = publish_allowed_properties;
        codec->decoder.state = mqtt_publish_decode_properties;
      }
    } else {
      codec->decoder.state = mqtt_publish_decode_payload;
    }
  }
  return result;
}

mqtt_result mqtt_publish_decode_properties(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_properties_emit(codec, byte);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.state = mqtt_publish_decode_payload;
  }
  return result;
}

mqtt_result mqtt_publish_decode_payload(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_binary_emit(codec, byte, codec->settings->on_publish_payload);
  if (result == MQTT_RESULT_DONE) {
    result = mqtt_callback(codec->settings->on_publish_end, codec);
    if (result == MQTT_RESULT_DONE) {
      codec->decoder.state = mqtt_header_decode_first_byte;
    }
  }
  return result;
}
