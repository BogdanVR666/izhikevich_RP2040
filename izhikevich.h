/* ============================================================================
 *  izhikevich.h  —  швидка модель нейрона Іжикевича для RP2040 (Cortex-M0+)
 * ----------------------------------------------------------------------------
 *  Модель:  v' = 0.04 v^2 + 5 v + 140 - u + I
 *           u' = a (b v - u)
 *           if v >= 30 mV:  v <- c,  u <- u + d
 *
 * ========================================================================== */
#ifndef IZHIKEVICH_H
#define IZHIKEVICH_H

#include <stdint.h>
#include <stdbool.h>
#include "hardware/divider.h"   /* SIO 8-тактний апаратний дільник (для fast) */


#ifndef __not_in_flash_func
#define __not_in_flash_func(f) f
#endif


#ifndef __force_inline
#define __force_inline inline
#endif

/* ============================ ВАРІАНТ A: Q16.16 ============================ *
 *  Точний. Множення fixed-point використовує 64-бітний проміжок
 *  (компілюється у короткий __aeabi_lmul). Рекомендований за замовчуванням.
 * ========================================================================== */

typedef int32_t fix16_t;                 /* Q16.16 */
#define Q16                 16
#define F16(x)  ((fix16_t)((x) * 65536.0 + ((x) >= 0 ? 0.5 : -0.5)))

/* Константи спільної частини рівняння */
#define IZ16_C004   F16(0.04)            /* 0.04            = 2621           */
#define IZ16_C140   (140 << Q16)         /* 140.0                            */
#define IZ16_VPEAK  (30  << Q16)         /* поріг спайку 30 mV               */

typedef struct {
    fix16_t v, u;                        /* стан (Q16.16)                    */
    fix16_t a, b, c, d;                  /* параметри нейрона (Q16.16)       */
} izh16_t;

static inline fix16_t iz16_mul(fix16_t x, fix16_t y) {
    /* єдиний 64-бітний множник у моделі: v*v, b*v, a*(...) */
    return (fix16_t)(((int64_t)x * y) >> Q16);
}

/* Ініціалізація стандартними профілями (у mV / a.u.) */
static inline void iz16_init(izh16_t *n, float a, float b, float c, float d) {
    n->a = F16(a); n->b = F16(b); n->c = F16(c); n->d = F16(d);
    n->v = F16(c);                       /* старт з потенціалу спокою c      */
    n->u = iz16_mul(n->b, n->v);         /* u0 = b*v0                        */
}

/* Один крок 1 мс: 2 півкроки Ейлера по v (стабільність за Іжикевичем) +
 * 1 крок по u. Повертає true, якщо стався спайк. I — вхідний струм (Q16.16). */
static __force_inline bool iz16_step(izh16_t *n, fix16_t I) {
    fix16_t v = n->v, u = n->u;

    /* v += 0.5 * (0.04 v^2 + 5 v + 140 - u + I), двічі */
    fix16_t dv = iz16_mul(IZ16_C004, iz16_mul(v, v)) + 5 * v + IZ16_C140 - u + I;
    v += dv >> 1;
    dv = iz16_mul(IZ16_C004, iz16_mul(v, v)) + 5 * v + IZ16_C140 - u + I;
    v += dv >> 1;

    /* u += a (b v - u) */
    u += iz16_mul(n->a, iz16_mul(n->b, v) - u);

    bool spike = (v >= IZ16_VPEAK);
    if (spike) { v = n->c; u += n->d; }  /* скид */

    n->v = v; n->u = u;
    return spike;
}

/* ==================== ВАРІАНТ B: Q8, макс. швидкість ====================== *
 *  Стан у Q8 (крок ~1/256 mV). УСІ множення — 32x32 у 32 біти (MULS, 1 такт).
 *  Член 0.04 v^2 обчислюється через АПАРАТНИЙ ДІЛЬНИК SIO:
 *      0.04 * v^2  у Q8  ==  (V*V) / 6400,  де V = v * 256
 *      (10.24 / 65536 = 1/6400 точно).
 *  Коефіцієнти a,b тримаємо у Q12, щоб не втрачати точність на малих числах.
 *
 *  ЗАСТЕРЕЖЕННЯ: hw_divider_*_inlined НЕ зберігає/відновлює стан дільника.
 *  Виконуйте цей цикл у main-контексті одного ядра (або переконайтесь, що
 *  в тому ж ядрі одночасно не використовуються C-оператори '/' та '%' на int).
 * ========================================================================== */

typedef int32_t fix8_t;                  /* Q8 */
#define Q8   8
#define Q12  12
#define F8(x)   ((fix8_t)((x) * 256.0   + ((x) >= 0 ? 0.5 : -0.5)))
#define F12(x)  ((int32_t)((x) * 4096.0 + ((x) >= 0 ? 0.5 : -0.5)))

#define IZ8_C140     (140 << Q8)         /* 140.0 у Q8 = 35840               */
#define IZ8_VPEAK    (30  << Q8)         /* поріг 30 mV     = 7680           */
#define IZ8_SQUARE_DIV  6400             /* дільник для 0.04 v^2             */

typedef struct {
    fix8_t  v, u;                        /* стан (Q8)                        */
    int32_t a12, b12;                    /* a,b у Q12                        */
    fix8_t  c, d;                        /* c,d у Q8                         */
} izh8_t;

static inline void iz8_init(izh8_t *n, float a, float b, float c, float d) {
    n->a12 = F12(a); n->b12 = F12(b);
    n->c = F8(c);    n->d = F8(d);
    n->v = F8(c);
    n->u = (fix8_t)(((int64_t)n->b12 * n->v) >> Q12);  /* u0 = b*v0 (одноразово) */
}

static __force_inline bool iz8_step(izh8_t *n, fix8_t I) {
    fix8_t v = n->v, u = n->u;

    /* --- два півкроки по v --- */
    for (int s = 0; s < 2; ++s) {
        int32_t t   = v * v;                                   /* MULS, 1 такт  */
        int32_t sq  = hw_divider_s32_quotient_inlined(t, IZ8_SQUARE_DIV); /* SIO */
        int32_t dv  = sq + 5 * v + IZ8_C140 - u + I;
        v += dv >> 1;                                          /* * 0.5         */
    }

    /* --- крок по u:  u += a (b v - u) --- */
    int32_t bv = (int32_t)(((int64_t)n->b12 * v) >> Q12);      /* b*v у Q8      */
    int32_t du = (int32_t)(((int64_t)n->a12 * (bv - u)) >> Q12);
    u += du;
     
    bool spike = (v >= IZ8_VPEAK);
    if (spike) { v = n->c; u += n->d; }

    n->v = v; n->u = u;
    return spike;
}

/* ============================ Стандартні профілі ========================== *
 *  (a, b, c, d) за Іжикевичем, 2003:
 *    Regular Spiking (RS):   0.02, 0.2, -65,  8
 *    Intrinsically Burst(IB):0.02, 0.2, -55,  4
 *    Chattering (CH):        0.02, 0.2, -50,  2
 *    Fast Spiking (FS):      0.10, 0.2, -65,  2
 *    Low-Threshold (LTS):    0.02, 0.25,-65,  2
 * ========================================================================== */
#define IZ_RS  0.02f, 0.2f,  -65.0f, 8.0f
#define IZ_IB  0.02f, 0.2f,  -55.0f, 4.0f
#define IZ_CH  0.02f, 0.2f,  -50.0f, 2.0f
#define IZ_FS  0.10f, 0.2f,  -65.0f, 2.0f
#define IZ_LTS 0.02f, 0.25f, -65.0f, 2.0f

#endif /* IZHIKEVICH_H */