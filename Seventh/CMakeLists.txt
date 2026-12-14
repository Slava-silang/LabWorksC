cmake_minimum_required(VERSION 3.16)
project(Seventh C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

include_directories(.)

add_executable(Seventh
        allocator.c
        main.c
        allocator.h)
