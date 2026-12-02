"""
avrsim.py - minimal cycle-counting AVR emulator for timing firmware code on the PC.

Executes an ATmega128 flash image (AVRe+ instruction set as emitted by avr-gcc) and
adds up the cycles of every instruction from the AVR instruction set manual (classic
core, 16-bit PC: CALL/RET 4, RCALL/ICALL 3, LD/ST/LDS/STS/PUSH/POP 2, LPM/ELPM 3,
MUL 2, ADIW/SBIW 2, SBI/CBI 2, taken branch 2, skips 1-3, RJMP/IJMP 2, JMP 3).
No peripherals: I/O registers are plain memory, except that writes to PORTA are
recorded as (cycle, value) markers. Execution stops at BREAK.

The emulator is validated by the program it runs: tools/bench/bench.c checks its
own results against reference values and reports them in PORTB.
"""
import sys

SREG_A, SPL_A, SPH_A, RAMPZ_A = 0x5F, 0x5D, 0x5E, 0x5B
PORTA_A, PORTB_A = 0x3B, 0x38
RAMEND = 0x10FF

C, Z, N, V, S, H, T, I = (1 << b for b in range(8))


class Halt(Exception):
    pass


def run(flash, max_cycles=2_000_000_000):
    mem = bytearray(RAMEND + 1)
    nwords = (len(flash) + 1) // 2
    flash = bytes(flash) + b'\0' * 4
    W = [flash[2 * i] | (flash[2 * i + 1] << 8) for i in range(nwords + 1)]
    st = {'sreg': 0, 'sp': RAMEND, 'pc': 0, 'cyc': 0}
    markers = []
    out = {}

    # ---- memory ----
    def rd(a):
        if a < 32:
            return mem[a]
        if a == SREG_A:
            return st['sreg']
        if a == SPL_A:
            return st['sp'] & 0xFF
        if a == SPH_A:
            return st['sp'] >> 8
        if a > RAMEND:
            raise RuntimeError(f'read outside RAM: 0x{a:04X} at pc 0x{2 * st["pc"]:05X}')
        return mem[a]

    def wr(a, v):
        if a < 32:
            mem[a] = v
            return
        if a == SREG_A:
            st['sreg'] = v
        elif a == SPL_A:
            st['sp'] = (st['sp'] & 0xFF00) | v
        elif a == SPH_A:
            st['sp'] = (st['sp'] & 0x00FF) | (v << 8)
        elif a > RAMEND:
            raise RuntimeError(f'write outside RAM: 0x{a:04X} at pc 0x{2 * st["pc"]:05X}')
        else:
            if a == PORTA_A:
                markers.append((st['cyc'], v))
            elif a == PORTB_A:
                out['portb'] = v
            mem[a] = v

    def push(v):
        wr(st['sp'], v)
        st['sp'] -= 1

    def pop():
        st['sp'] += 1
        return rd(st['sp'])

    def two_words(op):
        return (op & 0xFE0F) in (0x9000, 0x9200) or (op & 0xFE0C) == 0x940C

    # ---- flags ----
    def flags_add(d, r, res, carry_in=0):
        R = res & 0xFF
        s = st['sreg'] & ~(C | Z | N | V | S | H)
        if ((d & r) | (r & ~R) | (~R & d)) & 0x08: s |= H
        if ((d & r) | (r & ~R) | (~R & d)) & 0x80: s |= C
        v = ((d & r & ~R) | (~d & ~r & R)) & 0x80
        if v: s |= V
        if R & 0x80: s |= N
        if R == 0: s |= Z
        if bool(R & 0x80) != bool(v): s |= S
        st['sreg'] = s
        return R

    def flags_sub(d, r, res, keep_z=False):
        R = res & 0xFF
        old = st['sreg']
        s = old & ~(C | Z | N | V | S | H)
        if ((~d & r) | (r & R) | (R & ~d)) & 0x08: s |= H
        if ((~d & r) | (r & R) | (R & ~d)) & 0x80: s |= C
        v = ((d & ~r & ~R) | (~d & r & R)) & 0x80
        if v: s |= V
        if R & 0x80: s |= N
        if R == 0 and (not keep_z or old & Z): s |= Z
        if bool(R & 0x80) != bool(v): s |= S
        st['sreg'] = s
        return R

    def flags_logic(R):
        s = st['sreg'] & ~(Z | N | V | S)
        if R & 0x80: s |= N | S
        if R == 0: s |= Z
        st['sreg'] = s
        return R

    def flags_nzvs(R, v):
        s = st['sreg'] & ~(Z | N | V | S)
        if R & 0x80: s |= N
        if R == 0: s |= Z
        if v: s |= V
        if bool(R & 0x80) != bool(v): s |= S
        st['sreg'] = s

    # ---- decoder: returns a function executing the instruction, returning its cycles ----
    def decode(pc):
        op = W[pc]
        op2 = W[pc + 1]
        d5 = (op >> 4) & 0x1F
        r5 = (op & 0x0F) | ((op >> 5) & 0x10)
        d4 = 16 + ((op >> 4) & 0x0F)
        K8 = (op & 0x0F) | ((op >> 4) & 0xF0)
        nxt = pc + 1

        def go(f):
            return f

        if op == 0x0000:                                    # NOP
            def f():
                st['pc'] = nxt; return 1
            return f
        hi4 = op >> 12
        if (op & 0xFF00) == 0x0100:                         # MOVW
            d, r = ((op >> 4) & 0xF) * 2, (op & 0xF) * 2
            def f():
                mem[d] = mem[r]; mem[d + 1] = mem[r + 1]; st['pc'] = nxt; return 1
            return f
        if (op & 0xFF00) == 0x0200:                         # MULS
            d, r = 16 + ((op >> 4) & 0xF), 16 + (op & 0xF)
            def f():
                a, b = mem[d], mem[r]
                a = a - 256 if a & 0x80 else a
                b = b - 256 if b & 0x80 else b
                p = (a * b) & 0xFFFF
                mem[0], mem[1] = p & 0xFF, p >> 8
                s = st['sreg'] & ~(C | Z)
                if p & 0x8000: s |= C
                if p == 0: s |= Z
                st['sreg'] = s; st['pc'] = nxt; return 2
            return f
        if (op & 0xFF00) == 0x0300:                         # MULSU / FMUL*
            d, r = 16 + ((op >> 4) & 7), 16 + (op & 7)
            kind = (op >> 3) & 0x11
            def f():
                a, b = mem[d], mem[r]
                if kind == 0x00:                            # MULSU
                    a = a - 256 if a & 0x80 else a
                    p = a * b; shift = 0
                elif kind == 0x01:                          # FMUL
                    p = a * b; shift = 1
                elif kind == 0x10:                          # FMULS
                    a = a - 256 if a & 0x80 else a
                    b = b - 256 if b & 0x80 else b
                    p = a * b; shift = 1
                else:                                       # FMULSU
                    a = a - 256 if a & 0x80 else a
                    p = a * b; shift = 1
                p &= 0xFFFF
                carry = p & 0x8000
                p = (p << shift) & 0xFFFF
                mem[0], mem[1] = p & 0xFF, p >> 8
                s = st['sreg'] & ~(C | Z)
                if carry: s |= C
                if p == 0: s |= Z
                st['sreg'] = s; st['pc'] = nxt; return 2
            return f
        top6 = op & 0xFC00
        if top6 == 0x0400:                                  # CPC
            def f():
                flags_sub(mem[d5], mem[r5], mem[d5] - mem[r5] - (st['sreg'] & C), keep_z=True)
                st['pc'] = nxt; return 1
            return f
        if top6 == 0x0800:                                  # SBC
            def f():
                mem[d5] = flags_sub(mem[d5], mem[r5], mem[d5] - mem[r5] - (st['sreg'] & C), keep_z=True)
                st['pc'] = nxt; return 1
            return f
        if top6 == 0x0C00:                                  # ADD (LSL)
            def f():
                mem[d5] = flags_add(mem[d5], mem[r5], mem[d5] + mem[r5]); st['pc'] = nxt; return 1
            return f
        if top6 == 0x1000:                                  # CPSE
            skip = 3 if two_words(op2) else 2
            def f():
                if mem[d5] == mem[r5]:
                    st['pc'] = nxt + (skip - 1); return skip
                st['pc'] = nxt; return 1
            return f
        if top6 == 0x1400:                                  # CP
            def f():
                flags_sub(mem[d5], mem[r5], mem[d5] - mem[r5]); st['pc'] = nxt; return 1
            return f
        if top6 == 0x1800:                                  # SUB
            def f():
                mem[d5] = flags_sub(mem[d5], mem[r5], mem[d5] - mem[r5]); st['pc'] = nxt; return 1
            return f
        if top6 == 0x1C00:                                  # ADC (ROL)
            def f():
                mem[d5] = flags_add(mem[d5], mem[r5], mem[d5] + mem[r5] + (st['sreg'] & C)); st['pc'] = nxt; return 1
            return f
        if top6 == 0x2000:                                  # AND
            def f():
                mem[d5] = flags_logic(mem[d5] & mem[r5]); st['pc'] = nxt; return 1
            return f
        if top6 == 0x2400:                                  # EOR
            def f():
                mem[d5] = flags_logic(mem[d5] ^ mem[r5]); st['pc'] = nxt; return 1
            return f
        if top6 == 0x2800:                                  # OR
            def f():
                mem[d5] = flags_logic(mem[d5] | mem[r5]); st['pc'] = nxt; return 1
            return f
        if top6 == 0x2C00:                                  # MOV
            def f():
                mem[d5] = mem[r5]; st['pc'] = nxt; return 1
            return f
        if hi4 == 0x3:                                      # CPI
            def f():
                flags_sub(mem[d4], K8, mem[d4] - K8); st['pc'] = nxt; return 1
            return f
        if hi4 == 0x4:                                      # SBCI
            def f():
                mem[d4] = flags_sub(mem[d4], K8, mem[d4] - K8 - (st['sreg'] & C), keep_z=True); st['pc'] = nxt; return 1
            return f
        if hi4 == 0x5:                                      # SUBI
            def f():
                mem[d4] = flags_sub(mem[d4], K8, mem[d4] - K8); st['pc'] = nxt; return 1
            return f
        if hi4 == 0x6:                                      # ORI
            def f():
                mem[d4] = flags_logic(mem[d4] | K8); st['pc'] = nxt; return 1
            return f
        if hi4 == 0x7:                                      # ANDI
            def f():
                mem[d4] = flags_logic(mem[d4] & K8); st['pc'] = nxt; return 1
            return f
        if (op & 0xD000) == 0x8000:                         # LDD/STD Y+q / Z+q (LD/ST Y, Z)
            q = (op & 7) | ((op >> 7) & 0x18) | ((op >> 8) & 0x20)
            base = 28 if op & 0x0008 else 30
            store = op & 0x0200
            if store:
                def f():
                    wr((mem[base] | (mem[base + 1] << 8)) + q, mem[d5]); st['pc'] = nxt; return 2
            else:
                def f():
                    mem[d5] = rd((mem[base] | (mem[base + 1] << 8)) + q); st['pc'] = nxt; return 2
            return f
        if (op & 0xFC00) == 0x9000:                         # LD/ST/LPM/ELPM/PUSH/POP/LDS/STS
            store = op & 0x0200
            low = op & 0xF
            if low == 0x0:                                  # LDS / STS
                k = op2
                if store:
                    def f():
                        wr(k, mem[d5]); st['pc'] = nxt + 1; return 2
                else:
                    def f():
                        mem[d5] = rd(k); st['pc'] = nxt + 1; return 2
                return f
            if low == 0xF:                                  # PUSH / POP
                if store:
                    def f():
                        push(mem[d5]); st['pc'] = nxt; return 2
                else:
                    def f():
                        mem[d5] = pop(); st['pc'] = nxt; return 2
                return f
            if not store and low in (0x4, 0x5, 0x6, 0x7):    # LPM / ELPM Rd, Z(+)
                inc = low & 1
                ext = low & 2
                def f():
                    z = mem[30] | (mem[31] << 8)
                    a = z | ((mem[RAMPZ_A] << 16) if ext else 0)
                    mem[d5] = flash[a]
                    if inc:
                        a += 1
                        mem[30], mem[31] = a & 0xFF, (a >> 8) & 0xFF
                        if ext:
                            mem[RAMPZ_A] = (a >> 16) & 0xFF
                    st['pc'] = nxt; return 3
                return f
            ptr = {0x1: 30, 0x2: 30, 0x9: 28, 0xA: 28, 0xC: 26, 0xD: 26, 0xE: 26}.get(low)
            if ptr is None:
                raise RuntimeError(f'unsupported opcode 0x{op:04X} at 0x{2 * pc:05X}')
            mode = 'inc' if low in (0x1, 0x9, 0xD) else ('dec' if low in (0x2, 0xA, 0xE) else 'plain')
            def f():
                a = mem[ptr] | (mem[ptr + 1] << 8)
                if mode == 'dec':
                    a = (a - 1) & 0xFFFF
                if store:
                    wr(a, mem[d5])
                else:
                    mem[d5] = rd(a)
                if mode == 'inc':
                    a = (a + 1) & 0xFFFF
                if mode != 'plain':
                    mem[ptr], mem[ptr + 1] = a & 0xFF, a >> 8
                st['pc'] = nxt; return 2
            return f
        if (op & 0xFE00) == 0x9400:                         # one-operand and misc
            low = op & 0xF
            if (op & 0xFF8F) == 0x9408:                     # BSET
                b = 1 << ((op >> 4) & 7)
                def f():
                    st['sreg'] |= b; st['pc'] = nxt; return 1
                return f
            if (op & 0xFF8F) == 0x9488:                     # BCLR
                b = 1 << ((op >> 4) & 7)
                def f():
                    st['sreg'] &= ~b & 0xFF; st['pc'] = nxt; return 1
                return f
            if op == 0x9508:                                # RET
                def f():
                    hi = pop(); lo = pop(); st['pc'] = (hi << 8) | lo; return 4
                return f
            if op == 0x9518:                                # RETI
                def f():
                    hi = pop(); lo = pop(); st['pc'] = (hi << 8) | lo; st['sreg'] |= I; return 4
                return f
            if op == 0x9598:                                # BREAK
                def f():
                    raise Halt()
                return f
            if op in (0x9588, 0x95A8):                      # SLEEP, WDR
                def f():
                    st['pc'] = nxt; return 1
                return f
            if op in (0x95C8, 0x95D8):                      # LPM / ELPM (R0)
                ext = op == 0x95D8
                def f():
                    z = mem[30] | (mem[31] << 8) | ((mem[RAMPZ_A] << 16) if ext else 0)
                    mem[0] = flash[z]; st['pc'] = nxt; return 3
                return f
            if op == 0x9409:                                # IJMP
                def f():
                    st['pc'] = mem[30] | (mem[31] << 8); return 2
                return f
            if op == 0x9509:                                # ICALL
                def f():
                    push(nxt & 0xFF); push(nxt >> 8); st['pc'] = mem[30] | (mem[31] << 8); return 3
                return f
            if (op & 0xFE0E) == 0x940C:                     # JMP
                k = (((op >> 3) & 0x3E) | (op & 1)) << 16 | op2
                def f():
                    st['pc'] = k; return 3
                return f
            if (op & 0xFE0E) == 0x940E:                     # CALL
                k = (((op >> 3) & 0x3E) | (op & 1)) << 16 | op2
                ret = nxt + 1
                def f():
                    push(ret & 0xFF); push(ret >> 8); st['pc'] = k; return 4
                return f
            if low == 0x0:                                  # COM
                def f():
                    R = 0xFF - mem[d5]; flags_nzvs(R, 0); st['sreg'] |= C; mem[d5] = R; st['pc'] = nxt; return 1
                return f
            if low == 0x1:                                  # NEG
                def f():
                    d = mem[d5]; R = (-d) & 0xFF
                    flags_sub(0, d, -d)
                    mem[d5] = R; st['pc'] = nxt; return 1
                return f
            if low == 0x2:                                  # SWAP
                def f():
                    d = mem[d5]; mem[d5] = ((d << 4) | (d >> 4)) & 0xFF; st['pc'] = nxt; return 1
                return f
            if low == 0x3:                                  # INC
                def f():
                    R = (mem[d5] + 1) & 0xFF; flags_nzvs(R, R == 0x80); mem[d5] = R; st['pc'] = nxt; return 1
                return f
            if low == 0xA:                                  # DEC
                def f():
                    R = (mem[d5] - 1) & 0xFF; flags_nzvs(R, R == 0x7F); mem[d5] = R; st['pc'] = nxt; return 1
                return f
            if low in (0x5, 0x6, 0x7):                      # ASR, LSR, ROR
                def f():
                    d = mem[d5]
                    c_in = st['sreg'] & C
                    if low == 0x5:
                        R = (d >> 1) | (d & 0x80)
                    elif low == 0x6:
                        R = d >> 1
                    else:
                        R = (d >> 1) | (0x80 if c_in else 0)
                    c = d & 1
                    n = R & 0x80
                    s = st['sreg'] & ~(C | Z | N | V | S)
                    if c: s |= C
                    if n: s |= N
                    if R == 0: s |= Z
                    v = bool(n) != bool(c)
                    if v: s |= V
                    if bool(n) != v: s |= S
                    st['sreg'] = s
                    mem[d5] = R; st['pc'] = nxt; return 1
                return f
            raise RuntimeError(f'unsupported opcode 0x{op:04X} at 0x{2 * pc:05X}')
        if (op & 0xFE00) == 0x9600:                         # ADIW / SBIW
            d = 24 + 2 * ((op >> 4) & 3)
            K = (op & 0xF) | ((op >> 2) & 0x30)
            sub = op & 0x0100
            def f():
                x = mem[d] | (mem[d + 1] << 8)
                R = (x - K) & 0xFFFF if sub else (x + K) & 0xFFFF
                hi7 = x & 0x8000
                r15 = R & 0x8000
                s = st['sreg'] & ~(C | Z | N | V | S)
                if sub:
                    v = hi7 and not r15
                    c = r15 and not hi7
                else:
                    v = r15 and not hi7
                    c = hi7 and not r15
                if v: s |= V
                if c: s |= C
                if r15: s |= N
                if R == 0: s |= Z
                if bool(r15) != bool(v): s |= S
                st['sreg'] = s
                mem[d], mem[d + 1] = R & 0xFF, R >> 8
                st['pc'] = nxt; return 2
            return f
        if (op & 0xFC00) == 0x9800:                         # CBI, SBIC, SBI, SBIS
            a = 0x20 + ((op >> 3) & 0x1F)
            b = 1 << (op & 7)
            kind = (op >> 8) & 3
            skip = 3 if two_words(op2) else 2
            def f():
                if kind == 0:
                    wr(a, rd(a) & ~b & 0xFF); st['pc'] = nxt; return 2
                if kind == 2:
                    wr(a, rd(a) | b); st['pc'] = nxt; return 2
                bit = rd(a) & b
                if (kind == 1 and not bit) or (kind == 3 and bit):
                    st['pc'] = nxt + (skip - 1); return skip
                st['pc'] = nxt; return 1
            return f
        if (op & 0xFC00) == 0x9C00:                         # MUL
            def f():
                p = mem[d5] * mem[r5]
                mem[0], mem[1] = p & 0xFF, p >> 8
                s = st['sreg'] & ~(C | Z)
                if p & 0x8000: s |= C
                if p == 0: s |= Z
                st['sreg'] = s; st['pc'] = nxt; return 2
            return f
        if hi4 == 0xB:                                      # IN / OUT
            a = 0x20 + ((op & 0xF) | ((op >> 5) & 0x30))
            if op & 0x0800:
                def f():
                    wr(a, mem[d5]); st['pc'] = nxt; return 1
            else:
                def f():
                    mem[d5] = rd(a); st['pc'] = nxt; return 1
            return f
        if hi4 in (0xC, 0xD):                               # RJMP / RCALL
            k = op & 0x0FFF
            if k & 0x800:
                k -= 0x1000
            tgt = (nxt + k) & 0xFFFF
            if hi4 == 0xC:
                def f():
                    st['pc'] = tgt; return 2
            else:
                def f():
                    push(nxt & 0xFF); push(nxt >> 8); st['pc'] = tgt; return 3
            return f
        if hi4 == 0xE:                                      # LDI
            def f():
                mem[d4] = K8; st['pc'] = nxt; return 1
            return f
        if (op & 0xF800) == 0xF000:                         # BRBS / BRBC
            b = 1 << (op & 7)
            k = (op >> 3) & 0x7F
            if k & 0x40:
                k -= 0x80
            tgt = nxt + k
            want_set = not (op & 0x0400)
            def f():
                if bool(st['sreg'] & b) == want_set:
                    st['pc'] = tgt; return 2
                st['pc'] = nxt; return 1
            return f
        if (op & 0xFC08) == 0xF800:                         # BLD / BST
            b = 1 << (op & 7)
            if op & 0x0200:
                def f():
                    st['sreg'] = (st['sreg'] | T) if mem[d5] & b else (st['sreg'] & ~T & 0xFF)
                    st['pc'] = nxt; return 1
            else:
                def f():
                    mem[d5] = (mem[d5] | b) if st['sreg'] & T else (mem[d5] & ~b & 0xFF)
                    st['pc'] = nxt; return 1
            return f
        if (op & 0xFC08) == 0xFC00:                         # SBRC / SBRS
            b = 1 << (op & 7)
            set_skip = op & 0x0200
            skip = 3 if two_words(op2) else 2
            def f():
                bit = mem[d5] & b
                if (set_skip and bit) or (not set_skip and not bit):
                    st['pc'] = nxt + (skip - 1); return skip
                st['pc'] = nxt; return 1
            return f
        raise RuntimeError(f'unsupported opcode 0x{op:04X} at 0x{2 * pc:05X}')

    cache = [None] * (nwords + 1)
    try:
        while st['cyc'] < max_cycles:
            pc = st['pc']
            f = cache[pc]
            if f is None:
                f = cache[pc] = decode(pc)
            st['cyc'] += f()
        raise RuntimeError('cycle limit reached')
    except Halt:
        pass
    return {'cycles': st['cyc'], 'markers': markers, 'portb': out.get('portb')}


if __name__ == '__main__':
    with open(sys.argv[1], 'rb') as fh:
        res = run(fh.read())
    print(res['cycles'], res['portb'], res['markers'][:10])
