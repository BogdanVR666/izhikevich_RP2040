cmake_minimum_required(VERSION 3.13)

# Вкажіть шлях до pico-sdk через змінну оточення PICO_SDK_PATH
include(pico_sdk_import.cmake)

project(izhikevich_rp2040 C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable(izhikevich main.c)

target_link_libraries(izhikevich
    pico_stdlib
    hardware_divider     # 8-тактний апаратний дільник SIO (Q8-варіант)
    pico_multicore       # запуск другого ядра Cortex-M0+ (SDK 4.2.6)
    pico_int64_ops       # швидке 64-бітне множення __aeabi_lmul (SDK 4.5.13)
    hardware_vreg        # напруга ядра для оверклоку (SDK 4.1.30)
)

# Максимальна швидкодія: копіюємо всю програму в SRAM і виконуємо без XIP-флешу,
# що усуває промахи кеша XIP на гарячому циклі — SDK 6.4 "Binary Type configuration"
pico_set_binary_type(izhikevich copy_to_ram)

# Оптимізації швидкодії:
#  -O3           агресивна оптимізація / інлайнінг
#  -ffast-math   впливає лише на compile-time float у макросах F16/F8; гарячий
#                цикл цілочисельний, pico_float навмисно НЕ лінкуємо
target_compile_options(izhikevich PRIVATE -O3 -ffast-math)

# Вивід через USB-serial (зручно бачити результати бенчмарку)
pico_enable_stdio_usb(izhikevich 1)
pico_enable_stdio_uart(izhikevich 0)

pico_add_extra_outputs(izhikevich)   # .uf2, .hex, .bin, .map