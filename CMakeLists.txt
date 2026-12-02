cmake_minimum_required(VERSION 3.15)
project(mqtt_codec C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

option(MQTT_CODEC_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(MQTT_CODEC_BUILD_TESTS "Build the test suite" ON)

file(GLOB_RECURSE MQTT_CODEC_SOURCES CONFIGURE_DEPENDS src/*.c src/*.h)
add_library(mqtt_codec STATIC ${MQTT_CODEC_SOURCES})
target_include_directories(mqtt_codec PUBLIC src)
if (CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
  # The decoder resumes inside a switch, so its AWAIT macro falls through into a case label on purpose.
  target_compile_options(mqtt_codec PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion
      -Wno-implicit-fallthrough)
endif ()

if (MQTT_CODEC_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
  target_compile_options(mqtt_codec PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all)
endif ()

if (MQTT_CODEC_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif ()
