cmake_minimum_required(VERSION 4.3)
project(Fifth C)

set(CMAKE_C_STANDARD 11)

include_directories(.)

add_executable(Fifth
        main.c
        structures.c)
