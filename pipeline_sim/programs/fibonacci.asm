# ============================================================
#  fibonacci.asm
#  Compute first 8 Fibonacci numbers and store to memory
#
#  F(0)=0, F(1)=1, F(2)=1, F(3)=2, F(4)=3,
#  F(5)=5, F(6)=8, F(7)=13
#
#  Registers:
#    r1  = F(n-2)  (previous previous)
#    r2  = F(n-1)  (previous)
#    r3  = F(n)    (current)
#    r4  = loop counter i
#    r5  = limit (8)
#    r6  = byte address for store
#
#  Pipeline hazards demonstrated:
#    - ADD r3, r1, r2  then  ADD r1, r2, r0
#      → EX/MEM forwarding needed
#    - Loop back branch → control hazard each iteration
# ============================================================

    ADDI r1, r0, 0      # F(0) = 0
    ADDI r2, r0, 1      # F(1) = 1
    ADDI r4, r0, 2      # i = 2  (already have F0 and F1)
    ADDI r5, r0, 8      # limit = 8
    ADDI r6, r0, 0      # byte addr = 0

    # Store F(0) and F(1) first
    SW   r1, 0(r0)      # mem[0] = 0
    SW   r2, 4(r0)      # mem[4] = 1
    ADDI r6, r0, 8      # next store addr = 8

fib_loop:
    ADD  r3, r1, r2     # F(n) = F(n-2) + F(n-1)   ← RAW on r1,r2 from below
    SW   r3, 0(r6)      # store F(n) to memory

    ADD  r1, r2, r0     # F(n-2) = old F(n-1)       ← forwarding from ADD above
    ADD  r2, r3, r0     # F(n-1) = F(n)             ← forwarding from SW/ADD chain

    ADDI r6, r6, 4      # advance store pointer
    ADDI r4, r4, 1      # i++

    BLT  r4, r5, fib_loop   # if i < 8, continue    ← control hazard

# Read results back into high registers for easy inspection
LW   r10, 0(r0)     # r10 = F(0) = 0
LW   r11, 4(r0)     # r11 = F(1) = 1
LW   r12, 8(r0)     # r12 = F(2) = 1
LW   r13, 12(r0)    # r13 = F(3) = 2
LW   r14, 16(r0)    # r14 = F(4) = 3
LW   r15, 20(r0)    # r15 = F(5) = 5
LW   r16, 24(r0)    # r16 = F(6) = 8
LW   r17, 28(r0)    # r17 = F(7) = 13

HALT
