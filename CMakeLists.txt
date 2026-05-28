cmake_minimum_required(VERSION 3.13)
include(pico_sdk_import.cmake)

project(globe C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable(globe
    globe.c
    ssd1306.c
)

target_link_libraries(globe
    pico_stdlib
    hardware_i2c
)

# Enable USB serial for printf, disable UART
pico_enable_stdio_usb(globe 1)
pico_enable_stdio_uart(globe 0)

pico_add_extra_outputs(globe)
