/* Checks that mqtt_codec.h compiles on its own, and declares the entry points. */
#include <mqtt_codec/mqtt_codec.h>

void (*const mqtt_codec_header_check_init)(mqtt_codec_settings *) = mqtt_codec_settings_init;
