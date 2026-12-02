# Checks for C projects. These need no C++ compiler.
add_subdirectory(c)

if (NOT CMAKE_CXX_COMPILER_LOADED)
  return()
endif ()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Catch2 v3, vendored as its amalgamated files. The .cpp file defines main().
add_library(mqtt_codec_catch2 STATIC _catch/catch_amalgamated.cpp)
target_include_directories(mqtt_codec_catch2 SYSTEM PUBLIC _catch)
mqtt_codec_sanitize(mqtt_codec_catch2)

file(GLOB_RECURSE MQTT_CODEC_TEST_SOURCES CONFIGURE_DEPENDS
    _support/*.cpp _support/*.h codec/*.cpp spec/*.cpp)

add_executable(tests_run ${MQTT_CODEC_TEST_SOURCES})
target_link_libraries(tests_run PRIVATE mqtt_codec::mqtt_codec mqtt_codec_catch2)
mqtt_codec_sanitize(tests_run)
add_test(NAME tests_run COMMAND tests_run)
