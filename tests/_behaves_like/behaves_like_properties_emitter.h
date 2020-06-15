#ifndef MQTT_CODEC_BEHAVES_LIKE_PROPERTIES_EMITTER_H
#define MQTT_CODEC_BEHAVES_LIKE_PROPERTIES_EMITTER_H
#ifdef __cplusplus
extern "C" {
#endif

#include "../../src/mqtt.h"
#include "../_helpers/spy.h"

spy_value_type value_type_for_property(mqtt_property_identifier property);
void set_properties_callbacks(mqtt_codec_settings *settings, mqtt_property_identifier *properties, size_t num_properties);
void set_properties_error_callbacks(mqtt_codec_settings *settings, mqtt_property_identifier *properties, size_t num_properties);
void set_allowed_properties(mqtt_codec *codec, mqtt_property_identifier *properties, size_t num_properties);
void set_properties_length(mqtt_codec *codec, mqtt_property_identifier *properties, size_t num_properties);
void set_value_for_property(mqtt_codec *codec, mqtt_property_identifier property);
void behaves_like_properties_emitter(
    mqtt_codec *codec, mqtt_property_identifier *properties, size_t num_properties, mqtt_decoder_state fn);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_BEHAVES_LIKE_PROPERTIES_EMITTER_H
