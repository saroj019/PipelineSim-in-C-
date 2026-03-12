# ============================================================
#  cpi_comparison.asm
#  CPI Analysis Demo — same computation written 3 ways:
#
#  Compute: result = (a + b) * (c - d)
#  where a=10, b=6, c=20, d=5
#  result = 16 * 15 = 240
#
#  VERSION A: Naive — consecutive dependent instructions
#             Relies entirely on forwarding
#             Expected: 0 stalls (forwarding handles all)
#
#  VERSION B: Load-heavy — values loaded from memory
#             Triggers load-use stalls
#             Expected: stalls on each load-use pair
#
#  VERSION C: Scheduled — NOPs inserted to avoid stalls
#             (simulating compiler instruction scheduling)
#             Expected: 0 stalls but higher instruction count
#
#  Compare the CPI of all three — a classic architecture
#  trade-off studied in Patterson & Hennessy.
# ============================================================

# ── Pre-store values to memory ────────────────────────────────
ADDI r1,  r0, 10     # a = 10
ADDI r2,  r0, 6      # b = 6
ADDI r3,  r0, 20     # c = 20
ADDI r4,  r0, 5      # d = 5
SW   r1,  0(r0)      # mem[0]  = a
SW   r2,  4(r0)      # mem[4]  = b
SW   r3,  8(r0)      # mem[8]  = c
SW   r4,  12(r0)     # mem[12] = d

# ── VERSION A: Register-only, back-to-back ───────────────────
# All forwarded — ideal pipeline behavior
ADD  r5, r1, r2      # r5 = a + b = 16
SUB  r6, r3, r4      # r6 = c - d = 15
MUL  r7, r5, r6      # r7 = 16*15 = 240   ← EX/MEM fwd on r5,r6
# r7 = 240, 0 stalls

# ── VERSION B: Load-heavy, no scheduling ─────────────────────
LW   r8,  0(r0)      # r8  = a = 10
ADD  r9,  r8, r2     # r9  = a + b = 16   ← load-use STALL on r8
LW   r10, 8(r0)      # r10 = c = 20
LW   r11, 12(r0)     # r11 = d = 5
SUB  r12, r10, r11   # r12 = c - d = 15   ← load-use STALL on r11
MUL  r13, r9, r12    # r13 = 240          ← forwarding on r9, r12
# r13 = 240, 2 stalls

# ── VERSION C: Scheduled — loads separated from uses ─────────
# Compiler reorders to hide load latency (no stalls needed)
LW   r14, 0(r0)      # load a early
LW   r15, 8(r0)      # load c early (fills load-a latency slot)
LW   r16, 12(r0)     # load d (fills load-c latency slot)
ADD  r17, r14, r2    # a + b  — r14 ready (2 cycles since load)
SUB  r18, r15, r16   # c - d  — r15,r16 ready
MUL  r19, r17, r18   # result = 240
# r19 = 240, 0 stalls (same as Version A, even with loads!)

# Final: all three results should equal 240
# r7 = r13 = r19 = 240

HALT

# ── Study questions for this program ────────────────────────
# Q1: What is the CPI of each version?
# Q2: Version B vs C have same number of instructions — why
#     does C have lower CPI?
# Q3: Which forwarding paths are active in Version A?
# Q4: How would a superscalar (2-issue) pipeline change CPI?
