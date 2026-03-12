# ============================================================
#  gcd.asm
#  Greatest Common Divisor — Euclidean algorithm (iterative)
#
#  Computes GCD(a, b) using: while b != 0: a,b = b, a%b
#  Division is emulated since we have no DIV instruction:
#    a % b  =  a - (a/b)*b
#  Integer divide emulated by repeated subtraction.
#
#  Example: GCD(48, 18)
#    48 % 18 = 12  → (48, 18)
#    18 % 12 =  6  → (18, 12)
#    12 %  6 =  0  → (12,  6) → done, GCD = 6
#
#  Registers:
#    r1  = a
#    r2  = b
#    r3  = temp (quotient accumulator for mod)
#    r4  = temp remainder
#    r5  = a copy for subtraction loop
#
#  Demonstrates: nested loops, branch-heavy code,
#  high control hazard rate.
# ============================================================

    ADDI r1, r0, 48     # a = 48
    ADDI r2, r0, 18     # b = 18

gcd_loop:
    # if b == 0, done
    BEQ  r2, r0, gcd_done

    # Compute r4 = a % b  (a mod b via repeated subtraction)
    ADD  r5, r1, r0     # r5 = a (working copy)

mod_loop:
    BLT  r5, r2, mod_done   # if r5 < b, remainder found
    SUB  r5, r5, r2         # r5 -= b
    BEQ  r0, r0, mod_loop   # unconditional jump back

mod_done:
    # r5 = a % b
    ADD  r1, r2, r0     # a = b
    ADD  r2, r5, r0     # b = remainder

    BEQ  r0, r0, gcd_loop   # continue

gcd_done:
    # r1 = GCD(48, 18) = 6
    ADD  r10, r1, r0    # r10 = GCD result

    # Also compute GCD(100, 75) = 25
    ADDI r1, r0, 100
    ADDI r2, r0, 75

gcd2_loop:
    BEQ  r2, r0, gcd2_done
    ADD  r5, r1, r0

mod2_loop:
    BLT  r5, r2, mod2_done
    SUB  r5, r5, r2
    BEQ  r0, r0, mod2_loop

mod2_done:
    ADD  r1, r2, r0
    ADD  r2, r5, r0
    BEQ  r0, r0, gcd2_loop

gcd2_done:
    ADD  r11, r1, r0    # r11 = GCD(100, 75) = 25

HALT

# Expected: r10 = 6,  r11 = 25
