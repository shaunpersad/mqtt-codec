cmake_minimum_required(VERSION 3.21)

# The library is C only. C++ is enabled only for the test suite, so a C project can build and use the codec
# without a C++ compiler.
project(mqtt_codec
    VERSION 1.0.0
    DESCRIPTION "A streaming MQTT 3.1.1 and MQTT 5.0 codec in C99"
    HOMEPAGE_URL "https://github.com/shaunpersad/mqtt-codec"
    LANGUAGES C)

option(MQTT_CODEC_BUILD_TESTS "Build the tests. The test suite needs a C++17 compiler." ${PROJECT_IS_TOP_LEVEL})
option(MQTT_CODEC_BUILD_FUZZER "Build the fuzz targets" OFF)
option(MQTT_CODEC_LIBFUZZER "Link the fuzz targets with libFuzzer instead of the standalone driver" OFF)
option(MQTT_CODEC_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(MQTT_CODEC_WERROR "Treat compiler warnings as errors" OFF)
option(MQTT_CODEC_INSTALL "Generate the install rules" ${PROJECT_IS_TOP_LEVEL})

if (PROJECT_IS_TOP_LEVEL)
  set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
endif ()

# These apply to this project's directories only, never to a parent project.
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

include(GNUInstallDirs)

# Adds the sanitizer flags to one of this project's targets.
function(mqtt_codec_sanitize target)
  if (MQTT_CODEC_SANITIZE)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all
        -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
  endif ()
endfunction()

# Adds the warning flags to one of this project's C targets. A parent project that adds the codec with
# add_subdirectory keeps its own warning flags.
function(mqtt_codec_warnings target)
  if (PROJECT_IS_TOP_LEVEL AND CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
    if (MQTT_CODEC_WERROR)
      target_compile_options(${target} PRIVATE -Werror)
    endif ()
  endif ()
endfunction()

add_library(mqtt_codec STATIC
    src/codec.c
    src/decode.c
    src/encode.c
    src/rules.c
    src/internal.h
    include/mqtt_codec/mqtt.h
    include/mqtt_codec/mqtt_codec.h)
add_library(mqtt_codec::mqtt_codec ALIAS mqtt_codec)
# The public headers need C99, so a consumer compiles them as C99 or later. CMake fails on a compile feature that
# it does not know for the compiler, so the requirement applies only where CMake knows it.
if ("c_std_99" IN_LIST CMAKE_C_COMPILE_FEATURES)
  target_compile_features(mqtt_codec PUBLIC c_std_99)
endif ()
# A consumer can link the static library into a shared library.
set_target_properties(mqtt_codec PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(mqtt_codec
    PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE src)
mqtt_codec_warnings(mqtt_codec)
if (CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
  # The decoder resumes inside a switch, so its AWAIT macro falls through into a case label on purpose.
  target_compile_options(mqtt_codec PRIVATE -Wno-implicit-fallthrough)
endif ()
mqtt_codec_sanitize(mqtt_codec)
if (MQTT_CODEC_BUILD_FUZZER AND MQTT_CODEC_LIBFUZZER)
  # libFuzzer needs coverage feedback from the codec, not only from the fuzz target.
  target_compile_options(mqtt_codec PRIVATE -fsanitize=fuzzer-no-link)
endif ()

if (MQTT_CODEC_INSTALL)
  include(cmake/install.cmake)
endif ()

if (MQTT_CODEC_BUILD_TESTS)
  include(CheckLanguage)
  check_language(CXX)
  if (CMAKE_CXX_COMPILER)
    enable_language(CXX)
  else ()
    message(WARNING "mqtt_codec: no C++ compiler, so only the C tests build. The spec test suite needs C++17.")
  endif ()
  enable_testing()
  add_subdirectory(tests)
endif ()

if (MQTT_CODEC_BUILD_FUZZER)
  add_subdirectory(fuzz)
endif ()
