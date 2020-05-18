cmake_minimum_required(VERSION 3.15)
project(mqtt_codec C)

set(CMAKE_C_STANDARD 99)

add_library(mqtt_codec SHARED src/mqtt_codec.c src/mqtt_codec.h src/types/binary/mqtt_binary_encode.c src/types/binary/mqtt_binary_encode.h src/types/binary/mqtt_binary_decode.c src/types/binary/mqtt_binary_decode.h src/types/int2/mqtt_int2_encode.c src/types/int2/mqtt_int2_encode.h src/types/int2/mqtt_int2_decode.c src/types/int2/mqtt_int2_decode.h src/types/int4/mqtt_int4_encode.c src/types/int4/mqtt_int4_encode.h src/types/int4/mqtt_int4_decode.c src/types/int4/mqtt_int4_decode.h src/types/intv/mqtt_intv_encode.c src/types/intv/mqtt_intv_encode.h src/types/intv/mqtt_intv_decode.c src/types/intv/mqtt_intv_decode.h src/types/utf8_string/mqtt_utf8_string_encode.c src/types/utf8_string/mqtt_utf8_string_encode.h src/types/utf8_string/mqtt_utf8_string_decode.c src/types/utf8_string/mqtt_utf8_string_decode.h src/types/utf8_string_pair/mqtt_utf8_string_pair_encode.c src/types/utf8_string_pair/mqtt_utf8_string_pair_encode.h src/types/utf8_string_pair/mqtt_utf8_string_pair_decode.c src/types/utf8_string_pair/mqtt_utf8_string_pair_decode.h src/mqtt_defs.h src/_shared/mqtt_properties_emit.c src/_shared/mqtt_properties_emit.h src/packets/connect/mqtt_connect_decode.c src/packets/connect/mqtt_connect_decode.h src/_shared/mqtt_header_decode.c src/_shared/mqtt_header_decode.h src/_shared/mqtt_callbacks.c src/_shared/mqtt_callbacks.h src/_shared/mqtt_topic_match.c src/_shared/mqtt_topic_match.h src/packets/connack/mqtt_connack_decode.c src/packets/connack/mqtt_connack_decode.h)

add_subdirectory(tests)
