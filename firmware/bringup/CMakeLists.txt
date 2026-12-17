cmake_minimum_required(VERSION 3.13)

# picocart: rev 0.1/0.2 (RP2354B, 2 MB flash). picocart_rev03: rev 0.3 (RP2350B, 16 MB flash, 16 MB PSRAM)
set(PICO_BOARD picocart CACHE STRING "board header in ../boards")
set(PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_LIST_DIR}/../boards)
set(PICO_PLATFORM rp2350-arm-s)

include(pico_sdk_import.cmake)
project(picocart_bringup C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

add_executable(bringup main.c)
target_link_libraries(bringup pico_stdlib hardware_adc)
pico_enable_stdio_usb(bringup 1)
pico_enable_stdio_uart(bringup 0)
pico_add_extra_outputs(bringup)
