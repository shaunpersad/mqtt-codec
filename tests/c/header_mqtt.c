/* Checks that mqtt.h compiles on its own. ISO C does not allow an empty translation unit, so this defines one value. */
#include <mqtt_codec/mqtt.h>

const unsigned mqtt_codec_header_check_mqtt = MQTT_PROTOCOL_VERSION_5;
