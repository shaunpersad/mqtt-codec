#include "mqtt_callbacks.h"

mqtt_result mqtt_byte_callback(mqtt_byte_cb cb, mqtt_codec *codec, mqtt_byte value) {
  if (cb && cb(codec, value) != MQTT_RESULT_DONE) {
    codec->decoder.reason_code = MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR;
    return MQTT_RESULT_ERROR;
  }
  return MQTT_RESULT_DONE;
}
mqtt_result mqtt_int2_callback(mqtt_int2_cb cb, mqtt_codec *codec, mqtt_int2 value) {
  if (cb && cb(codec, value) != MQTT_RESULT_DONE) {
    codec->decoder.reason_code = MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR;
    return MQTT_RESULT_ERROR;
  }
  return MQTT_RESULT_DONE;
}
mqtt_result mqtt_int4_callback(mqtt_int4_cb cb, mqtt_codec *codec, mqtt_int4 value) {
  if (cb && cb(codec, value) != MQTT_RESULT_DONE) {
    codec->decoder.reason_code = MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR;
    return MQTT_RESULT_ERROR;
  }
  return MQTT_RESULT_DONE;
}
mqtt_result mqtt_intv_callback(mqtt_intv_cb cb, mqtt_codec *codec, mqtt_intv value) {
  if (cb && cb(codec, value) != MQTT_RESULT_DONE) {
    codec->decoder.reason_code = MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR;
    return MQTT_RESULT_ERROR;
  }
  return MQTT_RESULT_DONE;
}
mqtt_result mqtt_binary_callback(
    mqtt_binary_cb cb, mqtt_codec *codec, const mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  if (cb && cb(codec, at, length, total_length) != MQTT_RESULT_DONE) {
    codec->decoder.reason_code = MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR;
    return MQTT_RESULT_ERROR;
  }
  return MQTT_RESULT_DONE;
}
mqtt_result mqtt_utf8_string_callback(
    mqtt_utf8_string_cb cb, mqtt_codec *codec, const mqtt_byte *at, mqtt_int2 length, mqtt_int2 total_length) {
  if (cb && cb(codec, at, length, total_length) != MQTT_RESULT_DONE) {
    codec->decoder.reason_code = MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR;
    return MQTT_RESULT_ERROR;
  }
  return MQTT_RESULT_DONE;
}
mqtt_result mqtt_callback(mqtt_cb cb, mqtt_codec *codec) {
  if (cb && cb(codec) != MQTT_RESULT_DONE) {
    codec->decoder.reason_code = MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR;
    return MQTT_RESULT_ERROR;
  }
  return MQTT_RESULT_DONE;
}

mqtt_result mqtt_subscription_options_callback(
    mqtt_subscription_options_cb cb, mqtt_codec *codec, mqtt_subscription_options options) {
  if (cb && cb(codec, options) != MQTT_RESULT_DONE) {
    codec->decoder.reason_code = MQTT_REASON_CODE_IMPLEMENTATION_SPECIFIC_ERROR;
    return MQTT_RESULT_ERROR;
  }
  return MQTT_RESULT_DONE;
}