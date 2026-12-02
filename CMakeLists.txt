cmake_minimum_required(VERSION 3.15)
project(mqtt_codec C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

option(MQTT_CODEC_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(MQTT_CODEC_BUILD_TESTS "Build the test suite" ON)
option(MQTT_CODEC_BUILD_FUZZER "Build the fuzz target mqtt_codec_fuzz" OFF)
option(MQTT_CODEC_LIBFUZZER "Link the fuzz target with libFuzzer instead of the standalone driver" OFF)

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

if (MQTT_CODEC_BUILD_FUZZER)
  if (MQTT_CODEC_LIBFUZZER)
    # libFuzzer needs coverage feedback from the codec, not only from the fuzz target.
    target_compile_options(mqtt_codec PRIVATE -fsanitize=fuzzer-no-link)
  endif ()
  # Each target links libFuzzer, or the standalone driver when libFuzzer is not available.
  function(mqtt_codec_add_fuzzer name source)
    if (MQTT_CODEC_LIBFUZZER)
      add_executable(${name} ${source} fuzz/fuzz_support.c)
      target_compile_options(${name} PRIVATE -fsanitize=fuzzer)
      target_link_options(${name} PRIVATE -fsanitize=fuzzer)
    else ()
      add_executable(${name} ${source} fuzz/fuzz_support.c fuzz/standalone.c)
    endif ()
    target_link_libraries(${name} PRIVATE mqtt_codec)
  endfunction()
  mqtt_codec_add_fuzzer(mqtt_codec_fuzz fuzz/decode_fuzzer.c)
  mqtt_codec_add_fuzzer(mqtt_codec_round_trip_fuzz fuzz/round_trip_fuzzer.c)
endif ()
