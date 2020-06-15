#include "spy.h"

#include "string.h"

static inline mqtt_result spy_error_callback(mqtt_codec *codec) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_ERROR;
  return MQTT_RESULT_ERROR;
}

void spy_context_init(spy_context *context) {
  memset(context, 0, sizeof(*context));
}

mqtt_result spy_codec_callback(mqtt_codec *codec) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_CODEC;
  context->value.codec = codec;
  return MQTT_RESULT_DONE;
}

mqtt_result spy_codec_error_callback(mqtt_codec *codec) {
  return spy_error_callback(codec);
}

mqtt_result spy_byte_any_callback(mqtt_codec *codec, mqtt_byte value) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_BYTE_ANY;
  context->value.byte = value;
  return MQTT_RESULT_DONE;
}

mqtt_result spy_byte_boolean_callback(mqtt_codec *codec, mqtt_byte value) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_BYTE_BOOLEAN;
  context->value.byte = value;
  return MQTT_RESULT_DONE;
}

mqtt_result spy_byte_payload_format_callback(mqtt_codec *codec, mqtt_byte value) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_BYTE_PAYLOAD_FORMAT;
  context->value.byte = value;
  return MQTT_RESULT_DONE;
}

mqtt_result spy_byte_error_callback(mqtt_codec *codec, mqtt_byte value) {
  return spy_error_callback(codec);
}

mqtt_result spy_int2_any_callback(mqtt_codec *codec, mqtt_int2 value) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_INT2_ANY;
  context->value.int2 = value;
  return MQTT_RESULT_DONE;
}

mqtt_result spy_int2_non_zero_callback(mqtt_codec *codec, mqtt_int2 value) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_INT2_NON_ZERO;
  context->value.int2 = value;
  return MQTT_RESULT_DONE;
}

mqtt_result spy_int2_error_callback(mqtt_codec *codec, mqtt_int2 value) {
  return spy_error_callback(codec);
}

mqtt_result spy_int4_any_callback(mqtt_codec *codec, mqtt_int4 value) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_INT4_ANY;
  context->value.int4 = value;
  return MQTT_RESULT_DONE;
}

mqtt_result spy_int4_non_zero_callback(mqtt_codec *codec, mqtt_int4 value) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_INT4_NON_ZERO;
  context->value.int4 = value;
  return MQTT_RESULT_DONE;
}

mqtt_result spy_int4_error_callback(mqtt_codec *codec, mqtt_int4 value) {
  return spy_error_callback(codec);
}

mqtt_result spy_intv_any_callback(mqtt_codec *codec, mqtt_intv value) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_INTV_ANY;
  context->value.intv = value;
  return MQTT_RESULT_DONE;
}

mqtt_result spy_intv_non_zero_callback(mqtt_codec *codec, mqtt_intv value) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_INTV_NON_ZERO;
  context->value.intv = value;
  return MQTT_RESULT_DONE;
}

mqtt_result spy_intv_properties_length_callback(mqtt_codec *codec, mqtt_intv value) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_INTV_PROPERTIES_LENGTH;
  context->value.intv = value;
  return MQTT_RESULT_DONE;
}

mqtt_result spy_intv_error_callback(mqtt_codec *codec, mqtt_intv value) {
  return spy_error_callback(codec);
}

mqtt_result spy_binary_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_BINARY;
  context->value.binary.length = length;
  context->value.binary.data = at;
  return MQTT_RESULT_DONE;
}

mqtt_result spy_binary_error_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  return spy_error_callback(codec);
}

mqtt_result spy_utf8_string_any_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_UTF8_STRING_ANY;
  context->value.utf8_string.length = length;
  context->value.utf8_string.data = at;
  return MQTT_RESULT_DONE;
}

mqtt_result spy_utf8_string_topic_name_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_UTF8_STRING_TOPIC_NAME;
  context->value.utf8_string.length = length;
  context->value.utf8_string.data = at;
  return MQTT_RESULT_DONE;
}

mqtt_result spy_utf8_string_topic_filter_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_UTF8_STRING_TOPIC_FILTER;
  context->value.utf8_string.length = length;
  context->value.utf8_string.data = at;
  return MQTT_RESULT_DONE;
}

mqtt_result spy_utf8_string_error_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  return spy_error_callback(codec);
}

mqtt_result spy_utf8_string_pair_name_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_UTF8_STRING_PAIR;
  context->value.utf8_string_pair_name.length = length;
  context->value.utf8_string_pair_name.data = at;
  return MQTT_RESULT_DONE;
}

mqtt_result spy_utf8_string_pair_value_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  spy_context *context = codec->context;
  context->times_called++;
  context->value_type = SPY_VALUE_TYPE_UTF8_STRING_PAIR;
  context->value.utf8_string_pair_value.length = length;
  context->value.utf8_string_pair_value.data = at;
  return MQTT_RESULT_DONE;
}