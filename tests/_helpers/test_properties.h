#ifndef MQTT_CODEC_TEST_PROPERTIES_H
#define MQTT_CODEC_TEST_PROPERTIES_H
#include "../../src/mqtt_codec.h"
#include "../_fixtures/callbacks.h"
#ifdef __cplusplus
extern "C" {
#endif
mqtt_result test_properties(mqtt_codec *codec,
    const mqtt_property_identifier *properties,
    size_t num_properties,
    mqtt_decoder_state fn,
    int test_context,
    int is_success);
void set_allowed_properties(mqtt_codec *codec, const mqtt_property_identifier *properties, size_t num_properties);
#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_TEST_PROPERTIES_H
