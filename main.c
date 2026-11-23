#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/pio.h"
#include "ws2812.pio.h"
#include "izhikevich.h"

#define WS2812_PIN 16
#define WS2812_FREQ 800000

#define I_CURRENT   3.801f


static inline void put_pixel(PIO pio, uint sm, uint32_t pixel_grb) {
    pio_sm_put_blocking(pio, sm, pixel_grb << 8u);
}


static inline uint32_t urgb_u32(uint8_t r, uint8_t g, uint8_t b) {
    return ((uint32_t)(r) << 8) |
           ((uint32_t)(g) << 16) |
           ((uint32_t)(b));
}


static uint8_t voltage_to_brightness(fix16_t v)
{
    const fix16_t V_MIN = F16(-80.0f);
    const fix16_t V_MAX = F16(30.0f);

    if (v <= V_MIN)
        return 0;

    if (v >= V_MAX)
        return 255;

    return (uint8_t)(
        ((int64_t)(v - V_MIN) * 255) /
        (V_MAX - V_MIN)
    );
}



int main(void) {
    static fix16_t I16 = F16(I_CURRENT);

    static izh16_t neuron;

    iz16_init(&neuron, REGULAR_SPIKING);

    PIO pio = pio0;
    uint sm = 0;
    uint offset;

    bool success = pio_claim_free_sm_and_add_program_for_gpio_range(
        &ws2812_program,
        &pio,
        &sm,
        &offset,
        WS2812_PIN,
        1,
        true
    );

    hard_assert(success);

    ws2812_program_init(
        pio,
        sm,
        offset,
        WS2812_PIN,
        WS2812_FREQ,
        false       // RGB, not RGBW
    );

    // Start with LED off.
    put_pixel(pio, sm, urgb_u32(0, 0, 0));

    uint64_t next_tick = time_us_64();

    while (true) {
        bool spike = iz16_step(&neuron, I16);

        uint8_t v = neuron.v > 0 ? (uint8_t)(neuron.v >> 16) : 0;

        put_pixel(pio, sm, urgb_u32(0, v, 0));

        next_tick += 1000;
        sleep_until(next_tick);
    }
}
