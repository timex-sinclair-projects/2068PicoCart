cmake_minimum_required(VERSION 3.13)

# picocart: rev 0.1/0.2 (RP2354B, 2 MB flash). picocart_rev03: rev 0.3 (RP2350B, 16 MB flash, 16 MB PSRAM)
set(PICO_BOARD picocart CACHE STRING "board header in ../boards")
set(PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_LIST_DIR}/../boards)
set(PICO_PLATFORM rp2350-arm-s)

include(pico_sdk_import.cmake)
project(picocart_romemu C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

# A cart built into the firmware, served when the drive has none: ROM_IMAGE=path.dck or path.bin[@ADDR].
# Empty (the default, and what releases use) builds in no cart: the cart stays off the bus until one is copied on.
set(ROM_IMAGE "" CACHE STRING "dock image built into the firmware; empty for none")
# The version stamped into the UF2 (picotool info) and printed on the status line. Releases set it from the tag.
set(PICOCART_VERSION "dev" CACHE STRING "firmware version")
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/rom_image.h
    COMMAND python3 ${CMAKE_CURRENT_LIST_DIR}/mkimage.py ${CMAKE_CURRENT_BINARY_DIR}/rom_image.h ${ROM_IMAGE}
    DEPENDS ${CMAKE_CURRENT_LIST_DIR}/mkimage.py VERBATIM)
add_custom_target(rom_image DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/rom_image.h)

# The cart menu (Z80). Reassembled when sjasmplus is installed, else menu/menu.bin is used.
find_program(SJASMPLUS sjasmplus)
if (SJASMPLUS)
    add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/menu.bin
        COMMAND ${SJASMPLUS} --nologo --raw=${CMAKE_CURRENT_BINARY_DIR}/menu.bin ${CMAKE_CURRENT_LIST_DIR}/menu/menu.asm
        DEPENDS ${CMAKE_CURRENT_LIST_DIR}/menu/menu.asm VERBATIM)
    set(MENU_BIN ${CMAKE_CURRENT_BINARY_DIR}/menu.bin)
else()
    set(MENU_BIN ${CMAKE_CURRENT_LIST_DIR}/menu/menu.bin)
endif()
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/menu_image.h
    COMMAND python3 ${CMAKE_CURRENT_LIST_DIR}/bin2h.py ${MENU_BIN} menu_bin ${CMAKE_CURRENT_BINARY_DIR}/menu_image.h
    DEPENDS ${MENU_BIN} ${CMAKE_CURRENT_LIST_DIR}/bin2h.py VERBATIM)
add_custom_target(menu_image DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/menu_image.h)

# The drive's Mac Finder icon (icon.c): icon/VolumeIcon.icns and the custom-icon flag file.
foreach(part icns:volume_icns:VolumeIcon.icns appledouble:appledouble_root:appledouble_root.bin)
    string(REPLACE ":" ";" part ${part})
    list(GET part 0 hname)
    list(GET part 1 cname)
    list(GET part 2 src)
    add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/icon_${hname}.h
        COMMAND python3 ${CMAKE_CURRENT_LIST_DIR}/bin2h.py ${CMAKE_CURRENT_LIST_DIR}/icon/${src} ${cname} ${CMAKE_CURRENT_BINARY_DIR}/icon_${hname}.h
        DEPENDS ${CMAKE_CURRENT_LIST_DIR}/icon/${src} ${CMAKE_CURRENT_LIST_DIR}/bin2h.py VERBATIM)
    list(APPEND ICON_HEADERS ${CMAKE_CURRENT_BINARY_DIR}/icon_${hname}.h)
endforeach()
add_custom_target(icon_files DEPENDS ${ICON_HEADERS})

# FatFs (read side of the cart drive) as bundled with TinyUSB
set(FATFS_DIR ${PICO_SDK_PATH}/lib/tinyusb/lib/fatfs/source)

add_executable(romemu main.c config.c flashdisk.c icon.c loader.c psram.c usb_descriptors.c ${FATFS_DIR}/ff.c ${FATFS_DIR}/ffunicode.c)
add_dependencies(romemu rom_image menu_image icon_files)
target_include_directories(romemu PRIVATE ${CMAKE_CURRENT_LIST_DIR} ${CMAKE_CURRENT_BINARY_DIR} ${FATFS_DIR})
# White LED (D4) brightness. Rev 0.1 boards have R15 = 100 R, far too bright: dim to 3%.
# Boards with R15 = 3k3 (the current design) want 100: -DLED2_PERCENT=100
set(LED2_PERCENT 3 CACHE STRING "white LED PWM duty, percent")
# Diagnostics, off in releases:
#   BUS_HOLD_MS: keep the bus buffer off for this long after each 2068 power-up. The cart still
#                watches the bus, but can't drive it.
#   BUS_TRACE=1: record the first dock cycles after each power-up and print them over USB serial
#                3 s later (firmware/tools/telemetry.py logs them).
set(BUS_HOLD_MS 0 CACHE STRING "ms to keep the bus off after each 2068 power-up (diagnostic)")
set(BUS_TRACE 0 CACHE STRING "1 to record and print the first dock cycles after power-up (diagnostic)")
target_compile_definitions(romemu PRIVATE
    BUS_HOLD_MS=${BUS_HOLD_MS}
    BUS_TRACE=${BUS_TRACE}
    PICO_STDIO_USB_ENABLE_RESET_VIA_VENDOR_INTERFACE=1
    PICO_STDIO_USB_RESET_INTERFACE_SUPPORT_MS_OS_20_DESCRIPTOR=0
    PICO_STDIO_USB_ENABLE_RESET_VIA_BAUD_RATE=1
    LED2_PERCENT=${LED2_PERCENT}
    PICOCART_VERSION="${PICOCART_VERSION}")
target_link_libraries(romemu pico_stdlib pico_multicore pico_unique_id hardware_adc hardware_flash hardware_pwm
    tinyusb_device tinyusb_board)
pico_enable_stdio_usb(romemu 1)
pico_enable_stdio_uart(romemu 0)
pico_set_program_name(romemu "2068 PicoCart")
pico_set_program_version(romemu "${PICOCART_VERSION}")
pico_set_program_url(romemu "https://github.com/timex-sinclair-projects/2068PicoCart")
pico_add_extra_outputs(romemu)
