/*
 * RP2040 Cortex-M0+, Thumb-1. One call per independent batch, no helper calls.
 * Layout, limits and divider ownership are specified in q8_batch.h.
 */
.syntax unified
.cpu cortex-m0plus
.thumb
.section .text.iz8_batch_m0, "ax", %progbits
.balign 4
.global iz8_batch_m0
.type iz8_batch_m0,%function
.thumb_func
iz8_batch_m0:
    push    {r4-r7,lr}
    mov     r4,r8
    mov     r5,r9
    mov     r6,r10
    push    {r4-r6}
    movs    r3,#0
    mov     r9,r3                  /* spikes */
    cmp     r1,#0
    beq     .Ldone
    lsls    r3,r1,#1
    adds    r3,r3,r1
    lsls    r3,r3,#3
    adds    r3,r3,r0
    mov     r8,r3                  /* end pointer */
    movs    r4,#140
    lsls    r4,r4,#8
    adds    r4,r4,r2
    mov     r10,r4                 /* 140*256 + I */
    movs    r6,#0xd0
    lsls    r6,r6,#24              /* SIO base */
    movs    r7,#25
    lsls    r7,r7,#8               /* divisor = 6400 */
.Lnext:
    ldr     r2,[r0,#0]             /* v */
    movs    r4,r2
    muls    r4,r2
    str     r4,[r6,#96]           /* DIV_UDIVIDEND */
    str     r7,[r6,#100]           /* DIV_UDIVISOR */
    ldr     r3,[r0,#4]             /* SRAM load: 2 cycles. Total gap here 9 cycles. */
    mov     r5,r10                 /* 2 */
    subs    r5,r5,r3               /* 3: K */
    lsls    r4,r2,#3               /* 4 */
    subs    r4,r4,r2               /* 5: 7*v */
    adds    r4,r4,r5               /* 6 */
    ldr     r1,[r0,#12]            /* 7: b12 */
    ldr     r2,[r6,#112]           /* DIV_QUOTIENT */
    adds    r2,r2,r4
    asrs    r2,r2,#1               /* v1 */
    movs    r4,r2
    muls    r4,r2
    str     r4,[r6,#96]
    str     r7,[r6,#100]
    lsls    r4,r2,#3               /* 1 */
    subs    r4,r4,r2               /* 2 */
    adds    r4,r4,r5               /* 3: 7*v1+K */
    ldr     r5,[r0,#8]             /* SRAM load: 2 cycles. Total gap here 8 cycles. */
    mov     r12,r5                 /* 5 */
    movs    r5,#30                 /* 6 */
    lsls    r5,r5,#8               /* 7: spike threshold */
    ldr     r2,[r6,#112]
    adds    r2,r2,r4
    asrs    r2,r2,#1               /* v2 */
    muls    r1,r2
    asrs    r1,r1,#12
    subs    r1,r1,r3
    mov     r4,r12
    muls    r1,r4
    asrs    r1,r1,#12
    adds    r3,r3,r1               /* u' */
    cmp     r2,r5
    blt     .Lsave
    ldr     r2,[r0,#16]            /* reset voltage */
    ldr     r1,[r0,#20]
    adds    r3,r3,r1
    movs    r1,#1
    add     r9,r1
.Lsave:
    stmia   r0!,{r2,r3}            /* v, u and advance 8 bytes */
    adds    r0,#16
    cmp     r0,r8
    blo     .Lnext
.Ldone:
    mov     r0,r9
    pop     {r4-r6}
    mov     r8,r4
    mov     r9,r5
    mov     r10,r6
    pop     {r4-r7,pc}
.size iz8_batch_m0, .-iz8_batch_m0
.section .note.GNU-stack,"",%progbits
