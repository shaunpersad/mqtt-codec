#ifndef MQTT_CODEC_TESTS_BYTES_H
#define MQTT_CODEC_TESTS_BYTES_H

#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

/**
 * Builders for wire bytes. Tests use them to write expected packets by hand from the specification.
 * They never call the codec, so an expected value cannot inherit a codec bug.
 */

using Bytes = std::vector<uint8_t>;

Bytes operator+(Bytes left, const Bytes &right);

/* Parses space-separated hex pairs, for example hex("10 0c 00 04"). */
Bytes hex(const std::string &text);

Bytes u8(uint8_t value);
Bytes u16(uint16_t value);
Bytes u32(uint32_t value);

/* A Variable Byte Integer in the fewest bytes. */
Bytes vbi(uint32_t value);

/* The raw bytes of a string, with no length prefix. */
Bytes raw(const std::string &text);

/* A UTF-8 Encoded String or Binary Data: a 2-byte length, then the bytes. */
Bytes str(const std::string &text);
Bytes bin(const Bytes &data);

/* A whole packet: the first byte of the fixed header, the Remaining Length, then the rest. */
Bytes packet(uint8_t first_byte, const Bytes &rest);

/* A property list: the Property Length, then the properties. */
Bytes props(const Bytes &properties = {});

/* One property. */
Bytes prop_byte(uint8_t identifier, uint8_t value);
Bytes prop_u16(uint8_t identifier, uint16_t value);
Bytes prop_u32(uint8_t identifier, uint32_t value);
Bytes prop_vbi(uint8_t identifier, uint32_t value);
Bytes prop_str(uint8_t identifier, const std::string &value);
Bytes prop_bin(uint8_t identifier, const Bytes &value);
Bytes prop_user(const std::string &name, const std::string &value);

/* `count` copies of `fill`. */
Bytes repeat(uint8_t fill, size_t count);

std::string to_hex(const Bytes &bytes);

#endif // MQTT_CODEC_TESTS_BYTES_H
