cmake_minimum_required(VERSION 3.13)

if(NOT DEFINED PICO_SDK_PATH)
    set(PICO_SDK_PATH "$ENV{PICO_SDK_PATH}")
endif()
if(NOT EXISTS "${PICO_SDK_PATH}/pico_sdk_init.cmake")
    message(FATAL_ERROR "Set PICO_SDK_PATH to a Raspberry Pi Pico SDK checkout.")
endif()
get_filename_component(PICO_SDK_PATH "${PICO_SDK_PATH}" ABSOLUTE)
set(PICO_BOARD pico CACHE STRING "Pico SDK board")
if(NOT PICO_BOARD STREQUAL "pico")
    message(FATAL_ERROR "This firmware targets the RP2040 Raspberry Pi Pico (PICO_BOARD=pico).")
endif()
# Reserve the last 8 KiB of the 2 MiB flash for the configuration store
# (firmware/config_store.h); the linker will not place the image there.
set(PICO_FLASH_SIZE_BYTES "(2 * 1024 * 1024) - 8192")
include("${PICO_SDK_PATH}/pico_sdk_init.cmake")
project(nunchuk_pico C CXX ASM)
pico_sdk_init()

set(NUNCHUK_I2C_HZ 100000 CACHE STRING "I2C bus speed in Hz")
set(NUNCHUK_POLL_MS 5 CACHE STRING "Minimum interval between request starts in ms")
if(NOT NUNCHUK_I2C_HZ MATCHES "^(100000|400000)$")
    message(FATAL_ERROR "NUNCHUK_I2C_HZ must be 100000 or 400000.")
endif()
if(NOT NUNCHUK_POLL_MS MATCHES "^[1-9][0-9]*$" OR NUNCHUK_POLL_MS GREATER 4294967)
    message(FATAL_ERROR "NUNCHUK_POLL_MS must be an integer from 1 through 4294967.")
endif()
if(NOT TARGET pico_stdio_usb)
    message(FATAL_ERROR "USB CDC requires TinyUSB. Initialize the Pico SDK submodules.")
endif()

add_executable(nunchuk_pico firmware/main.c firmware/nunchuk.c)
target_compile_features(nunchuk_pico PRIVATE c_std_11)
target_compile_definitions(nunchuk_pico PRIVATE
    NUNCHUK_I2C_HZ=${NUNCHUK_I2C_HZ}
    NUNCHUK_POLL_US=${NUNCHUK_POLL_MS}000u
    PICO_STDIO_USB_STDOUT_TIMEOUT_US=0
    CFG_TUD_CDC_TX_BUFSIZE=512
)
target_link_libraries(nunchuk_pico PRIVATE pico_stdlib hardware_i2c)
pico_enable_stdio_usb(nunchuk_pico 1)
pico_enable_stdio_uart(nunchuk_pico 0)
pico_set_program_name(nunchuk_pico "Nunchuk Pico ${NUNCHUK_I2C_HZ} Hz / ${NUNCHUK_POLL_MS} ms")
pico_set_program_description(nunchuk_pico "Wii Nunchuk input and I2C diagnostics via USB CDC")
pico_add_extra_outputs(nunchuk_pico)

add_executable(sparrows_v3_gamepad firmware/gamepad_main.c firmware/gamepad_logic.c
    firmware/nunchuk.c firmware/usb_descriptors.c firmware/config.c
    firmware/config_store.c firmware/config_proto.c firmware/xinput_report.c firmware/xinput_usb.c)
target_compile_features(sparrows_v3_gamepad PRIVATE c_std_11)
target_include_directories(sparrows_v3_gamepad PRIVATE firmware)
target_link_libraries(sparrows_v3_gamepad PRIVATE pico_stdlib hardware_i2c hardware_pio hardware_clocks pico_flash tinyusb_device tinyusb_board)
target_compile_definitions(sparrows_v3_gamepad PRIVATE PICO_FLASH_ASSUME_CORE1_SAFE=1
    PICO_STACK_SIZE=0x2000)
set(SPARROW_LED_COUNT 1 CACHE STRING "WS2812 LEDs on GP10 driven with the profile colour")
target_compile_definitions(sparrows_v3_gamepad PRIVATE SPARROW_LED_COUNT=${SPARROW_LED_COUNT})
pico_generate_pio_header(sparrows_v3_gamepad ${CMAKE_CURRENT_LIST_DIR}/firmware/ws2812.pio)
pico_enable_stdio_usb(sparrows_v3_gamepad 0)
pico_enable_stdio_uart(sparrows_v3_gamepad 0)
pico_add_extra_outputs(sparrows_v3_gamepad)
