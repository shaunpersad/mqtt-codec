# Checks that C projects can use the codec. None of these targets needs a C++ compiler.

# The public headers compile on their own as each C standard from C99 on, with no extensions and no warnings.
foreach (standard 99 11 17 23)
  if ("c_std_${standard}" IN_LIST CMAKE_C_COMPILE_FEATURES)
    add_library(mqtt_codec_headers_c${standard} OBJECT header_mqtt.c header_codec.c)
    target_link_libraries(mqtt_codec_headers_c${standard} PRIVATE mqtt_codec::mqtt_codec)
    set_target_properties(mqtt_codec_headers_c${standard} PROPERTIES
        C_STANDARD ${standard} C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    if (CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
      target_compile_options(mqtt_codec_headers_c${standard} PRIVATE -Wall -Wextra -pedantic-errors -Werror)
    endif ()
  endif ()
endforeach ()

add_executable(mqtt_codec_c_smoke smoke.c)
target_link_libraries(mqtt_codec_c_smoke PRIVATE mqtt_codec::mqtt_codec)
mqtt_codec_warnings(mqtt_codec_c_smoke)
mqtt_codec_sanitize(mqtt_codec_c_smoke)
add_test(NAME c_smoke COMMAND mqtt_codec_c_smoke)

# Builds the smoke test as a separate C-only project, in each way that a C project can use the codec.
if (UNIX)
  add_test(NAME c_consumer
      COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/consumer.sh ${PROJECT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR}/consumer)
  set_tests_properties(c_consumer PROPERTIES ENVIRONMENT "CC=${CMAKE_C_COMPILER}")
endif ()
