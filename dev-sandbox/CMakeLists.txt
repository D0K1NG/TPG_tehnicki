cmake_minimum_required(VERSION 3.16)

set(PROJECT_NAME sandbox)
set(CMAKE_C_STANDARD 23)

project(${PROJECT_NAME} LANGUAGES C)

add_executable(${PROJECT_NAME}
    Src/main.c
    Src/crc.c
    Src/cobs.c
    Src/frame.c
)

target_include_directories(${PROJECT_NAME} PRIVATE Inc/)
