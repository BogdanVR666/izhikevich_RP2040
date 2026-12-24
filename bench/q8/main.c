/* Single-core, stock-clock, RAM-only RP2040 test. */
#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/stdio_usb.h"
#include "hardware/clocks.h"
#include "hardware/structs/systick.h"
#include "hardware/sync.h"
#include "q8_batch.h"

enum { COUNT = 1000, STEPS = 1000, MASK24 = 0xffffff };
static const fix8_t I8 = F8(3.801f);
static izh8_t old[COUNT], opt[COUNT];

__attribute__((noinline,noclone))
static uint32_t ref_batch(izh8_t *p, uint32_t n, fix8_t I) {
    uint32_t spikes = 0;
    for (uint32_t j = 0; j < n; ++j) spikes += iz8_step(&p[j], I);
    return spikes;
}

static void init(izh8_t *p, int profile) {
    switch (profile) {
        case 0: iz8_init(p, REGULAR_SPIKING); break;
        case 1: iz8_init(p, INTRINSICALLY_BURST); break;
        case 2: iz8_init(p, CHATTERING); break;
        case 3: iz8_init(p, FAST_SPIKING); break;
        default: iz8_init(p, LOW_THRESHOLD); break;
    }
}

static bool same(const izh8_t *a, const izh8_t *b) {
    return a->v == b->v && a->u == b->u && a->a12 == b->a12 &&
           a->b12 == b->b12 && a->c == b->c && a->d == b->d;
}

static bool validate(void) {
    const unsigned expect[] = {7,7,14,1,25};
    for (int j=0; j<5; ++j) {
        init(old,j);
        opt[0]=old[0];
        unsigned count=0;
        for (int t=0; t<STEPS; ++t) {
            uint32_t irq=save_and_disable_interrupts();
            unsigned a=ref_batch(old,1,I8);
            unsigned b=iz8_batch_m0(opt,1,I8);
            restore_interrupts(irq);
            if(a!=b || !same(old,opt)) {
                printf("FAIL profile=%d step=%d\n",j,t+1);
                return false;
            }
            count+=a;
        }
        if (count!=expect[j]) {
            printf("FAIL profile=%d spikes=%u\n",j,count);
            return false;
        }
    }
    /* ce04e1c2, RS at I=10. Compare all states and event times. */
    init(old,0);
    opt[0]=old[0];
    unsigned total=0;
    for (unsigned t=1;t<=100000;++t) {
        uint32_t irq=save_and_disable_interrupts();
        unsigned a=ref_batch(old,1,2560);
        unsigned b=iz8_batch_m0(opt,1,2560);
        restore_interrupts(irq);
        total+=a;
        if(a!=b || !same(old,opt) ||
           (t==128 && (!b || opt[0].u!=1685 || opt[0].v!=-16640)) ||
           (t==177 && b) || (t==190 && !b)) {
            printf("FAIL I=10 step=%u\n",t);
            return false;
        }
    }
    if (total!=2009 || opt[0].v!=-19043 || opt[0].u!=-254) {
        puts("FAIL I=10 final"); return false;
    }
    puts("PASS I=10 x 100000, u[128]=1685, spike[177]=0 spike[190]=1, 2009 spikes");
    return true;
}

typedef uint32_t (*batch_fn)(izh8_t*,uint32_t,fix8_t);
struct score {uint64_t ticks; uint32_t spikes;};
__attribute__((noinline,noclone))
static struct score measure(batch_fn fn, izh8_t *p, fix8_t I) {
    struct score s={0,0};
    for(unsigned j=0;j<COUNT;++j) init(&p[j],0);
    for(unsigned t=0;t<STEPS;++t) {
        /* Only the current sweep is masked. USB runs between sweeps. */
        uint32_t irq=save_and_disable_interrupts();
        uint32_t t0=systick_hw->cvr;
        uint32_t hits=fn(p,COUNT,I);
        uint32_t t1=systick_hw->cvr;
        restore_interrupts(irq);
        s.ticks+=(t0-t1)&MASK24;
        s.spikes+=hits;
    }
    return s;
}

static void report(const char *label,struct score s) {
    unsigned scaled=(unsigned)(s.ticks*100/(COUNT*STEPS));
    printf("%s %u.%02u cyc/upd, spikes=%u  %s\n",label,scaled/100,scaled%100,
           (unsigned)s.spikes,s.ticks && s.ticks<=80ull*COUNT*STEPS ? "<=80" : ">80 or invalid");
}

int main(void) {
    stdio_init_all();
    systick_hw->csr=0;
    systick_hw->rvr=MASK24;
    systick_hw->cvr=0;
    systick_hw->csr=5u; /* processor clock, enabled, no exception */
    while (true) {
        while (!stdio_usb_connected()) sleep_ms(100);
        sleep_ms(400);
        printf("\nRP2040 Q8 ABBA, one core, %lu Hz, %d x %d\n",
               (unsigned long)clock_get_hz(clk_sys),COUNT,STEPS);
        if (!validate()) break;
        printf("PASS 5000 per-step comparisons on 5 profiles\n");
        for (int which=0;which<2;++which) {
            fix8_t I=which ? 2560 : I8;
            unsigned expected=which ? 21000u : 7000u;
            int end_v=which ? -18478 : -18342;
            int end_u=which ? -738 : -2376;
            printf("RS I=%d raw, correct C vs ASM\n",(int)I);
            for (unsigned round=0;round<2;++round) {
                struct score a,b;
                if (round==0) {a=measure(ref_batch,old,I); b=measure(iz8_batch_m0,opt,I);}
                else {b=measure(iz8_batch_m0,opt,I); a=measure(ref_batch,old,I);}
                if (!a.ticks || !b.ticks || a.spikes!=expected || b.spikes!=a.spikes) {
                    printf("FAIL totals or counter\n"); goto failed;
                }
                for (int j=0;j<COUNT;++j)
                    if (!same(&old[j],&opt[j]) || opt[j].v!=end_v || opt[j].u!=end_u) {
                        printf("FAIL final state i=%d\n",j);goto failed;
                    }
                if (!round) {report("A1 ref",a);report("B1 asm",b);}
                else {report("B2 asm",b);report("A2 ref",a);}
            }
            puts("PASS states and spike totals");
        }
        sleep_ms(8000);
    }
failed:
    while (true) sleep_ms(1000);
}
