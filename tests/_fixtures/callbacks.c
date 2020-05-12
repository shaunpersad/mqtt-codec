#include "callbacks.h"

#include "string.h"

void context_init(context *context) {
  memset(context, 0, sizeof(*context));
}

mqtt_result callback(mqtt_codec *codec) {
  context *context = codec->context;
  context->called++;
  context->type = CONTEXT_TYPE_NONE;
  context->result.codec = codec;
  return MQTT_RESULT_DONE;
}

mqtt_result error_callback(mqtt_codec *codec) {
  return MQTT_RESULT_ERROR;
}

mqtt_result byte_callback(mqtt_codec *codec, mqtt_byte value) {
  context *context = codec->context;
  context->called++;
  context->type = CONTEXT_TYPE_BYTE;
  context->result.byte = value;
  return MQTT_RESULT_DONE;
}

mqtt_result error_byte_callback(mqtt_codec *codec, mqtt_byte value) {
  return MQTT_RESULT_ERROR;
}

mqtt_result int2_callback(mqtt_codec *codec, mqtt_int2 value) {
  context *context = codec->context;
  context->called++;
  context->type = CONTEXT_TYPE_INT2;
  context->result.int2 = value;
  return MQTT_RESULT_DONE;
}

mqtt_result error_int2_callback(mqtt_codec *codec, mqtt_int2 value) {
  return MQTT_RESULT_ERROR;
}

mqtt_result int4_callback(mqtt_codec *codec, mqtt_int4 value) {
  context *context = codec->context;
  context->called++;
  context->type = CONTEXT_TYPE_INT4;
  context->result.int4 = value;
  return MQTT_RESULT_DONE;
}

mqtt_result error_int4_callback(mqtt_codec *codec, mqtt_int4 value) {
  return MQTT_RESULT_ERROR;
}

mqtt_result intv_callback(mqtt_codec *codec, mqtt_intv value) {
  context *context = codec->context;
  context->called++;
  context->type = CONTEXT_TYPE_INTV;
  context->result.intv = value;
  return MQTT_RESULT_DONE;
}

mqtt_result error_intv_callback(mqtt_codec *codec, mqtt_intv value) {
  return MQTT_RESULT_ERROR;
}

mqtt_result binary_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  context *context = codec->context;
  context->called++;
  context->type = CONTEXT_TYPE_BINARY;
  context->result.binary.data = at;
  context->result.binary.length = length;
  return MQTT_RESULT_DONE;
}

mqtt_result error_binary_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  return MQTT_RESULT_ERROR;
}

mqtt_result utf8_string_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  context *context = codec->context;
  context->called++;
  context->type = CONTEXT_TYPE_UTF8_STRING;
  context->result.utf8_string.data = at;
  context->result.utf8_string.length = length;
  return MQTT_RESULT_DONE;
}

mqtt_result error_utf8_string_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  return MQTT_RESULT_ERROR;
}