cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project(izhikevich_rp2040 C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable(izhikevich main.c)
option(IZ8_BATCH "Use the RP2040 Q8 batch kernel for the benchmark" OFF)
if(IZ8_BATCH)
    if(NOT PICO_RP2040)
        message(FATAL_ERROR "IZ8_BATCH requires the RP2040 SIO divider")
    endif()
    target_sources(izhikevich PRIVATE q8_batch.S)
    target_compile_definitions(izhikevich PRIVATE IZ8_BATCH=1)
endif()

pico_generate_pio_header(
    izhikevich
    ${CMAKE_CURRENT_LIST_DIR}/ws2812.pio
)

target_link_libraries(izhikevich
    pico_stdlib
    hardware_pio
    hardware_divider
    pico_multicore
    pico_int64_ops
    hardware_vreg
)

pico_set_binary_type(izhikevich copy_to_ram)

# Оптимізації швидкодії:
#  -O3           агресивна оптимізація / інлайнінг
#  -ffast-math   впливає лише на compile-time float у макросах F16/F8; гарячий
#                цикл цілочисельний, pico_float навмисно НЕ лінкуємо

target_compile_options(izhikevich PRIVATE
    -O3
    -ffast-math
)

pico_enable_stdio_usb(izhikevich 1)
pico_enable_stdio_uart(izhikevich 0)

pico_add_extra_outputs(izhikevich)   # .uf2, .hex, .bin, .map
