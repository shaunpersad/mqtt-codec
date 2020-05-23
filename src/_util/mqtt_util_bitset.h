#ifndef MQTT_CODEC_MQTT_UTIL_BITSET_H
#define MQTT_CODEC_MQTT_UTIL_BITSET_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef uint64_t mqtt_util_bitset_unit;

typedef struct {
  mqtt_util_bitset_unit *units;
  size_t num_units;
  size_t length;
} mqtt_util_bitset;

int mqtt_util_bitset_add(mqtt_util_bitset *bitset, size_t value);
int mqtt_util_bitset_remove(mqtt_util_bitset *bitset, size_t value);

#ifdef __cplusplus
}
#endif
#endif // MQTT_CODEC_MQTT_UTIL_BITSET_H
