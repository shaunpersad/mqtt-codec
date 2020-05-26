#include "mqtt_subscribe_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_decode_error.h"
#include "../../_shared/mqtt_header_decode.h"
#include "../../_shared/mqtt_properties_emit.h"
#include "../../types/int2/mqtt_int2_decode.h"
#include "../../types/intv/mqtt_intv_decode.h"
#include "../../types/utf8_string/mqtt_utf8_string_decode.h"

static const uint64_t FLAG = 1u;
static const mqtt_byte ONE_BIT_MASK = 0x1u;
static const mqtt_byte TWO_BIT_MASK = 0x3u;
static const uint64_t subscribe_allowed_properties =
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SUBSCRIPTION_IDENTIFIER) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);

static const char *invalid_reason_code = "Invalid reason code found.";
static const char *invalid_packet_identifier = "Could not decode packet identifier value.";
static const char *topic_filter_required = "At least one topic filter is required.";
static const char *reserved_flag_set = "Reserved flag set.";
static const char *invalid_subscription_options = "Invalid subscription options found.";

mqtt_result mqtt_subscribe_decode_packet_identifier(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_int2_decode(byte, &codec->decoder.int2_value, &codec->decoder.int2_length);
  switch (result) {
    case MQTT_RESULT_DONE:
      codec->decoder.packet.body.subscribe.packet_identifier = codec->decoder.int2_value;
      result = mqtt_callback(codec->settings->on_subscribe_begin, codec);
      if (result == MQTT_RESULT_DONE) {
        if (codec->protocol_version == 5) {
          codec->decoder.state = mqtt_subscribe_decode_properties_length;
        } else if (codec->decoder.packet.remaining_length > 1) {
          codec->decoder.state = mqtt_subscribe_decode_topic_filter;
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

mqtt_result mqtt_subscribe_decode_properties_length(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result =
      mqtt_intv_emit(codec, byte, codec->settings->on_subscribe_properties_begin, MQTT_INTV_TYPE_PROPERTIES_LENGTH);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.properties_length = codec->decoder.intv_value;
    if (codec->decoder.properties_length > 0) {
      codec->decoder.allowed_properties = subscribe_allowed_properties;
      codec->decoder.state = mqtt_subscribe_decode_properties;
    } else if (codec->decoder.packet.remaining_length > 1) {
      codec->decoder.state = mqtt_subscribe_decode_topic_filter;
    } else {
      return mqtt_decode_error(codec, topic_filter_required, MQTT_REASON_CODE_PROTOCOL_ERROR);
    }
  }
  return result;
}

mqtt_result mqtt_subscribe_decode_properties(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_properties_emit(codec, byte);
  if (result == MQTT_RESULT_DONE) {
    if (codec->decoder.packet.remaining_length > 1) {
      codec->decoder.state = mqtt_subscribe_decode_topic_filter;
    } else {
      return mqtt_decode_error(codec, topic_filter_required, MQTT_REASON_CODE_PROTOCOL_ERROR);
    }
  }
  return result;
}

mqtt_result mqtt_subscribe_decode_topic_filter(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_utf8_string_emit(
      codec, byte, codec->settings->on_subscribe_topic_filter, MQTT_UTF8_STRING_TYPE_TOPIC_FILTER);
  switch (result) {
    case MQTT_RESULT_DONE:
      codec->decoder.state = mqtt_subscribe_decode_subscription_options;
      // intentional fall-through
    case MQTT_RESULT_CONTINUE:
      switch (codec->decoder.binary_length) {
        case 3:
          codec->decoder.shared_subscription = codec->protocol_version == 5 && byte == '$';
          break;
        case 4:
          codec->decoder.shared_subscription = codec->decoder.shared_subscription && byte == 's';
          break;
        case 5:
          codec->decoder.shared_subscription = codec->decoder.shared_subscription && byte == 'h';
          break;
        case 6:
          codec->decoder.shared_subscription = codec->decoder.shared_subscription && byte == 'a';
          break;
        case 7:
          codec->decoder.shared_subscription = codec->decoder.shared_subscription && byte == 'r';
          break;
        case 8:
          codec->decoder.shared_subscription = codec->decoder.shared_subscription && byte == 'e';
          break;
        case 9:
          codec->decoder.shared_subscription = codec->decoder.shared_subscription && byte == '/';
          break;
      }
      break;
    default:
      break;
  }
  return result;
}

mqtt_result mqtt_subscribe_decode_subscription_options(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_subscription_options options = { 0 };
  if ((codec->protocol_version == 5 && (byte >> 6)) || // last 2
      (codec->protocol_version == 4 && (byte >> 2))) { // last 6
    return mqtt_decode_error(codec, reserved_flag_set, MQTT_REASON_CODE_MALFORMED_PACKET);
  }
  options.qos = byte & TWO_BIT_MASK;
  options.no_local = (byte >> 2) & ONE_BIT_MASK;
  options.retain_as_published = (byte >> 3) & ONE_BIT_MASK;
  options.retain_handling = (byte >> 4) & TWO_BIT_MASK;

  if (options.qos == 3u || (options.no_local == 1u && codec->decoder.shared_subscription) ||
      options.retain_handling == 3u) {
    return mqtt_decode_error(codec, invalid_subscription_options, MQTT_REASON_CODE_PROTOCOL_ERROR);
  }
  mqtt_result result =
      mqtt_subscription_options_callback(codec->settings->on_subscribe_subscription_options, codec, options);
  if (result == MQTT_RESULT_DONE) {
    if (codec->decoder.packet.remaining_length == 1) {
      codec->decoder.state = mqtt_header_decode_first_byte;
      result = mqtt_callback(codec->settings->on_subscribe_end, codec);
    } else {
      codec->decoder.state = mqtt_subscribe_decode_topic_filter;
    }
  }
  return result;
}