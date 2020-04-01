#include "string.h"
#include "mqtt_header_decode_first_byte.h"

mqtt_result mqtt_header_decode_first_byte(mqtt_codec *codec, const mqtt_codec_settings *settings, const mqtt_byte byte) {
  memset(&(codec->decoder.packet), 0, sizeof(codec->decoder.packet));
  codec->decoder.packet.header.flags = (byte & 15u);
  codec->decoder.packet.header.type = byte >> 4u;
  codec->decoder.state = MQTT_DECODER_STATE_FIXED_HEADER_REMAINING_LENGTH;
  return MQTT_RESULT_DONE;
}