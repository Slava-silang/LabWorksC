cmake_minimum_required(VERSION 4.3)
project(Seventh C)

set(CMAKE_C_STANDARD 11)

include_directories(.)

add_executable(Seventh
        allocator.c
        main.c
        allocator.h)
