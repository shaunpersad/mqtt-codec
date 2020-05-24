#include "mqtt_util_bitset.h"

#include <math.h>

static const int BITSET_UNIT_SIZE = 64;
static const uint64_t FLAG = 1;

int mqtt_util_bitset_add(mqtt_util_bitset *bitset, size_t value) {
  if (!value || (value > (bitset->num_units * BITSET_UNIT_SIZE))) {
    return 0;
  }
  value--;
  size_t unit_position = floor(value / (double)BITSET_UNIT_SIZE);
  size_t position_in_unit = value % BITSET_UNIT_SIZE;
  if (bitset->units[unit_position] & (FLAG << position_in_unit)) {
    return 0;
  }
  bitset->units[unit_position] |= (FLAG << position_in_unit);
  bitset->length++;
  return 1;
}

int mqtt_util_bitset_remove(mqtt_util_bitset *bitset, size_t value) {
  if (!value || (value > (bitset->num_units * BITSET_UNIT_SIZE))) {
    return 0;
  }
  value--;
  size_t unit_position = floor(value / (double)BITSET_UNIT_SIZE);
  size_t position_in_unit = value % BITSET_UNIT_SIZE;
  if (bitset->units[unit_position] & (FLAG << position_in_unit)) {
    bitset->units[unit_position] &= ~(FLAG << position_in_unit);
    bitset->length--;
  }
  return 1;
}