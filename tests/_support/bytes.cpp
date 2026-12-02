#include "bytes.h"

#include <cstdio>
#include <sstream>
#include <stdexcept>

Bytes operator+(Bytes left, const Bytes &right) {
  left.insert(left.end(), right.begin(), right.end());
  return left;
}

Bytes hex(const std::string &text) {
  Bytes bytes;
  std::istringstream stream(text);
  std::string pair;
  while (stream >> pair) {
    if (pair.size() != 2) {
      throw std::invalid_argument("hex() needs pairs of hex digits: " + pair);
    }
    bytes.push_back(static_cast<uint8_t>(std::stoul(pair, nullptr, 16)));
  }
  return bytes;
}

Bytes u8(uint8_t value) {
  return { value };
}

Bytes u16(uint16_t value) {
  return { static_cast<uint8_t>(value >> 8u), static_cast<uint8_t>(value & 0xFFu) };
}

Bytes u32(uint32_t value) {
  return { static_cast<uint8_t>(value >> 24u),
    static_cast<uint8_t>((value >> 16u) & 0xFFu),
    static_cast<uint8_t>((value >> 8u) & 0xFFu),
    static_cast<uint8_t>(value & 0xFFu) };
}

Bytes vbi(uint32_t value) {
  Bytes bytes;
  do {
    uint8_t byte = value % 128u;
    value /= 128u;
    if (value > 0) {
      byte |= 128u;
    }
    bytes.push_back(byte);
  } while (value > 0);
  return bytes;
}

Bytes raw(const std::string &text) {
  return Bytes(text.begin(), text.end());
}

Bytes str(const std::string &text) {
  return u16(static_cast<uint16_t>(text.size())) + raw(text);
}

Bytes bin(const Bytes &data) {
  return u16(static_cast<uint16_t>(data.size())) + data;
}

Bytes packet(uint8_t first_byte, const Bytes &rest) {
  return u8(first_byte) + vbi(static_cast<uint32_t>(rest.size())) + rest;
}

Bytes props(const Bytes &properties) {
  return vbi(static_cast<uint32_t>(properties.size())) + properties;
}

Bytes prop_byte(uint8_t identifier, uint8_t value) {
  return u8(identifier) + u8(value);
}

Bytes prop_u16(uint8_t identifier, uint16_t value) {
  return u8(identifier) + u16(value);
}

Bytes prop_u32(uint8_t identifier, uint32_t value) {
  return u8(identifier) + u32(value);
}

Bytes prop_vbi(uint8_t identifier, uint32_t value) {
  return u8(identifier) + vbi(value);
}

Bytes prop_str(uint8_t identifier, const std::string &value) {
  return u8(identifier) + str(value);
}

Bytes prop_bin(uint8_t identifier, const Bytes &value) {
  return u8(identifier) + bin(value);
}

Bytes prop_user(const std::string &name, const std::string &value) {
  return u8(0x26) + str(name) + str(value);
}

Bytes repeat(uint8_t fill, size_t count) {
  return Bytes(count, fill);
}

std::string to_hex(const Bytes &bytes) {
  std::string text;
  char buffer[4];
  for (size_t i = 0; i < bytes.size(); i++) {
    std::snprintf(buffer, sizeof(buffer), i ? " %02x" : "%02x", bytes[i]);
    text += buffer;
  }
  return text;
}
