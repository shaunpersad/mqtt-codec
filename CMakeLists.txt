cmake_minimum_required(VERSION 3.15)
project(mqtt_codec C)

set(CMAKE_C_STANDARD 99)

add_library(mqtt_codec SHARED library.c library.h)