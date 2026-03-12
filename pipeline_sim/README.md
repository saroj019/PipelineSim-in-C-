# PipelineSim — 5-Stage CPU Pipeline Simulator in C++

A cycle-accurate simulator of a classic **5-stage RISC pipeline** with full hazard
handling. Demonstrates core Computer Architecture concepts relevant to AMD GPU/CPU
microarchitecture roles.

```
IF  →  ID  →  EX  →  MEM  →  WB
```

---

## Features

| Feature | Details |
|---|---|
| **Pipeline Stages** | IF, ID, EX, MEM, WB with inter-stage latches |
| **Data Forwarding** | EX/MEM → EX and MEM/WB → EX paths |
| **Load-Use Hazard** | Detected and handled with 1-cycle stall + bubble |
| **Control Hazards** | Branch resolved in EX stage, 2-cycle flush on taken |
| **Register File** | 32 × 32-bit general-purpose registers (r0 hardwired to 0) |
| **Instruction Set** | ADD, SUB, MUL, AND, OR, XOR, SLL, SRL, ADDI, LW, SW, BEQ, BNE, BLT, BGE, J, JAL, JR, NOP, HALT |
| **Assembler** | Built-in 2-pass assembler with label support |
| **Statistics** | CPI, stalls, flushes, forwarding counts, branch stats |
| **Trace Output** | Cycle-by-cycle pipeline diagram with hazard annotations |

---

## Build & Run

```bash
# Build
make

# Run all built-in tests
./pipeline_sim

# Run your own assembly file
./pipeline_sim programs/my_program.asm
```

---

## Assembly Language

```asm
# Registers: r0 (always 0) through r31
# Comments start with #

# Arithmetic (R-type): opcode rd, rs, rt
ADD  r3, r1, r2        # r3 = r1 + r2
SUB  r3, r1, r2        # r3 = r1 - r2
MUL  r3, r1, r2        # r3 = r1 * r2
AND  r3, r1, r2        # r3 = r1 & r2
OR   r3, r1, r2        # r3 = r1 | r2
XOR  r3, r1, r2        # r3 = r1 ^ r2
SLL  r3, r1, r2        # r3 = r1 << r2
SRL  r3, r1, r2        # r3 = r1 >> r2 (logical)

# Immediate (I-type)
ADDI r1, r0, 42        # r1 = r0 + 42
ANDI r1, r2, 0xFF      # r1 = r2 & 0xFF
ORI  r1, r2, 0x0F      # r1 = r2 | 0x0F

# Memory
LW   r1, 8(r2)         # r1 = mem[r2 + 8]
SW   r1, 8(r2)         # mem[r2 + 8] = r1

# Branches (PC-relative)
BEQ  r1, r2, label     # if r1 == r2 goto label
BNE  r1, r2, label     # if r1 != r2 goto label
BLT  r1, r2, label     # if r1 <  r2 goto label
BGE  r1, r2, label     # if r1 >= r2 goto label

# Jumps
J    label             # goto label
JAL  label             # r31 = PC+8, goto label
JR   r31               # goto r31

# Special
NOP                    # no operation
HALT                   # stop simulation
```

---

## Project Structure

```
pipeline_sim/
├── include/
│   ├── instruction.h    # Opcode enum, Instruction struct, RegisterFile
│   ├── pipeline_regs.h  # IF/ID, ID/EX, EX/MEM, MEM/WB latches
│   ├── memory.h         # InstructionMemory + DataMemory
│   ├── assembler.h      # 2-pass assembler
│   └── pipeline.h       # Pipeline class, SimStats
├── src/
│   ├── instruction.cpp  # RegisterFile dump, opcode strings
│   ├── memory.cpp       # DataMemory dump
│   ├── assembler.cpp    # Assemble text → Instruction objects
│   ├── pipeline.cpp     # Full 5-stage pipeline + hazard logic
│   └── main.cpp         # Built-in test programs + CLI
├── programs/            # Put your .asm files here
└── Makefile
```

---

## Test Cases

### Test 1 — Data Forwarding
```asm
ADDI r1, r0, 10        # r1 = 10
ADDI r2, r1, 5         # uses EX/MEM→EX forward
ADD  r3, r1, r2        # uses MEM/WB→EX forward
```
**Expected:** No stalls. Forwarding paths activated.

### Test 2 — Load-Use Hazard
```asm
LW   r1, 0(r0)         # load from memory
ADD  r2, r1, r1        # immediately uses r1 → 1 stall cycle inserted
```
**Expected:** 1 stall cycle, then MEM/WB forwarding resolves the dependency.

### Test 3 — Branch / Control Hazard
```asm
ADDI r1, r0, 5
ADDI r2, r0, 5
BEQ  r1, r2, target    # taken → 2 instructions flushed
ADDI r5, r0, 99        # FLUSHED
ADDI r6, r0, 99        # FLUSHED
target:
ADDI r3, r0, 42        # resumes here
```
**Expected:** 2 pipeline flushes, r5 and r6 remain 0.

### Test 4 — Memory Load/Store
```asm
ADDI r1, r0, 100
SW   r1, 4(r0)         # store to memory
LW   r3, 4(r0)         # load it back
ADD  r5, r3, r4        # load-use stall here
```
**Expected:** Correct load/store, 1 load-use stall, r5 = r3 + r4.

---

## Sample Output

```
Cycle    1 | IF: PC=  0 | ID: ---                | EX: ---                | MEM: ---      | WB: ---
Cycle    2 | IF: PC=  4 | ID: ADDI r1, r0, 10    | EX: ---                | MEM: ---      | WB: ---
Cycle    3 | IF: PC=  8 | ID: ADDI r2, r1, 5     | EX: ADDI r1, r0, 10   | MEM: ---      | WB: ---      [FWD-A]
Cycle    4 | IF: PC= 12 | ID: ADD r3, r1, r2     | EX: ADDI r2, r1, 5    | MEM: ADDI...  | WB: ---      [FWD-B]
```

---

## Key Architecture Concepts Demonstrated

**Forwarding Unit:** Checks if EX/MEM or MEM/WB destination matches the
current instruction's source registers. Routes the most recent computed
value directly to the ALU input, avoiding stalls for most RAW hazards.

**Load-Use Hazard Detection:** Compares the LW destination register in the
ID/EX latch against the RS/RT fields of the instruction currently in IF/ID.
If a match is found, the pipeline stalls for one cycle and inserts a bubble.

**Branch Hazard:** Branches are resolved at the end of the EX stage. If
the branch is taken, the two instructions that entered IF and ID while the
branch was in EX must be flushed (turned into NOPs).

**CPI Analysis:** Ideal CPI = 1.0 (one instruction retired per cycle).
Each stall or flush adds penalty cycles. This simulator lets you measure
the exact cost of different instruction sequences.

---

## Relevance to AMD Roles

- **GPU Pipeline Understanding:** AMD RDNA/CDNA GPUs use wide SIMT pipelines
  where hazard handling is critical — same fundamental concepts, larger scale
- **ROCm Compiler Backend:** Compilers targeting AMDGPU must understand pipeline
  latency to schedule instructions optimally (avoid stalls)
- **Microarchitecture Simulation:** This project mirrors what hardware teams use
  to validate pipeline behavior before tapeout

---

## Possible Extensions
- [ ] Branch predictor (1-bit, 2-bit saturating counter)
- [ ] Out-of-order execution (Tomasulo's algorithm)
- [ ] Cache simulation (L1 I-cache, D-cache with miss penalties)
- [ ] Superscalar (2-issue pipeline)
- [ ] AMDGPU-style wavefront scheduling (SIMT lanes)
