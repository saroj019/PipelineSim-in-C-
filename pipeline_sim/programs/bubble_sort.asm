# ============================================================
#  bubble_sort.asm
#  Bubble Sort — sorts 5 values stored in data memory
#
#  Memory layout (pre-loaded by test harness):
#    mem[0]  = 50
#    mem[4]  = 10
#    mem[8]  = 40
#    mem[12] = 20
#    mem[16] = 30
#
#  After sort, memory should read: 10, 20, 30, 40, 50
#
#  Registers used:
#    r1  = outer loop counter (i)
#    r2  = inner loop counter (j)
#    r3  = array length (5)
#    r4  = mem[j]   (arr[j])
#    r5  = mem[j+4] (arr[j+1])
#    r6  = temp for swap
#    r7  = byte offset for j
#    r8  = limit for inner loop (n - i - 1) * 4
#    r9  = temp comparisons
# ============================================================

ADDI r3, r0, 5          # n = 5
ADDI r1, r0, 0          # i = 0

outer_loop:
    ADDI r8, r0, 4      # inner limit = (n-1)*4 = 16 bytes... simplified: 4*(n-1-i)
    SUB  r9, r3, r1     # r9 = n - i
    ADDI r9, r9, -1     # r9 = n - i - 1
    MUL  r8, r9, r8     # r8 = (n-i-1)*4  [byte limit for inner]

    ADDI r2, r0, 0      # j = 0

    inner_loop:
        MUL  r7, r2, r0     # r7 = j * 4  (byte offset) — but r0=0 trick won't work
        ADDI r7, r0, 0      # r7 = j * 4, we set manually below
        ADD  r7, r2, r2     # r7 = 2*j
        ADD  r7, r7, r7     # r7 = 4*j  (byte offset)

        LW   r4, 0(r7)      # r4 = arr[j]
        LW   r5, 4(r7)      # r5 = arr[j+1]

        # if arr[j] <= arr[j+1], no swap needed
        BGE  r5, r4, no_swap    # if arr[j+1] >= arr[j], skip swap

        # Swap arr[j] and arr[j+1]
        SW   r5, 0(r7)      # arr[j]   = arr[j+1]
        SW   r4, 4(r7)      # arr[j+1] = arr[j]

        no_swap:
        ADDI r2, r2, 1          # j++
        BLT  r7, r8, inner_loop # if 4*j < (n-i-1)*4, continue inner

    ADDI r1, r1, 1          # i++
    BLT  r1, r3, outer_loop # if i < n, continue outer

# Result: read sorted values into registers for inspection
LW   r20, 0(r0)    # r20 = sorted[0] = 10
LW   r21, 4(r0)    # r21 = sorted[1] = 20
LW   r22, 8(r0)    # r22 = sorted[2] = 30
LW   r23, 12(r0)   # r23 = sorted[3] = 40
LW   r24, 16(r0)   # r24 = sorted[4] = 50

HALT
