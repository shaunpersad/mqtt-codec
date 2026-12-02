#include "internal.h"

#include <string.h>

void mqtt_codec_settings_init(mqtt_codec_settings *settings) {
  memset(settings, 0, sizeof(*settings));
}

void mqtt_limits_default(mqtt_codec_limits *limits) {
  memset(limits, 0, sizeof(*limits));
  limits->receive_maximum = MQTT_MAX_INT2;
  limits->maximum_packet_size = MQTT_MAX_PACKET_SIZE;
  limits->topic_alias_maximum = 0;
  limits->maximum_qos = 2;
  limits->retain_available = 1;
  limits->wildcard_subscription_available = 1;
  limits->subscription_identifiers_available = 1;
  limits->shared_subscription_available = 1;
}

void mqtt_codec_init(mqtt_codec *codec, mqtt_codec_mode mode, mqtt_codec_settings *settings, void *context) {
  memset(codec, 0, sizeof(*codec));
  codec->mode = mode;
  codec->connection_state = MQTT_CODEC_CONNECTION_STATE_NEW;
  codec->settings = settings;
  codec->context = context;
  mqtt_limits_default(&codec->local_limits);
  mqtt_limits_default(&codec->peer_limits);
  codec->session.request_problem_information = 1;
  codec->session.connect_session_expiry_zero = 1;
  codec->decoder.stop_result = MQTT_RESULT_DONE;
  mqtt_update_send_quota(codec);
}

void mqtt_update_send_quota(mqtt_codec *codec) {
  mqtt_int2 maximum = codec->peer_limits.receive_maximum;
  mqtt_int2 used = codec->encoder.quota_used;
  codec->send_quota = used >= maximum ? 0 : (mqtt_int2)(maximum - used);
}

mqtt_result mqtt_codec_fail(mqtt_codec *codec, mqtt_reason_code reason_code, const char *reason_string) {
  codec->decoder.reason_code = reason_code;
  codec->decoder.reason_string = mqtt_text(reason_string ? reason_string : "");
  codec->decoder.fail_called = 1;
  return MQTT_RESULT_ERROR;
}

mqtt_connect_return_code mqtt_reason_code_to_connect_return_code(mqtt_reason_code reason_code) {
  switch (reason_code) {
    case MQTT_REASON_CODE_SUCCESS:
      return MQTT_CONNECT_RETURN_CODE_ACCEPTED;
    case MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION:
      return MQTT_CONNECT_RETURN_CODE_UNACCEPTABLE_PROTOCOL_VERSION;
    case MQTT_REASON_CODE_CLIENT_IDENTIFIER_NOT_VALID:
      return MQTT_CONNECT_RETURN_CODE_IDENTIFIER_REJECTED;
    case MQTT_REASON_CODE_BAD_USERNAME_OR_PASSWORD:
      return MQTT_CONNECT_RETURN_CODE_BAD_USERNAME_OR_PASSWORD;
    case MQTT_REASON_CODE_NOT_AUTHORIZED:
      return MQTT_CONNECT_RETURN_CODE_NOT_AUTHORIZED;
    default:
      return MQTT_CONNECT_RETURN_CODE_SERVER_UNAVAILABLE;
  }
}
