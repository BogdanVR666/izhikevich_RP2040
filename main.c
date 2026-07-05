/* ============================================================================
 *  main.c  —  бенчмарк моделі Іжикевича на RP2040
 *  Порівнює Q16.16 (точний) і Q8+HW-дільник (макс. швидкість),
 *  вимірює такти на оновлення одного нейрона.
 * ========================================================================== */
#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "izhikevich.h"

#define N_NEURONS   1000     /* розмір популяції для тесту */
#define N_STEPS     1000     /* кроків симуляції (по 1 мс)  */

static izh16_t pop16[N_NEURONS];
static izh8_t  pop8 [N_NEURONS];

int main(void) {
    set_sys_clock_khz(250000, true);
    stdio_init_all();
    
    sleep_ms(2000);

    uint32_t f = clock_get_hz(clk_sys);

    printf("clk_sys = %lu MHz\n", f / 1000000);

    /* Ініціалізація популяцій профілем Regular Spiking */
    for (int i = 0; i < N_NEURONS; ++i) {
        iz16_init(&pop16[i], IZ_RS);
        iz8_init (&pop8 [i], IZ_RS);
    }

    /* Постійний вхідний струм I = 10 (a.u.) у відповідних масштабах */
    const fix16_t I16 = F16(10.0);
    const fix8_t  I8  = F8 (10.0);

    volatile uint32_t spikes16 = 0, spikes8 = 0;

    /* ---------- бенчмарк Q16.16 ---------- */
    uint64_t t0 = time_us_64();
    
    for (int step = 0; step < N_STEPS; ++step)
        for (int i = 0; i < N_NEURONS; ++i)
            spikes16 += iz16_step(&pop16[i], I16);
    
    uint64_t t1 = time_us_64();

    /* ---------- бенчмарк Q8 + HW-дільник ---------- */
    uint64_t t2 = time_us_64();
    
    for (int step = 0; step < N_STEPS; ++step)
        for (int i = 0; i < N_NEURONS; ++i)
            spikes8 += iz8_step(&pop8[i], I8);
    
    uint64_t t3 = time_us_64();

    double us16 = (double)(t1 - t0);
    double us8  = (double)(t3 - t2);
    double updates = (double)N_NEURONS * N_STEPS;
    double mhz = f / 1e6;

    printf("\nIzhikevich benchmark (%d neurons x %d steps)\n", N_NEURONS, N_STEPS);
    printf("Q16.16 : %.0f us total | %.1f ns/upd | %.1f cycles/upd | spikes=%lu\n", us16, us16 * 1000.0 / updates, us16 * 1000.0 / updates * mhz, spikes16);
    printf("Q8+HWdiv: %.0f us total | %.1f ns/upd | %.1f cycles/upd | spikes=%lu\n", us8,  us8  * 1000.0 / updates, us8  * 1000.0 / updates * mhz, spikes8);
    printf("speedup : x%.2f\n", us16 / us8);

    /* Скільки нейронів можна оновлювати в реальному часі при dt=1 мс на 1 ядрі */
    printf("\nreal-time capacity @ dt=1ms, 1 core:\n");
    printf("  Q16.16  : ~%.0f neurons\n", 1000.0 / (us16 / updates));
    printf("  Q8+HWdiv: ~%.0f neurons\n", 1000.0 / (us8  / updates));
    printf("  (x2 з двома ядрами Cortex-M0+)\n");

    while (true) {
        tight_loop_contents();
    }
}
