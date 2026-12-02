#include "recorder.h"

#include <cstdio>

namespace {

Recorder &recorder(mqtt_codec *codec) {
  return *static_cast<Recorder *>(codec->context);
}

std::string hex_byte(unsigned value) {
  char buffer[8];
  std::snprintf(buffer, sizeof(buffer), "0x%02x", value & 0xFFu);
  return buffer;
}

const mqtt_packet &packet(mqtt_codec *codec) {
  return codec->decoder.packet;
}

std::string ack_fields(const mqtt_ack_packet &ack) {
  return " packet_identifier=" + std::to_string(ack.packet_identifier) + " reason_code=" + hex_byte(ack.reason_code);
}

/* The fields that each end event lists. */
std::string end_fields(mqtt_codec *codec) {
  const mqtt_packet &p = packet(codec);
  switch (p.header.type) {
    case MQTT_PACKET_TYPE_CONNECT: {
      const mqtt_connect_packet &c = p.body.connect;
      return " protocol_version=" + std::to_string(c.protocol_version) + " clean_start=" + std::to_string(c.flags.clean_start) +
             " will=" + std::to_string(c.flags.will) + " will_qos=" + std::to_string(c.flags.will_qos) +
             " will_retain=" + std::to_string(c.flags.will_retain) + " username=" + std::to_string(c.flags.username) +
             " password=" + std::to_string(c.flags.password) + " keep_alive=" + std::to_string(c.keep_alive);
    }
    case MQTT_PACKET_TYPE_CONNACK:
      return " session_present=" + std::to_string(p.body.connack.session_present) +
             " reason_code=" + hex_byte(p.body.connack.reason_code);
    case MQTT_PACKET_TYPE_PUBLISH:
      return " dup=" + std::to_string(p.body.publish.flags.dup) + " qos=" + std::to_string(p.body.publish.flags.qos) +
             " retain=" + std::to_string(p.body.publish.flags.retain) +
             " packet_identifier=" + std::to_string(p.body.publish.packet_identifier);
    case MQTT_PACKET_TYPE_PUBACK:
      return ack_fields(p.body.puback);
    case MQTT_PACKET_TYPE_PUBREC:
      return ack_fields(p.body.pubrec);
    case MQTT_PACKET_TYPE_PUBREL:
      return ack_fields(p.body.pubrel);
    case MQTT_PACKET_TYPE_PUBCOMP:
      return ack_fields(p.body.pubcomp);
    case MQTT_PACKET_TYPE_SUBSCRIBE:
      return " packet_identifier=" + std::to_string(p.body.subscribe.packet_identifier);
    case MQTT_PACKET_TYPE_SUBACK:
      return " packet_identifier=" + std::to_string(p.body.suback.packet_identifier);
    case MQTT_PACKET_TYPE_UNSUBSCRIBE:
      return " packet_identifier=" + std::to_string(p.body.unsubscribe.packet_identifier);
    case MQTT_PACKET_TYPE_UNSUBACK:
      return " packet_identifier=" + std::to_string(p.body.unsuback.packet_identifier);
    case MQTT_PACKET_TYPE_DISCONNECT:
      return " reason_code=" + hex_byte(p.body.disconnect.reason_code);
    case MQTT_PACKET_TYPE_AUTH:
      return " reason_code=" + hex_byte(p.body.auth.reason_code);
    default:
      return "";
  }
}

#define SIMPLE(fn, event)                                                                                                        \
  mqtt_result fn(mqtt_codec *codec) {                                                                                            \
    return recorder(codec).record(event, codec);                                                                                 \
  }
#define END(fn, event)                                                                                                           \
  mqtt_result fn(mqtt_codec *codec) {                                                                                            \
    return recorder(codec).record(std::string(event) + end_fields(codec), codec);                                                \
  }
#define LENGTH(fn, event)                                                                                                        \
  mqtt_result fn(mqtt_codec *codec, mqtt_intv value) {                                                                           \
    return recorder(codec).record(std::string(event) + " length=" + std::to_string(value), codec);                               \
  }
#define NUMBER(fn, type, name)                                                                                                   \
  mqtt_result fn(mqtt_codec *codec, type value) {                                                                                \
    return recorder(codec).record("property " name "=" + std::to_string(value), codec);                                          \
  }
#define CHUNKED(fn, length_type, name)                                                                                           \
  mqtt_result fn(mqtt_codec *codec, const mqtt_byte *at, length_type length, length_type total) {                                \
    return recorder(codec).chunk(name, codec, at, length, total);                                                                \
  }

NUMBER(on_payload_format_indicator, mqtt_byte, "payload_format_indicator")
NUMBER(on_message_expiry_interval, mqtt_int4, "message_expiry_interval")
CHUNKED(on_content_type, mqtt_int2, "property content_type")
CHUNKED(on_response_topic, mqtt_int2, "property response_topic")
CHUNKED(on_correlation_data, mqtt_int2, "property correlation_data")
NUMBER(on_subscription_identifier, mqtt_intv, "subscription_identifier")
NUMBER(on_session_expiry_interval, mqtt_int4, "session_expiry_interval")
CHUNKED(on_assigned_client_identifier, mqtt_int2, "property assigned_client_identifier")
NUMBER(on_server_keep_alive, mqtt_int2, "server_keep_alive")
CHUNKED(on_authentication_method, mqtt_int2, "property authentication_method")
CHUNKED(on_authentication_data, mqtt_int2, "property authentication_data")
NUMBER(on_request_problem_information, mqtt_byte, "request_problem_information")
NUMBER(on_will_delay_interval, mqtt_int4, "will_delay_interval")
NUMBER(on_request_response_information, mqtt_byte, "request_response_information")
CHUNKED(on_response_information, mqtt_int2, "property response_information")
CHUNKED(on_server_reference, mqtt_int2, "property server_reference")
CHUNKED(on_reason_string, mqtt_int2, "property reason_string")
NUMBER(on_receive_maximum, mqtt_int2, "receive_maximum")
NUMBER(on_topic_alias_maximum, mqtt_int2, "topic_alias_maximum")
NUMBER(on_topic_alias, mqtt_int2, "topic_alias")
NUMBER(on_maximum_qos, mqtt_byte, "maximum_qos")
NUMBER(on_retain_available, mqtt_byte, "retain_available")
CHUNKED(on_user_property_name, mqtt_int2, "\x01user_property_name")
CHUNKED(on_user_property_value, mqtt_int2, "\x01user_property_value")
NUMBER(on_maximum_packet_size, mqtt_int4, "maximum_packet_size")
NUMBER(on_wildcard_subscription_available, mqtt_byte, "wildcard_subscription_available")
NUMBER(on_subscription_identifier_available, mqtt_byte, "subscription_identifier_available")
NUMBER(on_shared_subscription_available, mqtt_byte, "shared_subscription_available")

SIMPLE(on_connect_begin, "connect_begin")
LENGTH(on_connect_properties_begin, "connect_properties_begin")
CHUNKED(on_client_identifier, mqtt_int2, "client_identifier")
LENGTH(on_will_properties_begin, "will_properties_begin")
CHUNKED(on_will_topic, mqtt_int2, "will_topic")
CHUNKED(on_will_payload, mqtt_int2, "will_payload")
CHUNKED(on_username, mqtt_int2, "username")
CHUNKED(on_password, mqtt_int2, "password")
END(on_connect_end, "connect_end")

SIMPLE(on_connack_begin, "connack_begin")
LENGTH(on_connack_properties_begin, "connack_properties_begin")
END(on_connack_end, "connack_end")

SIMPLE(on_publish_begin, "publish_begin")
CHUNKED(on_topic_name, mqtt_int2, "topic_name")
LENGTH(on_publish_properties_begin, "publish_properties_begin")
CHUNKED(on_payload, size_t, "payload")
END(on_publish_end, "publish_end")

SIMPLE(on_puback_begin, "puback_begin")
LENGTH(on_puback_properties_begin, "puback_properties_begin")
END(on_puback_end, "puback_end")
SIMPLE(on_pubrec_begin, "pubrec_begin")
LENGTH(on_pubrec_properties_begin, "pubrec_properties_begin")
END(on_pubrec_end, "pubrec_end")
SIMPLE(on_pubrel_begin, "pubrel_begin")
LENGTH(on_pubrel_properties_begin, "pubrel_properties_begin")
END(on_pubrel_end, "pubrel_end")
SIMPLE(on_pubcomp_begin, "pubcomp_begin")
LENGTH(on_pubcomp_properties_begin, "pubcomp_properties_begin")
END(on_pubcomp_end, "pubcomp_end")

SIMPLE(on_subscribe_begin, "subscribe_begin")
LENGTH(on_subscribe_properties_begin, "subscribe_properties_begin")
CHUNKED(on_subscribe_topic_filter, mqtt_int2, "topic_filter")
mqtt_result on_subscription_options(mqtt_codec *codec, mqtt_subscription_options o) {
  return recorder(codec).record("subscription_options qos=" + std::to_string(o.qos) + " no_local=" + std::to_string(o.no_local) +
                                    " retain_as_published=" + std::to_string(o.retain_as_published) +
                                    " retain_handling=" + std::to_string(o.retain_handling),
      codec);
}
END(on_subscribe_end, "subscribe_end")

SIMPLE(on_suback_begin, "suback_begin")
LENGTH(on_suback_properties_begin, "suback_properties_begin")
mqtt_result on_suback_reason_code(mqtt_codec *codec, mqtt_byte value) {
  return recorder(codec).record("reason_code=" + hex_byte(value), codec);
}
END(on_suback_end, "suback_end")

SIMPLE(on_unsubscribe_begin, "unsubscribe_begin")
LENGTH(on_unsubscribe_properties_begin, "unsubscribe_properties_begin")
CHUNKED(on_unsubscribe_topic_filter, mqtt_int2, "topic_filter")
END(on_unsubscribe_end, "unsubscribe_end")

SIMPLE(on_unsuback_begin, "unsuback_begin")
LENGTH(on_unsuback_properties_begin, "unsuback_properties_begin")
mqtt_result on_unsuback_reason_code(mqtt_codec *codec, mqtt_byte value) {
  return recorder(codec).record("reason_code=" + hex_byte(value), codec);
}
END(on_unsuback_end, "unsuback_end")

SIMPLE(on_pingreq, "pingreq")
SIMPLE(on_pingresp, "pingresp")

SIMPLE(on_disconnect_begin, "disconnect_begin")
LENGTH(on_disconnect_properties_begin, "disconnect_properties_begin")
END(on_disconnect_end, "disconnect_end")

SIMPLE(on_auth_begin, "auth_begin")
LENGTH(on_auth_properties_begin, "auth_properties_begin")
END(on_auth_end, "auth_end")

} // namespace

std::string quote(const std::string &bytes) {
  std::string text = "\"";
  for (unsigned char c : bytes) {
    if (c >= 0x20 && c < 0x7F && c != '"' && c != '\\') {
      text += static_cast<char>(c);
    } else {
      char buffer[8];
      std::snprintf(buffer, sizeof(buffer), "\\x%02x", c);
      text += buffer;
    }
  }
  return text + "\"";
}

void Recorder::install(mqtt_codec_settings &s) {
  s.on_property_payload_format_indicator = on_payload_format_indicator;
  s.on_property_message_expiry_interval = on_message_expiry_interval;
  s.on_property_content_type = on_content_type;
  s.on_property_response_topic = on_response_topic;
  s.on_property_correlation_data = on_correlation_data;
  s.on_property_subscription_identifier = on_subscription_identifier;
  s.on_property_session_expiry_interval = on_session_expiry_interval;
  s.on_property_assigned_client_identifier = on_assigned_client_identifier;
  s.on_property_server_keep_alive = on_server_keep_alive;
  s.on_property_authentication_method = on_authentication_method;
  s.on_property_authentication_data = on_authentication_data;
  s.on_property_request_problem_information = on_request_problem_information;
  s.on_property_will_delay_interval = on_will_delay_interval;
  s.on_property_request_response_information = on_request_response_information;
  s.on_property_response_information = on_response_information;
  s.on_property_server_reference = on_server_reference;
  s.on_property_reason_string = on_reason_string;
  s.on_property_receive_maximum = on_receive_maximum;
  s.on_property_topic_alias_maximum = on_topic_alias_maximum;
  s.on_property_topic_alias = on_topic_alias;
  s.on_property_maximum_qos = on_maximum_qos;
  s.on_property_retain_available = on_retain_available;
  s.on_property_user_property_name = on_user_property_name;
  s.on_property_user_property_value = on_user_property_value;
  s.on_property_maximum_packet_size = on_maximum_packet_size;
  s.on_property_wildcard_subscription_available = on_wildcard_subscription_available;
  s.on_property_subscription_identifier_available = on_subscription_identifier_available;
  s.on_property_shared_subscription_available = on_shared_subscription_available;

  s.on_connect_begin = on_connect_begin;
  s.on_connect_properties_begin = on_connect_properties_begin;
  s.on_connect_client_identifier = on_client_identifier;
  s.on_connect_will_properties_begin = on_will_properties_begin;
  s.on_connect_will_topic = on_will_topic;
  s.on_connect_will_payload = on_will_payload;
  s.on_connect_username = on_username;
  s.on_connect_password = on_password;
  s.on_connect_end = on_connect_end;

  s.on_connack_begin = on_connack_begin;
  s.on_connack_properties_begin = on_connack_properties_begin;
  s.on_connack_end = on_connack_end;

  s.on_publish_begin = on_publish_begin;
  s.on_publish_topic_name = on_topic_name;
  s.on_publish_properties_begin = on_publish_properties_begin;
  s.on_publish_payload = on_payload;
  s.on_publish_end = on_publish_end;

  s.on_puback_begin = on_puback_begin;
  s.on_puback_properties_begin = on_puback_properties_begin;
  s.on_puback_end = on_puback_end;
  s.on_pubrec_begin = on_pubrec_begin;
  s.on_pubrec_properties_begin = on_pubrec_properties_begin;
  s.on_pubrec_end = on_pubrec_end;
  s.on_pubrel_begin = on_pubrel_begin;
  s.on_pubrel_properties_begin = on_pubrel_properties_begin;
  s.on_pubrel_end = on_pubrel_end;
  s.on_pubcomp_begin = on_pubcomp_begin;
  s.on_pubcomp_properties_begin = on_pubcomp_properties_begin;
  s.on_pubcomp_end = on_pubcomp_end;

  s.on_subscribe_begin = on_subscribe_begin;
  s.on_subscribe_properties_begin = on_subscribe_properties_begin;
  s.on_subscribe_topic_filter = on_subscribe_topic_filter;
  s.on_subscribe_subscription_options = on_subscription_options;
  s.on_subscribe_end = on_subscribe_end;

  s.on_suback_begin = on_suback_begin;
  s.on_suback_properties_begin = on_suback_properties_begin;
  s.on_suback_reason_code = on_suback_reason_code;
  s.on_suback_end = on_suback_end;

  s.on_unsubscribe_begin = on_unsubscribe_begin;
  s.on_unsubscribe_properties_begin = on_unsubscribe_properties_begin;
  s.on_unsubscribe_topic_filter = on_unsubscribe_topic_filter;
  s.on_unsubscribe_end = on_unsubscribe_end;

  s.on_unsuback_begin = on_unsuback_begin;
  s.on_unsuback_properties_begin = on_unsuback_properties_begin;
  s.on_unsuback_reason_code = on_unsuback_reason_code;
  s.on_unsuback_end = on_unsuback_end;

  s.on_pingreq = on_pingreq;
  s.on_pingresp = on_pingresp;

  s.on_disconnect_begin = on_disconnect_begin;
  s.on_disconnect_properties_begin = on_disconnect_properties_begin;
  s.on_disconnect_end = on_disconnect_end;

  s.on_auth_begin = on_auth_begin;
  s.on_auth_properties_begin = on_auth_properties_begin;
  s.on_auth_end = on_auth_end;
}

mqtt_result Recorder::record(const std::string &event, mqtt_codec *codec) {
  events.push_back(event);
  if (!fail_on.empty() && event.compare(0, fail_on.size(), fail_on) == 0) {
    if (fail_reason_code) {
      mqtt_codec_fail(codec, static_cast<mqtt_reason_code>(fail_reason_code), "recorder failure");
    }
    return MQTT_RESULT_ERROR;
  }
  return MQTT_RESULT_DONE;
}

mqtt_result Recorder::chunk(const std::string &name, mqtt_codec *codec, const mqtt_byte *at, size_t length, size_t total) {
  if (pending_active && total != pending_total) {
    pending_active = false;
    return record("chunk_error", codec);
  }
  if (!pending_active) {
    pending.clear();
    pending_total = total;
    pending_active = true;
  }
  if (length > 0) {
    if (at == nullptr) {
      pending_active = false;
      return record("chunk_error", codec);
    }
    pending.append(reinterpret_cast<const char *>(at), length);
  }
  if (pending.size() > pending_total) {
    pending_active = false;
    return record("chunk_error", codec);
  }
  if (pending.size() < pending_total) {
    return MQTT_RESULT_DONE;
  }
  pending_active = false;
  /* A User Property arrives as a name, then a value. The recorder records the pair as one event. */
  if (name == "\x01user_property_name") {
    user_property_name = pending;
    user_property_name_done = true;
    return MQTT_RESULT_DONE;
  }
  if (name == "\x01user_property_value") {
    if (!user_property_name_done) {
      return record("chunk_error", codec);
    }
    user_property_name_done = false;
    return record("property user_property=" + quote(user_property_name) + "=" + quote(pending), codec);
  }
  return record(name + "=" + quote(pending), codec);
}
