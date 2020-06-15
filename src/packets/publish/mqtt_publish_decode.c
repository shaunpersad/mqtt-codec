#include "mqtt_publish_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_decode_error.h"
#include "../../_shared/mqtt_header_decode.h"
#include "../../_shared/mqtt_properties_emit.h"
#include "../../types/binary/mqtt_binary_decode.h"
#include "../../types/int2/mqtt_int2_decode.h"
#include "../../types/intv/mqtt_intv_decode.h"
#include "../../types/utf8_string/mqtt_utf8_string_decode.h"

mqtt_result mqtt_publish_decode_topic_name(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result =
      mqtt_utf8_string_emit(codec, byte, codec->settings->on_publish_topic_name, MQTT_UTF8_STRING_TYPE_TOPIC_NAME);
  if (result == MQTT_RESULT_DONE) {
    if (codec->decoder.packet.body.publish.flags.qos) {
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
  mqtt_result result = mqtt_int2_emit(codec, byte, codec->settings->on_publish_packet_identifier, MQTT_INT2_TYPE_ANY);
  if (result == MQTT_RESULT_DONE) {
    if (++codec->decoder.packets_received > codec->settings->receive_maximum) {
      return mqtt_decode_error(codec, MQTT_REASON_TOO_MANY_PACKETS, MQTT_REASON_CODE_RECEIVE_MAXIMUM_EXCEEDED);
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
  mqtt_result result =
      mqtt_intv_emit(codec, byte, codec->settings->on_publish_properties_begin, MQTT_INTV_TYPE_PROPERTIES_LENGTH);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.properties_length = codec->decoder.intv_value;
    if (codec->decoder.properties_length > 0) {
      codec->decoder.allowed_properties = MQTT_PUBLISH_PROPERTIES;
      codec->decoder.state = mqtt_publish_decode_properties;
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
    codec->decoder.state = mqtt_header_decode_first_byte;
    result = mqtt_callback(codec->settings->on_publish_end, codec);
  }
  return result;
}
