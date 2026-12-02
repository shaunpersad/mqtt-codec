#ifndef MQTT_CODEC_TESTS_RECORDER_H
#define MQTT_CODEC_TESTS_RECORDER_H

#include "mqtt_codec/mqtt_codec.h"

#include <string>
#include <vector>

/**
 * Records every decoder callback as one readable event string, so a test can compare the whole sequence.
 *
 * The recorder joins the chunks of a string, binary, or payload field and records the field once it is whole.
 * It records "chunk_error" if the chunks break the chunk rules.
 *
 * Event formats:
 *   <packet>_begin                          for example "connect_begin"
 *   <packet>_properties_begin length=N      for example "publish_properties_begin length=5"
 *   will_properties_begin length=N
 *   property <name>=<value>                 numbers in decimal, strings and binary in quotes
 *   property user_property="name"="value"
 *   client_identifier="..."  will_topic="..."  will_payload="..."  username="..."  password="..."
 *   topic_name="..."  payload="..."  topic_filter="..."
 *   subscription_options qos=Q no_local=N retain_as_published=R retain_handling=H
 *   reason_code=0xNN                        a SUBACK or UNSUBACK Reason Code
 *   pingreq  pingresp
 *   <packet>_end <fields>                   the decoded packet fields, listed in recorder.cpp
 *
 * Quoted values show printable ASCII as is, and every other byte, '"', and '\' as \xNN.
 */
class Recorder {
public:
  std::vector<std::string> events;

  /* When an event starts with this prefix, the callback records it and then returns MQTT_RESULT_ERROR. */
  std::string fail_on;
  /* When not 0, the failing callback first calls mqtt_codec_fail with this Reason Code. */
  int fail_reason_code = 0;

  /* Sets every callback in `settings` to a recorder callback. The codec context must point to this recorder. */
  static void install(mqtt_codec_settings &settings);

  mqtt_result record(const std::string &event, mqtt_codec *codec);
  mqtt_result chunk(const std::string &name, mqtt_codec *codec, const mqtt_byte *at, size_t length, size_t total);

private:
  std::string pending;
  size_t pending_total = 0;
  bool pending_active = false;
  std::string user_property_name;
  bool user_property_name_done = false;
};

std::string quote(const std::string &bytes);

#endif // MQTT_CODEC_TESTS_RECORDER_H
