cmake_minimum_required(VERSION 3.16)
project(JaenPL LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

set(FUENTES
    driver.c
    errores/errores.c
    lexer/lexer.c
    parser/ast.c
    parser/parser.c
    modulos/modulos.c
    semantico/tipos.c
    semantico/semantico.c
    generador/generador.c
)

# driver: para los tests, con sanitizers
# gjaen: el que se instala
add_executable(driver ${FUENTES})
add_executable(gjaen ${FUENTES})

foreach(programa driver gjaen)
    target_include_directories(${programa} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/lexer
        ${CMAKE_CURRENT_SOURCE_DIR}/parser
    )
    target_compile_options(${programa} PRIVATE -Wall -Wextra -g)
endforeach()

target_compile_options(gjaen PRIVATE -O2)
target_compile_options(driver PRIVATE -fsanitize=address,undefined)
target_link_options(driver PRIVATE -fsanitize=address,undefined)
