# Generated Cmake Pico project file
#
# The example program for lib_pico_zmodem: ZMODEM transfers over USB to and
# from a SPIFFS volume in onboard flash, debug output on UART0. Open this
# folder in VS Code with the Raspberry Pi Pico extension.
#
# The library itself is in lib_pico_zmodem/. The example also needs two of
# its companion libraries, cloned next to this repository:
#
#   ../Pico-spiffs            (or ../SPIFFS_REVIEW_10_NOV)   pico_spiffs
#   ../lib_pico_dma_printf                                   pico_dma_printf
#
# or give their paths: -DPICO_SPIFFS_PATH=... -DPICO_DMA_PRINTF_PATH=...

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico2 CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(pico_zmodem_example C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Finds a companion repository next to this one: the first of the folder
# names given that holds <library_folder>/CMakeLists.txt. The path can also
# be set with -D<path_variable>=... .

function(find_sibling_repository path_variable library_folder)

    if (NOT ${path_variable})
        foreach(name ${ARGN})
            set(candidate "${CMAKE_CURRENT_LIST_DIR}/../${name}")
            if (EXISTS "${candidate}/${library_folder}/CMakeLists.txt")
                get_filename_component(candidate "${candidate}" ABSOLUTE)
                set(${path_variable} "${candidate}" CACHE PATH "Repository holding ${library_folder}" FORCE)
                break()
            endif()
        endforeach()
    endif()

    if (NOT EXISTS "${${path_variable}}/${library_folder}/CMakeLists.txt")
        string(REPLACE ";" " or " names "${ARGN}")
        message(FATAL_ERROR "${library_folder} not found: clone ${names} next to this repository, "
                            "or set -D${path_variable}=/path/to/it")
    endif()

    message(STATUS "${library_folder}: ${${path_variable}}")

endfunction()

find_sibling_repository(PICO_SPIFFS_PATH pico_spiffs Pico-spiffs SPIFFS_REVIEW_10_NOV)
find_sibling_repository(PICO_DMA_PRINTF_PATH lib_pico_dma_printf lib_pico_dma_printf)

set(PICO_SPIFFS_FLASH ONBOARD CACHE STRING "ONBOARD or EXTERNAL")

add_subdirectory(${PICO_SPIFFS_PATH}/pico_spiffs pico_spiffs)
add_subdirectory(${PICO_DMA_PRINTF_PATH}/lib_pico_dma_printf lib_pico_dma_printf)
add_subdirectory(lib_pico_zmodem)

# Add executable. Default name is the project name, version 0.1

add_executable(pico_zmodem_example example/main.c)

pico_set_program_name(pico_zmodem_example "pico_zmodem_example")
pico_set_program_version(pico_zmodem_example "0.1")

# ZMODEM over USB; UART0 carries dma_printf, outside stdio
pico_enable_stdio_usb(pico_zmodem_example 1)
pico_enable_stdio_uart(pico_zmodem_example 0)

target_link_libraries(pico_zmodem_example
        pico_stdlib
        lib_pico_zmodem
        pico_spiffs
        pico_dma_printf
        )

target_compile_options(pico_zmodem_example PRIVATE -Wall -Wextra)

target_link_options(pico_zmodem_example PRIVATE -Wl,--print-memory-usage)

pico_add_extra_outputs(pico_zmodem_example)
