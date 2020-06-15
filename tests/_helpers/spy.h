#ifndef MQTT_CODEC_SPY_H
#define MQTT_CODEC_SPY_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../../src/mqtt.h"

typedef enum spy_value_type {
  SPY_VALUE_TYPE_NONE,
  SPY_VALUE_TYPE_CODEC,
  SPY_VALUE_TYPE_BYTE_ANY,
  SPY_VALUE_TYPE_BYTE_BOOLEAN,
  SPY_VALUE_TYPE_BYTE_PAYLOAD_FORMAT,
  SPY_VALUE_TYPE_INT2_ANY,
  SPY_VALUE_TYPE_INT2_NON_ZERO,
  SPY_VALUE_TYPE_INT4_ANY,
  SPY_VALUE_TYPE_INT4_NON_ZERO,
  SPY_VALUE_TYPE_INTV_ANY,
  SPY_VALUE_TYPE_INTV_NON_ZERO,
  SPY_VALUE_TYPE_INTV_PROPERTIES_LENGTH,
  SPY_VALUE_TYPE_BINARY,
  SPY_VALUE_TYPE_UTF8_STRING_ANY,
  SPY_VALUE_TYPE_UTF8_STRING_TOPIC_NAME,
  SPY_VALUE_TYPE_UTF8_STRING_TOPIC_FILTER,
  SPY_VALUE_TYPE_UTF8_STRING_PAIR,
  SPY_VALUE_TYPE_ERROR
} spy_value_type;

typedef union {
  mqtt_codec *codec;
  mqtt_byte byte;
  mqtt_int2 int2;
  mqtt_int4 int4;
  mqtt_intv intv;
  mqtt_binary binary;
  mqtt_utf8_string utf8_string;
  mqtt_utf8_string utf8_string_pair_name;
  mqtt_utf8_string utf8_string_pair_value;
} spy_value;

typedef struct {
  spy_value_type value_type;
  spy_value value;
  size_t times_called;
} spy_context;

void spy_context_init(spy_context *context);

mqtt_result spy_codec_callback(mqtt_codec *codec);

mqtt_result spy_codec_error_callback(mqtt_codec *codec);

mqtt_result spy_byte_any_callback(mqtt_codec *codec, mqtt_byte value);

mqtt_result spy_byte_boolean_callback(mqtt_codec *codec, mqtt_byte value);

mqtt_result spy_byte_payload_format_callback(mqtt_codec *codec, mqtt_byte value);

mqtt_result spy_byte_error_callback(mqtt_codec *codec, mqtt_byte value);

mqtt_result spy_int2_any_callback(mqtt_codec *codec, mqtt_int2 value);

mqtt_result spy_int2_non_zero_callback(mqtt_codec *codec, mqtt_int2 value);

mqtt_result spy_int2_error_callback(mqtt_codec *codec, mqtt_int2 value);

mqtt_result spy_int4_any_callback(mqtt_codec *codec, mqtt_int4 value);

mqtt_result spy_int4_non_zero_callback(mqtt_codec *codec, mqtt_int4 value);

mqtt_result spy_int4_error_callback(mqtt_codec *codec, mqtt_int4 value);

mqtt_result spy_intv_any_callback(mqtt_codec *codec, mqtt_intv value);

mqtt_result spy_intv_non_zero_callback(mqtt_codec *codec, mqtt_intv value);

mqtt_result spy_intv_properties_length_callback(mqtt_codec *codec, mqtt_intv value);

mqtt_result spy_intv_error_callback(mqtt_codec *codec, mqtt_intv value);

mqtt_result spy_binary_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);

mqtt_result spy_binary_error_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);

mqtt_result spy_utf8_string_any_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);

mqtt_result spy_utf8_string_topic_name_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);

mqtt_result spy_utf8_string_topic_filter_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);

mqtt_result spy_utf8_string_error_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);

mqtt_result spy_utf8_string_pair_name_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);

mqtt_result spy_utf8_string_pair_value_callback(mqtt_codec *codec, mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_SPY_H
