project(mqtt_codec)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 17)

add_executable(tests_run types/binary/mqtt_binary_decode.cpp types/int2/mqtt_int2_decode.cpp types/int4/mqtt_int4_decode.cpp types/intv/mqtt_intv_decode.cpp types/utf8_string/mqtt_utf8_string_decode.cpp mqtt_codec.cpp _shared/mqtt_header_decode.cpp _shared/mqtt_properties_emit.cpp packets/connect/mqtt_connect_decode.cpp spec/mqtt_connect.cpp _fixtures/connect_packet.c _shared/mqtt_callbacks.cpp _fixtures/callbacks.c _fixtures/callbacks.h _helpers/test_properties.cpp _helpers/test_properties.h)
target_link_libraries(tests_run mqtt_codec)