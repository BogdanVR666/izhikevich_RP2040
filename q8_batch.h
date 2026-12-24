/* RP2040 only. Include with the upstream izhikevich.h. No other hardware. */
#ifndef IZ8_BATCH_M0_H
#define IZ8_BATCH_M0_H
#include "izhikevich.h"
#include <stddef.h>

_Static_assert(sizeof(izh8_t)==24 && offsetof(izh8_t,v)==0 && offsetof(izh8_t,u)==4 &&
               offsetof(izh8_t,a12)==8 && offsetof(izh8_t,b12)==12 &&
               offsetof(izh8_t,c)==16 && offsetof(izh8_t,d)==20, "layout");
_Static_assert(IZ8_SQUARE_DIV==6400 && IZ8_C140==35840 && IZ8_VPEAK==7680 &&
               Q8==8 && Q12==12 && ((-1 >> 1)==-1), "Q8 parameters");

/* Prevalidated input only. Unsigned SIO square: before EACH
 * half step |v|<=65535 raw. |I|<=1048576 raw, 0<=b12<=1024, 0<=a12<=410,
 * d within the standard profiles. Recheck for each current and trajectory.
 * Array is aligned, writable, and not shared with a concurrent writer.
 * The current core owns its SIO divider throughout the call. If ISRs may
 * use the divider, guard the call as in main.c. Returns total spikes.
 * Larger inputs need wider arithmetic and range checks. */
uint32_t iz8_batch_m0(izh8_t *p, uint32_t count, fix8_t I);
#endif
