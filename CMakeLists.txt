cmake_minimum_required(VERSION 3.16)
project(JaenPL LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

add_executable(driver
    driver.c
    lexer/lexer.c
)

target_include_directories(driver PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/lexer
)

target_compile_options(driver PRIVATE -Wall -Wextra -g -fsanitize=address,undefined)
target_link_options(driver PRIVATE -fsanitize=address,undefined)
