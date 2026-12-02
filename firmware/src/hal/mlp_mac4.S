/*
 * mlp_mac4.S - inner loop of the first network layer on the AVR
 *
 *   void mlp_mac4(int32_t acc[4], const int8_t *wbase, const uint8_t *list, uint8_t n);
 *
 *   for each of the n list entries {uint16 off (little endian), uint8 px}:
 *       acc[j] += (int8) pgm_read_byte(wbase + off + j) * px      j = 0..3
 *
 * The four accumulators stay in r2..r17 for the whole list (the C version moved
 * every accumulator through RAM for every product). 59 cycles per entry.
 * Same arithmetic as the C reference in core/mlp.c, checked bit for bit by the
 * firmware self-test and tools/bench.
 *
 * avr-gcc ABI: acc = r25:r24, wbase = r23:r22, list = r21:r20, n = r18.
 * r2..r17 are callee-saved (pushed/popped); r1 is cleared before returning.
 */
    .section .text.mlp_mac4, "ax", @progbits
    .global mlp_mac4
    .type mlp_mac4, @function

/* acc bytes A..D += signed 16-bit product r1:r0, using r21 for the sign */
.macro MAC A, B, CC, D
    lpm   r20, Z+           ; weight (signed)
    mulsu r20, r19          ; r1:r0 = weight * px
    mov   r21, r1
    lsl   r21
    sbc   r21, r21          ; 0x00 or 0xFF
    add   \A, r0
    adc   \B, r1
    adc   \CC, r21
    adc   \D, r21
.endm

mlp_mac4:
    tst   r18
    brne  1f
    ret
1:
    push  r2
    push  r3
    push  r4
    push  r5
    push  r6
    push  r7
    push  r8
    push  r9
    push  r10
    push  r11
    push  r12
    push  r13
    push  r14
    push  r15
    push  r16
    push  r17

    movw  r26, r24          ; X = acc
    ld    r2, X+
    ld    r3, X+
    ld    r4, X+
    ld    r5, X+
    ld    r6, X+
    ld    r7, X+
    ld    r8, X+
    ld    r9, X+
    ld    r10, X+
    ld    r11, X+
    ld    r12, X+
    ld    r13, X+
    ld    r14, X+
    ld    r15, X+
    ld    r16, X+
    ld    r17, X+

    movw  r26, r20          ; X = list
2:
    ld    r30, X+           ; offset of the pixel's weight row
    ld    r31, X+
    ld    r19, X+           ; pixel value (unsigned)
    add   r30, r22          ; Z = wbase + offset
    adc   r31, r23
    MAC   r2, r3, r4, r5
    MAC   r6, r7, r8, r9
    MAC   r10, r11, r12, r13
    MAC   r14, r15, r16, r17
    dec   r18
    brne  2b

    clr   r1                ; restore __zero_reg__
    movw  r26, r24          ; X = acc
    st    X+, r2
    st    X+, r3
    st    X+, r4
    st    X+, r5
    st    X+, r6
    st    X+, r7
    st    X+, r8
    st    X+, r9
    st    X+, r10
    st    X+, r11
    st    X+, r12
    st    X+, r13
    st    X+, r14
    st    X+, r15
    st    X+, r16
    st    X+, r17

    pop   r17
    pop   r16
    pop   r15
    pop   r14
    pop   r13
    pop   r12
    pop   r11
    pop   r10
    pop   r9
    pop   r8
    pop   r7
    pop   r6
    pop   r5
    pop   r4
    pop   r3
    pop   r2
    ret
    .size mlp_mac4, . - mlp_mac4
