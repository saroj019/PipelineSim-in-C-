# ============================================================
#  dot_product.asm
#  Compute dot product of two 4-element vectors
#
#  Vector A (stored at mem[0..12]):   {2, 3, 4, 5}
#  Vector B (stored at mem[16..28]):  {6, 7, 8, 9}
#
#  dot(A,B) = 2*6 + 3*7 + 4*8 + 5*9
#           = 12  + 21  + 32  + 45  = 110
#
#  This program is highly relevant to AMD GPU workloads —
#  dot products are the core of matrix multiply (GEMM),
#  which drives ML inference on CDNA/RDNA GPUs.
#
#  Registers:
#    r1  = base address of A (0)
#    r2  = base address of B (16)
#    r3  = loop counter
#    r4  = limit (4 elements)
#    r5  = current A[i]
#    r6  = current B[i]
#    r7  = product A[i]*B[i]
#    r8  = accumulator (dot product result)
#    r9  = byte offset (i * 4)
#    r10 = temp
#
#  Hazards demonstrated:
#    - LW followed by MUL (load-use stall)
#    - ADD accumulator depends on MUL result (forwarding)
# ============================================================

    # Vector A at address 0, Vector B at address 16
    ADDI r1, r0, 0      # base_A = 0
    ADDI r2, r0, 16     # base_B = 16
    ADDI r3, r0, 0      # i = 0
    ADDI r4, r0, 4      # limit = 4
    ADDI r8, r0, 0      # accumulator = 0

dot_loop:
    ADD  r9,  r3, r3    # r9  = 2*i
    ADD  r9,  r9, r9    # r9  = 4*i  (byte offset)

    ADD  r10, r1, r9    # addr_A = base_A + 4*i
    LW   r5,  0(r10)    # r5 = A[i]          ← load

    ADD  r10, r2, r9    # addr_B = base_B + 4*i
    LW   r6,  0(r10)    # r6 = B[i]          ← load

    MUL  r7, r5, r6     # r7 = A[i] * B[i]   ← load-use on r5/r6

    ADD  r8, r8, r7     # acc += product      ← forwarding from MUL

    ADDI r3, r3, 1      # i++
    BLT  r3, r4, dot_loop   # if i < 4, loop  ← control hazard

# r8 = dot product = 110
ADDI r20, r8, 0     # r20 = result (copy to safe register)

HALT
