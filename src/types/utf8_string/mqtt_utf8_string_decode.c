#include "mqtt_utf8_string_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../binary/mqtt_binary_decode.h"
#include <stdio.h>
/**
 * The following utf8 decoder was sourced from Bjoern Hoehrmann's work (but very
 * slightly modified). I've included license and the original copyright. It is
 * then followed by my own mqtt_utf8_string_decode function.
 */

/**
 * BEGIN UTF8 DECODER
 */
/**
 * LICENSE
 *
 * Copyright (c) 2008-2009 Bjoern Hoehrmann <bjoern@hoehrmann.de>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

// Copyright (c) 2008-2010 Bjoern Hoehrmann <bjoern@hoehrmann.de>
// See http://bjoern.hoehrmann.de/utf-8/decoder/dfa/ for details.

#define UTF8_ACCEPT 0
#define UTF8_REJECT 12

static const uint8_t utf8d[] = {
    // The first part of the table maps bytes to character classes that
    // to reduce the size of the transition table and create bitmasks.
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    1,
    1,
    1,
    1,
    1,
    1,
    1,
    1,
    1,
    1,
    1,
    1,
    1,
    1,
    1,
    1,
    9,
    9,
    9,
    9,
    9,
    9,
    9,
    9,
    9,
    9,
    9,
    9,
    9,
    9,
    9,
    9,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    7,
    8,
    8,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    2,
    10,
    3,
    3,
    3,
    3,
    3,
    3,
    3,
    3,
    3,
    3,
    3,
    3,
    4,
    3,
    3,
    11,
    6,
    6,
    6,
    5,
    8,
    8,
    8,
    8,
    8,
    8,
    8,
    8,
    8,
    8,
    8,

    // The second part is a transition table that maps a combination
    // of a state of the automaton and a character class to a state.
    0,
    12,
    24,
    36,
    60,
    96,
    84,
    12,
    12,
    12,
    48,
    72,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    0,
    12,
    12,
    12,
    12,
    12,
    0,
    12,
    0,
    12,
    12,
    12,
    24,
    12,
    12,
    12,
    12,
    12,
    24,
    12,
    24,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    24,
    12,
    12,
    12,
    12,
    12,
    24,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    24,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    36,
    12,
    36,
    12,
    12,
    12,
    36,
    12,
    12,
    12,
    12,
    12,
    36,
    12,
    36,
    12,
    12,
    12,
    36,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
    12,
};

uint32_t static inline utf8_decode(uint32_t *state, uint32_t *code_point, uint32_t byte) {
  uint32_t type = utf8d[byte];
  *code_point =
      (*state != UTF8_ACCEPT) ? (byte & 0x3fu) | (*code_point << 6u) : (0xffu >> type) & (byte);

  *state = utf8d[256 + *state + type];
  return *state;
}
/**
 * END UTF8 DECODER
 */

mqtt_result mqtt_utf8_string_decode(mqtt_byte byte, mqtt_int2 *total_size,
                                    uint8_t *total_size_length, mqtt_int2 *length,
                                    uint32_t *utf8_state, mqtt_utf8_code_point *utf8_code_point) {

  mqtt_result binary_result = mqtt_binary_decode(byte, total_size, total_size_length, length);
  switch (binary_result) {
    case MQTT_RESULT_IGNORE:
      *utf8_state = UTF8_ACCEPT;
      *utf8_code_point = 0;
      return MQTT_RESULT_IGNORE;
    case MQTT_RESULT_CONTINUE:
    case MQTT_RESULT_DONE:
      if (*total_size == 0) {
        return MQTT_RESULT_DONE;
      }
      switch (utf8_decode(utf8_state, utf8_code_point, byte)) {
        case UTF8_ACCEPT:
          if (*utf8_code_point == 0) {
            return MQTT_RESULT_ERROR;
          }
          if (binary_result == MQTT_RESULT_DONE) {
            return MQTT_RESULT_DONE;
          }
          return MQTT_RESULT_CONTINUE;
        case UTF8_REJECT:
          return MQTT_RESULT_ERROR;
        default:
          if (binary_result == MQTT_RESULT_DONE) {
            return MQTT_RESULT_ERROR;
          }
          return MQTT_RESULT_IGNORE;
      }
    default:
      return MQTT_RESULT_ERROR;
  }
}

mqtt_result mqtt_topic_name_decode(mqtt_byte byte, mqtt_int2 *total_size,
                                   uint8_t *total_size_length, mqtt_int2 *length,
                                   uint32_t *utf8_state, mqtt_utf8_code_point *utf8_code_point) {
  mqtt_result result = mqtt_utf8_string_decode(byte, total_size, total_size_length, length,
                                               utf8_state, utf8_code_point);
  if ((result == MQTT_RESULT_CONTINUE || result == MQTT_RESULT_DONE) &&
      (*total_size == 0 || *utf8_code_point == MQTT_TOPIC_WILDCARD_SINGLE_LEVEL ||
       *utf8_code_point == MQTT_TOPIC_WILDCARD_MULTI_LEVEL)) {
    return MQTT_RESULT_ERROR;
  }
  return result;
}

mqtt_result mqtt_topic_filter_decode(mqtt_byte byte, mqtt_int2 *total_size,
                                     uint8_t *total_size_length, mqtt_int2 *length,
                                     uint32_t *utf8_state, mqtt_utf8_code_point *utf8_code_point,
                                     mqtt_utf8_code_point *last_utf8_code_point) {
  mqtt_result result = mqtt_utf8_string_decode(byte, total_size, total_size_length, length,
                                               utf8_state, utf8_code_point);
  if (result != MQTT_RESULT_CONTINUE && result != MQTT_RESULT_DONE) {
    *last_utf8_code_point = 0;
    return result;
  }
  if (*total_size == 0) {
    return MQTT_RESULT_ERROR;
  }
  switch (*utf8_code_point) {
    case MQTT_TOPIC_WILDCARD_SINGLE_LEVEL:
      if (*last_utf8_code_point && *last_utf8_code_point != MQTT_TOPIC_SEPARATOR) {
        return MQTT_RESULT_ERROR;
      }
      break;
    case MQTT_TOPIC_WILDCARD_MULTI_LEVEL:
      if (result != MQTT_RESULT_DONE ||
          (*last_utf8_code_point && *last_utf8_code_point != MQTT_TOPIC_SEPARATOR)) {
        return MQTT_RESULT_ERROR;
      }
      break;
    case MQTT_TOPIC_SEPARATOR:
      break;
    default:
      if (*last_utf8_code_point == MQTT_TOPIC_WILDCARD_SINGLE_LEVEL) {
        return MQTT_RESULT_ERROR;
      }
      break;
  }
  *last_utf8_code_point = *utf8_code_point;
  return result;
}

mqtt_result mqtt_utf8_string_emit(mqtt_codec *codec, mqtt_byte byte, mqtt_utf8_string_cb cb,
                                  int is_topic_name) {
  mqtt_result result =
      is_topic_name
          ? mqtt_topic_name_decode(byte, &codec->decoder.binary_total_size,
                                   &codec->decoder.binary_total_size_length,
                                   &codec->decoder.binary_length, &codec->decoder.utf8_state,
                                   &codec->decoder.utf8_code_point)
          : mqtt_utf8_string_decode(byte, &codec->decoder.binary_total_size,
                                    &codec->decoder.binary_total_size_length,
                                    &codec->decoder.binary_length, &codec->decoder.utf8_state,
                                    &codec->decoder.utf8_code_point);

  // printf("result: %d, total size %d, length %d \n", result, codec->decoder.binary_total_size,
  // codec->decoder.binary_length);
  if (result == MQTT_RESULT_DONE && codec->decoder.binary_total_size == 0) {
    return MQTT_RESULT_DONE;
  }
  if (result == MQTT_RESULT_ERROR) {
    codec->decoder.reason_code = MQTT_REASON_CODE_MALFORMED_PACKET;
    return MQTT_RESULT_ERROR;
  }
  if (result != MQTT_RESULT_DONE && codec->decoder.binary_length <= 2) {
    return MQTT_RESULT_IGNORE;
  }
  if (!codec->decoder.utf8_string_start_index_set) {
    codec->decoder.utf8_string_start_index = codec->decoder.data_parsed;
    codec->decoder.utf8_string_start_index_set = 1;
  }
  if (result == MQTT_RESULT_DONE ||
      codec->decoder.data_parsed == (codec->decoder.data_length - 1)) {

    if (mqtt_utf8_string_callback(
            cb, codec, &codec->decoder.data[codec->decoder.utf8_string_start_index],
            (codec->decoder.data_parsed + 1) - codec->decoder.utf8_string_start_index,
            codec->decoder.binary_total_size) == MQTT_RESULT_ERROR) {
      return MQTT_RESULT_ERROR;
    } else {
      codec->decoder.utf8_string_start_index = 0;
    }
  }
  return result;
}