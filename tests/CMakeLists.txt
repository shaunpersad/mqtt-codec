set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(GLOB_RECURSE MQTT_CODEC_TEST_SOURCES CONFIGURE_DEPENDS *.cpp *.h)
list(FILTER MQTT_CODEC_TEST_SOURCES EXCLUDE REGEX "/_catch/")

add_executable(tests_run ${MQTT_CODEC_TEST_SOURCES})
target_link_libraries(tests_run mqtt_codec)
add_test(NAME tests_run COMMAND tests_run)
