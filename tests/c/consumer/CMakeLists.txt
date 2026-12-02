# A C-only project that uses the codec. tests/c/consumer.sh builds it.
cmake_minimum_required(VERSION 3.21)
project(mqtt_codec_consumer LANGUAGES C)

set(MQTT_CODEC_CONSUME "package" CACHE STRING "How to find the codec: package or subdirectory")
if (MQTT_CODEC_CONSUME STREQUAL "subdirectory")
  add_subdirectory(${MQTT_CODEC_SOURCE_DIR} mqtt_codec)
else ()
  find_package(mqtt_codec REQUIRED)
endif ()

add_executable(consumer ../smoke.c)
target_link_libraries(consumer PRIVATE mqtt_codec::mqtt_codec)
