#ifndef MQTT_CODEC_MQTT_BYTE_DECODE_H
#define MQTT_CODEC_MQTT_BYTE_DECODE_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../../mqtt.h"

typedef enum mqtt_byte_type {
  MQTT_BYTE_TYPE_ANY,
  MQTT_BYTE_TYPE_BOOLEAN,
  MQTT_BYTE_TYPE_PAYLOAD_FORMAT
} mqtt_byte_type;

mqtt_result mqtt_byte_decode(mqtt_byte byte, mqtt_byte_type type);
mqtt_result mqtt_byte_emit(mqtt_codec *codec, mqtt_byte byte, mqtt_byte_cb cb, mqtt_byte_type type);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_BYTE_DECODE_H
