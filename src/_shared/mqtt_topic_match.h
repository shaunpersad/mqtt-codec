#ifndef MQTT_CODEC_MQTT_TOPIC_MATCH_H
#define MQTT_CODEC_MQTT_TOPIC_MATCH_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../mqtt_defs.h"

int mqtt_topic_match(const mqtt_utf8_string *topic_name, const mqtt_utf8_string *topic_filter);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_TOPIC_MATCH_H
