#ifndef MQTT_CODEC_CALLBACKS_H
#define MQTT_CODEC_CALLBACKS_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../../src/mqtt_defs.h"

typedef enum context_type {
  CONTEXT_TYPE_NONE,
  CONTEXT_TYPE_BYTE,
  CONTEXT_TYPE_INT2,
  CONTEXT_TYPE_INT4,
  CONTEXT_TYPE_INTV,
  CONTEXT_TYPE_BINARY,
  CONTEXT_TYPE_UTF8_STRING,
  CONTEXT_TYPE_UTF8_STRING_PAIR
} context_type;

typedef struct {
  context_type type;
  size_t called;
  union {
    mqtt_codec *codec;
    mqtt_byte byte;
    mqtt_int2 int2;
    mqtt_int4 int4;
    mqtt_intv intv;
    mqtt_binary binary;
    mqtt_utf8_string utf8_string;
    mqtt_utf8_string_pair utf8_string_pair;
  } result;
} codec_context;

typedef struct {
  mqtt_property_identifier identifier;
  context_type result_type;
} property;

void context_init(codec_context *context);

mqtt_result callback(mqtt_codec *codec);

mqtt_result error_callback(mqtt_codec *codec);

mqtt_result byte_callback(mqtt_codec *codec, mqtt_byte value);

mqtt_result error_byte_callback(mqtt_codec *codec, mqtt_byte value);

mqtt_result int2_callback(mqtt_codec *codec, mqtt_int2 value);

mqtt_result error_int2_callback(mqtt_codec *codec, mqtt_int2 value);

mqtt_result int4_callback(mqtt_codec *codec, mqtt_int4 value);

mqtt_result error_int4_callback(mqtt_codec *codec, mqtt_int4 value);

mqtt_result intv_callback(mqtt_codec *codec, mqtt_intv value);

mqtt_result error_intv_callback(mqtt_codec *codec, mqtt_intv value);

mqtt_result binary_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);

mqtt_result error_binary_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);

mqtt_result utf8_string_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);

mqtt_result error_utf8_string_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_CALLBACKS_H
