# Installs the library, its headers, a CMake package for find_package(mqtt_codec), and a pkg-config file for
# builds that do not use CMake.

include(CMakePackageConfigHelpers)

set(MQTT_CODEC_CMAKE_DIR "${CMAKE_INSTALL_LIBDIR}/cmake/mqtt_codec")

install(TARGETS mqtt_codec EXPORT mqtt_codec_targets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY include/mqtt_codec DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT mqtt_codec_targets
    NAMESPACE mqtt_codec::
    FILE mqtt_codec-targets.cmake
    DESTINATION ${MQTT_CODEC_CMAKE_DIR})

configure_package_config_file(cmake/mqtt_codec-config.cmake.in
    "${PROJECT_BINARY_DIR}/mqtt_codec-config.cmake"
    INSTALL_DESTINATION ${MQTT_CODEC_CMAKE_DIR})
# Releases follow Semantic Versioning, so any release with the same major version is compatible.
write_basic_package_version_file("${PROJECT_BINARY_DIR}/mqtt_codec-config-version.cmake"
    COMPATIBILITY SameMajorVersion)
install(FILES "${PROJECT_BINARY_DIR}/mqtt_codec-config.cmake" "${PROJECT_BINARY_DIR}/mqtt_codec-config-version.cmake"
    DESTINATION ${MQTT_CODEC_CMAKE_DIR})

# The pkg-config file finds the prefix from its own location, so the install tree can move.
set(MQTT_CODEC_PKGCONFIG_DIR "${CMAKE_INSTALL_LIBDIR}/pkgconfig")
if (IS_ABSOLUTE "${MQTT_CODEC_PKGCONFIG_DIR}")
  set(MQTT_CODEC_PKGCONFIG_PREFIX "${CMAKE_INSTALL_PREFIX}")
else ()
  file(RELATIVE_PATH MQTT_CODEC_PKGCONFIG_UP "/root/${MQTT_CODEC_PKGCONFIG_DIR}" "/root")
  string(REGEX REPLACE "/$" "" MQTT_CODEC_PKGCONFIG_UP "${MQTT_CODEC_PKGCONFIG_UP}")
  set(MQTT_CODEC_PKGCONFIG_PREFIX "\${pcfiledir}/${MQTT_CODEC_PKGCONFIG_UP}")
endif ()
foreach (dir LIBDIR INCLUDEDIR)
  if (IS_ABSOLUTE "${CMAKE_INSTALL_${dir}}")
    set(MQTT_CODEC_PKGCONFIG_${dir} "${CMAKE_INSTALL_${dir}}")
  else ()
    set(MQTT_CODEC_PKGCONFIG_${dir} "\${prefix}/${CMAKE_INSTALL_${dir}}")
  endif ()
endforeach ()
configure_file(cmake/mqtt_codec.pc.in "${PROJECT_BINARY_DIR}/mqtt_codec.pc" @ONLY)
install(FILES "${PROJECT_BINARY_DIR}/mqtt_codec.pc" DESTINATION ${MQTT_CODEC_PKGCONFIG_DIR})
