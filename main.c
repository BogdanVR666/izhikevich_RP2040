/* ============================================================================
 *  main.c  —  бенчмарк моделі Іжикевича на RP2040
 * ========================================================================== */
#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/clocks.h"  // set_sys_clock_khz
#include "hardware/vreg.h"  // vreg_set_voltage
#include "pico/multicore.h"
#include "izhikevich.h"

#define NEURO_COUNT 1000
#define STEPS_COUNT 1000

/* Постійний вхідний струм I = 10 (a.u.) у масштабах кожного варіанта.
 * Винесено у файлову область, щоб бачив і робітник на core1. */

#define I_CURRENT   10.0f

static const fix16_t I16 = F16(I_CURRENT);
static const fix8_t  I8  = F8 (I_CURRENT);

static izh16_t pop16[NEURO_COUNT];
static izh8_t  pop8 [NEURO_COUNT];

#define MC_SPLIT   (NEURO_COUNT / 2)   /* core0: [0,MC_SPLIT)  core1: [MC_SPLIT,N) */

/* Робітник на core1: рахує верхню половину популяції pop8.
 * Кожне ядро Cortex-M0+ має ВЛАСНИЙ апаратний дільник SIO, тому одночасне
 * використання hw_divider на обох ядрах безпечне (datasheet 2.3.1).
 * Половини популяції не перетинаються за індексами -> гонок за станом нейронів
 * немає; через FIFO передаються лише сигнал "старт" і підсумок спайків. */

static void core1_worker(void) {
    while (true) {
        multicore_fifo_pop_blocking();             /* очікуємо сигнал "старт"     */
        uint32_t s = 0;
        for (int step = 0; step < STEPS_COUNT; ++step)
            for (int i = MC_SPLIT; i < NEURO_COUNT; ++i)
                s += iz8_step(&pop8[i], I8);
        multicore_fifo_push_blocking(s);
    }
}


int main(void) {
    vreg_set_voltage(VREG_VOLTAGE_1_15);
    sleep_ms(10);
    set_sys_clock_khz(250000, true);

    stdio_init_all();
    
    sleep_ms(2000);
    
    uint32_t f = clock_get_hz(clk_sys);
    
    printf("clk_sys = %lu Hz\n", f);

    /* Ініціалізація популяцій профілем Regular Spiking */
    for (int i = 0; i < NEURO_COUNT; ++i) {
        iz16_init(&pop16[i], IZ_RS);
        iz8_init (&pop8 [i], IZ_RS);
    }

    volatile uint32_t spikes16 = 0, spikes8 = 0;

    /* ---------- бенчмарк Q16.16 (одне ядро) ---------- */
    uint64_t t0 = time_us_64();
    for (int step = 0; step < STEPS_COUNT; ++step)
        for (int i = 0; i < NEURO_COUNT; ++i)
            spikes16 += iz16_step(&pop16[i], I16);
    uint64_t t1 = time_us_64();

    /* ---------- бенчмарк Q8 + HW-дільник (одне ядро) ---------- */
    uint64_t t2 = time_us_64();
    for (int step = 0; step < STEPS_COUNT; ++step)
        for (int i = 0; i < NEURO_COUNT; ++i)
            spikes8 += iz8_step(&pop8[i], I8);
    uint64_t t3 = time_us_64();

    /* ---------- бенчмарк Q8 на ДВОХ ядрах ---------- */
    /* Переініціалізуємо pop8, щоб стартувати з тих самих умов, що й одноядерний
     * прогін: тоді сумарна кількість спайків має ТОЧНО збігтися (перехресна
     * перевірка коректності), а різниця в часі покаже реальне прискорення. */
    for (int i = 0; i < NEURO_COUNT; ++i)
        iz8_init(&pop8[i], IZ_RS);

    multicore_launch_core1(core1_worker);

    uint64_t t4 = time_us_64();
    multicore_fifo_push_blocking(1);               /* старт core1 (верхня половина) */
    uint32_t s0 = 0;                               /* core0 рахує нижню половину    */
    for (int step = 0; step < STEPS_COUNT; ++step)
        for (int i = 0; i < MC_SPLIT; ++i)
            s0 += iz8_step(&pop8[i], I8);
    uint32_t s1 = multicore_fifo_pop_blocking();   /* дочекатись core1 + його спайки */
    uint64_t t5 = time_us_64();

    uint32_t spikes8_mc = s0 + s1;
    double   us8mc      = (double)(t5 - t4);

    double us16 = (double)(t1 - t0);
    double us8  = (double)(t3 - t2);
    double updates = (double)NEURO_COUNT * STEPS_COUNT;
    double mhz = f / 1e6;

    /* cyc/upd = такти на оновлення = us_total * МГц / updates
     * (elapsed_seconds * f_Hz / updates, згорнуто через mhz = f/1e6). */
    printf("\n--- Izhikevich benchmark (%d neurons x %d steps) ---\n",
           NEURO_COUNT, STEPS_COUNT);
    printf("Q16.16    : %.0f us | %.1f ns/upd | %.1f cyc/upd | spikes=%lu\n",
           us16, us16 * 1000.0 / updates, us16 * mhz / updates, (unsigned long)spikes16);
    printf("Q8+HWdiv  : %.0f us | %.1f ns/upd | %.1f cyc/upd | spikes=%lu\n",
           us8,  us8  * 1000.0 / updates, us8  * mhz / updates, (unsigned long)spikes8);
    printf("Q8 x2cores: %.0f us | %.1f ns/upd | %.1f cyc/upd | spikes=%lu\n",
           us8mc, us8mc * 1000.0 / updates, us8mc * mhz / updates,
           (unsigned long)spikes8_mc);

    printf("speedup   : Q16.16->Q8 x%.2f", us16 / us8);
    printf(" | Q8->x2cores x%.2f | Q16.16->x2cores x%.2f",
           us8 / us8mc, us16 / us8mc);
    printf("\n");
    printf("dual-core spike check: %s (1-core=%lu, 2-core=%lu)\n",
           (spikes8_mc == spikes8) ? "OK" : "MISMATCH", (unsigned long)spikes8, (unsigned long)spikes8_mc);

    /* Скільки нейронів можна оновлювати в реальному часі при dt=1 мс */
    printf("\nreal-time capacity @ dt=1ms:\n");
    printf("  Q16.16   (1 core) : ~%.0f neurons\n", 1000.0 / (us16 / updates));
    printf("  Q8+HWdiv (1 core) : ~%.0f neurons\n", 1000.0 / (us8  / updates));
    printf("  Q8+HWdiv (2 cores): ~%.0f neurons\n", 1000.0 / (us8mc / updates));

    while (true) {
        tight_loop_contents();
    }
}