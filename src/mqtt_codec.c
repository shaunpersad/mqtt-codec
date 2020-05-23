#include "mqtt_codec.h"

#include "_shared/mqtt_header_decode.h"
#include "string.h"

void mqtt_codec_settings_init(mqtt_codec_settings *settings) {
  memset(settings, 0, sizeof(*settings));
}

void mqtt_codec_init(mqtt_codec *codec, mqtt_codec_settings *settings, void *context) {
  memset(codec, 0, sizeof(*codec));
  if (!settings->max_packet_size || settings->max_packet_size > MQTT_MAX_PACKET_SIZE) {
    settings->max_packet_size = MQTT_MAX_PACKET_SIZE;
  }
  if (!settings->receive_maximum || settings->receive_maximum > MQTT_MAX_RECEIVE_MAXIMUM) {
    settings->receive_maximum = MQTT_MAX_RECEIVE_MAXIMUM;
  }
  if (!settings->send_maximum || settings->send_maximum > MQTT_MAX_SEND_MAXIMUM) {
    settings->send_maximum = MQTT_MAX_SEND_MAXIMUM;
  }
  codec->decoder.packet_identifiers.units = codec->decoder.identifier_units;
  codec->decoder.packet_identifiers.num_units = MQTT_MAX_RECEIVE_MAXIMUM / 64 + (MQTT_MAX_RECEIVE_MAXIMUM % 64 != 0);
  codec->decoder.packet_identifiers.length = 0;

  codec->encoder.packet_identifiers.units = codec->encoder.identifier_units;
  codec->encoder.packet_identifiers.num_units = MQTT_MAX_SEND_MAXIMUM / 64 + (MQTT_MAX_SEND_MAXIMUM % 64 != 0);
  codec->encoder.packet_identifiers.length = 0;

  codec->decoder.state = mqtt_header_decode_first_byte;
  codec->settings = settings;
  codec->context = context;
}

mqtt_result mqtt_codec_decode(mqtt_codec *codec, const mqtt_byte *data, size_t data_length) {
  codec->decoder.data = data;
  codec->decoder.data_parsed = 0;
  codec->decoder.data_length = data_length;
  mqtt_result result = MQTT_RESULT_ERROR;
  size_t parse_start;
  size_t parsed;
  for (codec->decoder.data_parsed = 0; codec->decoder.data_parsed < codec->decoder.data_length;
       codec->decoder.data_parsed++) {
    parse_start = codec->decoder.data_parsed;
    result = codec->decoder.state(codec, data[codec->decoder.data_parsed]);
    parsed = (codec->decoder.data_parsed - parse_start) + 1;
    if (parsed > codec->decoder.packet.remaining_length) {
      codec->decoder.reason_code = MQTT_REASON_CODE_MALFORMED_PACKET;
      result = MQTT_RESULT_ERROR;
    }
    codec->decoder.packet.remaining_length -= parsed;
    if ((codec->decoder.packet.remaining_length == 0 && codec->decoder.state != mqtt_header_decode_first_byte) ||
        (codec->decoder.state == mqtt_header_decode_first_byte && codec->decoder.packet.remaining_length > 0)) {
      codec->decoder.reason_code = MQTT_REASON_CODE_MALFORMED_PACKET;
      result = MQTT_RESULT_ERROR;
    }
    if (result == MQTT_RESULT_ERROR) {
      if (!codec->decoder.reason_code) {
        codec->decoder.reason_code = MQTT_REASON_CODE_UNSPECIFIED_ERROR;
      }
      break;
    }
  }
  return result;
}