cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD picocart)
set(PICO_BOARD_HEADER_DIRS "${CMAKE_CURRENT_LIST_DIR}/../boards" CACHE PATH "PicoCart board header directory")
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
if(EXISTS "${ROM_IMAGE}")
    set(ROM_IMAGE_DEP "${ROM_IMAGE}")
endif()
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/rom_image.h
    COMMAND python3 ${CMAKE_CURRENT_LIST_DIR}/mkimage.py ${CMAKE_CURRENT_BINARY_DIR}/rom_image.h ${ROM_IMAGE}
    DEPENDS ${CMAKE_CURRENT_LIST_DIR}/mkimage.py ${ROM_IMAGE_DEP} VERBATIM)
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

add_executable(romemu ../coprocessor.c coprocessor_cart.c algorithm_store.c filesystem.c main.c config.c flashdisk.c icon.c loader.c usb_descriptors.c ${FATFS_DIR}/ff.c ${FATFS_DIR}/ffunicode.c)
option(EXPERIMENTAL_68008_BUS "68008 bus timing and QL RAM contention" OFF)
if(EXPERIMENTAL_68008_BUS)
 target_compile_definitions(romemu PRIVATE QL_68008_BUS=1)
endif()
option(EXPERIMENTAL_AJTAJI_CORE "Experimental flash-resident 68000 core" OFF)
set(AJTAJI_OPTIMIZATION "-Os" CACHE STRING "Compiler optimization for the resident CPU core")
option(EXPERIMENTAL_IO_PUSH "Generic native storage and module-generated PUSH" OFF)
if(EXPERIMENTAL_IO_PUSH)
 target_sources(romemu PRIVATE storage.c)
 target_compile_definitions(romemu PRIVATE CP_IO_PUSH=1)
endif()
option(EXPERIMENTAL_GENERAL_PRESENTER "Generic bounded PUSH presentation" OFF)
if(EXPERIMENTAL_GENERAL_PRESENTER)
 get_filename_component(PRESENTER_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
 target_sources(romemu PRIVATE "${PRESENTER_ROOT}/video/push_presenter.c")
 target_compile_definitions(romemu PRIVATE CP_GENERAL_PRESENTER=1 CP_PUSH_ATTRIBUTES=1)
endif()
option(EXPERIMENTAL_PUSH_ATTRIBUTES "Compiled PUSH attribute streams" OFF)
if(EXPERIMENTAL_PUSH_ATTRIBUTES)
 target_compile_definitions(romemu PRIVATE CP_PUSH_ATTRIBUTES=1)
endif()
if(EXPERIMENTAL_AJTAJI_CORE)
 get_filename_component(QL_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
 target_sources(romemu PRIVATE "${QL_ROOT}/build/ajtaji-core-arm.c")
 target_include_directories(romemu PRIVATE "${QL_ROOT}/build" "${QL_ROOT}/ql/experimental")
 target_compile_definitions(romemu PRIVATE AJ_FIRMWARE_SERVICE=1)
 set_source_files_properties("${QL_ROOT}/build/ajtaji-core-arm.c" PROPERTIES COMPILE_OPTIONS "${AJTAJI_OPTIMIZATION};-fwrapv;-fno-strict-aliasing;-Wno-unused-function")
endif()
add_dependencies(romemu rom_image menu_image icon_files)
target_include_directories(romemu PRIVATE ${CMAKE_CURRENT_LIST_DIR}/.. ${CMAKE_CURRENT_LIST_DIR} ${CMAKE_CURRENT_BINARY_DIR} ${FATFS_DIR} ${CMAKE_CURRENT_LIST_DIR}/../../include)
# White LED (D4) brightness. Rev 0.1 boards have R15 = 100 R, far too bright: dim to 3%.
# Boards with R15 = 3k3 (the current design) want 100: -DLED2_PERCENT=100
set(LED2_PERCENT 3 CACHE STRING "white LED PWM duty, percent")
target_compile_definitions(romemu PRIVATE
    CP_DEVICE_TARGET=1
    PICO_STDIO_USB_ENABLE_RESET_VIA_VENDOR_INTERFACE=1
    PICO_STDIO_USB_RESET_INTERFACE_SUPPORT_MS_OS_20_DESCRIPTOR=0
    PICO_STDIO_USB_ENABLE_RESET_VIA_BAUD_RATE=1
    LED2_PERCENT=${LED2_PERCENT}
    PICOCART_VERSION="${PICOCART_VERSION}")
target_link_libraries(romemu m pico_stdlib pico_multicore pico_unique_id hardware_adc hardware_flash hardware_pwm
    tinyusb_device tinyusb_board)
pico_enable_stdio_usb(romemu 1)
pico_enable_stdio_uart(romemu 0)
pico_set_program_name(romemu "2068 PicoCart")
pico_set_program_version(romemu "${PICOCART_VERSION}")
pico_set_program_url(romemu "https://github.com/timex-sinclair-projects/2068PicoCart")
pico_add_extra_outputs(romemu)
