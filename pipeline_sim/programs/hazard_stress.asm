# ============================================================
#  hazard_stress.asm
#  Deliberately exercises every hazard type in sequence.
#  Use this to verify your pipeline handles each case correctly
#  and to study the CPI cost of each hazard pattern.
#
#  Sections:
#    1. Back-to-back RAW (forwarding resolves, 0 stalls)
#    2. Load-use RAW (1 stall per load)
#    3. Double load-use (2 consecutive stalls)
#    4. Taken branch (2 flush cycles)
#    5. Not-taken branch (no penalty)
#    6. Mixed: load → branch (worst case)
# ============================================================

# ── Section 1: Back-to-back RAW — Forwarding handles these ──
# Expected: 0 stalls, forwarding active on every instruction
ADDI r1, r0, 1       # r1 = 1
ADD  r2, r1, r1      # r2 = 2   ← EX/MEM→EX fwd on r1
ADD  r3, r2, r1      # r3 = 3   ← EX/MEM→EX fwd on r2, MEM/WB on r1
ADD  r4, r3, r2      # r4 = 5   ← forwarding chain
ADD  r5, r4, r3      # r5 = 8   ← forwarding chain (Fibonacci-like)
ADD  r6, r5, r4      # r6 = 13
ADD  r7, r6, r5      # r7 = 21

# ── Section 2: Load-Use — 1 stall per load ───────────────────
# Each LW followed immediately by a dependent instruction
# Expected: 1 stall per LW here
ADDI r10, r0, 100    # store sentinel value
SW   r10, 0(r0)      # mem[0] = 100
SW   r7,  4(r0)      # mem[4] = 21
LW   r11, 0(r0)      # r11 = 100
ADD  r12, r11, r0    # ← load-use stall on r11 (1 cycle bubble inserted)
LW   r13, 4(r0)      # r13 = 21
ADD  r14, r13, r11   # ← load-use stall on r13 (121 expected)

# ── Section 3: Non-dependent loads — no stall ────────────────
# If the instruction after LW does NOT use the loaded register, no stall
SW   r6,  8(r0)      # mem[8] = 13
LW   r15, 8(r0)      # r15 = 13
ADD  r16, r1, r2     # ← uses r1,r2 (NOT r15), no stall
ADD  r17, r15, r16   # ← uses r15 now (safely in WB stage), no stall

# ── Section 4: Taken Branch — 2 flush cycles ─────────────────
# Both instructions fetched after branch are flushed
ADDI r18, r0, 42
ADDI r19, r0, 42
BEQ  r18, r19, after_branch   # taken! 2 instructions flushed
ADDI r28, r0, 0xDEAD          # FLUSHED — must NOT appear in r28
ADDI r29, r0, 0xDEAD          # FLUSHED — must NOT appear in r29
after_branch:
ADDI r20, r0, 99     # first instruction after flush — r20 = 99

# ── Section 5: Not-Taken Branch — 0 flush cycles ─────────────
ADDI r21, r0, 1
ADDI r22, r0, 2
BEQ  r21, r22, skip_target    # NOT taken (1 ≠ 2), no flush
ADDI r23, r0, 77     # executes normally — r23 = 77
skip_target:
ADDI r24, r0, 55     # also executes — r24 = 55

# ── Section 6: Mixed — Load followed by branch ───────────────
# Worst case: LW, stall, then branch taken = stall + 2 flushes
SW   r5,  12(r0)     # mem[12] = 8
LW   r25, 12(r0)     # load r25 = 8
ADD  r26, r25, r0    # load-use stall on r25
BNE  r25, r0, end    # branch taken (r25=8 ≠ 0) → 2 more flushes
ADDI r30, r0, 0xFF   # FLUSHED
ADDI r31, r0, 0xFF   # FLUSHED
end:
ADDI r27, r25, r26   # r27 = 8 + 8 = 16

HALT

# ── Expected final register state ────────────────────────────
# r1=1  r2=2  r3=3   r4=5  r5=8   r6=13 r7=21
# r11=100  r12=100  r13=21  r14=121
# r15=13   r16=3    r17=16
# r18=42   r19=42   r20=99
# r21=1    r22=2    r23=77  r24=55
# r25=8    r26=8    r27=16
# r28=0    r29=0    r30=0   r31=0   (never written — flushed)
