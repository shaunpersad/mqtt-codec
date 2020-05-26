#include "mqtt_unsubscribe_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_decode_error.h"
#include "../../_shared/mqtt_header_decode.h"
#include "../../_shared/mqtt_properties_emit.h"
#include "../../types/int2/mqtt_int2_decode.h"
#include "../../types/intv/mqtt_intv_decode.h"
#include "../../types/utf8_string/mqtt_utf8_string_decode.h"

static const uint64_t FLAG = 1u;
static const uint64_t unsubscribe_allowed_properties = FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY;

static const char *invalid_reason_code = "Invalid reason code found.";
static const char *invalid_packet_identifier = "Could not decode packet identifier value.";
static const char *topic_filter_required = "At least one topic filter is required.";

mqtt_result mqtt_unsubscribe_decode_packet_identifier(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_int2_decode(byte, &codec->decoder.int2_value, &codec->decoder.int2_length);
  switch (result) {
    case MQTT_RESULT_DONE:
      codec->decoder.packet.body.unsubscribe.packet_identifier = codec->decoder.int2_value;
      result = mqtt_callback(codec->settings->on_unsubscribe_begin, codec);
      if (result == MQTT_RESULT_DONE) {
        if (codec->protocol_version == 5) {
          codec->decoder.state = mqtt_unsubscribe_decode_properties_length;
        } else if (codec->decoder.packet.remaining_length > 1) {
          codec->decoder.state = mqtt_unsubscribe_decode_topic_filter;
        } else {
          return mqtt_decode_error(codec, topic_filter_required, MQTT_REASON_CODE_PROTOCOL_ERROR);
        }
      }
      break;
    case MQTT_RESULT_ERROR:
      return mqtt_decode_error(codec, invalid_packet_identifier, MQTT_REASON_CODE_MALFORMED_PACKET);
    default:
      break;
  }
  return result;
}

mqtt_result mqtt_unsubscribe_decode_properties_length(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result =
      mqtt_intv_emit(codec, byte, codec->settings->on_unsubscribe_properties_begin, MQTT_INTV_TYPE_PROPERTIES_LENGTH);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.properties_length = codec->decoder.intv_value;
    if (codec->decoder.properties_length > 0) {
      codec->decoder.allowed_properties = unsubscribe_allowed_properties;
      codec->decoder.state = mqtt_unsubscribe_decode_properties;
    } else if (codec->decoder.packet.remaining_length > 1) {
      codec->decoder.state = mqtt_unsubscribe_decode_topic_filter;
    } else {
      return mqtt_decode_error(codec, topic_filter_required, MQTT_REASON_CODE_PROTOCOL_ERROR);
    }
  }
  return result;
}

mqtt_result mqtt_unsubscribe_decode_properties(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_properties_emit(codec, byte);
  if (result == MQTT_RESULT_DONE) {
    if (codec->decoder.packet.remaining_length > 1) {
      codec->decoder.state = mqtt_unsubscribe_decode_topic_filter;
    } else {
      return mqtt_decode_error(codec, topic_filter_required, MQTT_REASON_CODE_PROTOCOL_ERROR);
    }
  }
  return result;
}

mqtt_result mqtt_unsubscribe_decode_topic_filter(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_utf8_string_emit(
      codec, byte, codec->settings->on_unsubscribe_topic_filter, MQTT_UTF8_STRING_TYPE_TOPIC_FILTER);
  if (result == MQTT_RESULT_DONE && codec->decoder.packet.remaining_length == 1) {
    codec->decoder.state = mqtt_header_decode_first_byte;
    result = mqtt_callback(codec->settings->on_unsubscribe_end, codec);
  }
  return result;
}