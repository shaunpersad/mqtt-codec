# Each target links libFuzzer, or the standalone driver when libFuzzer is not available.
function(mqtt_codec_add_fuzzer name source)
  if (MQTT_CODEC_LIBFUZZER)
    add_executable(${name} ${source} fuzz_support.c)
    target_compile_options(${name} PRIVATE -fsanitize=fuzzer)
    target_link_options(${name} PRIVATE -fsanitize=fuzzer)
  else ()
    add_executable(${name} ${source} fuzz_support.c standalone.c)
  endif ()
  target_link_libraries(${name} PRIVATE mqtt_codec::mqtt_codec)
  mqtt_codec_warnings(${name})
  mqtt_codec_sanitize(${name})
  # The build directory root keeps the paths that the README and CI use.
  set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
endfunction()

mqtt_codec_add_fuzzer(mqtt_codec_fuzz decode_fuzzer.c)
mqtt_codec_add_fuzzer(mqtt_codec_round_trip_fuzz round_trip_fuzzer.c)
