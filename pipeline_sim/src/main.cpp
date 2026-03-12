#include <iostream>
#include <fstream>
#include <sstream>
#include "pipeline.h"
#include "assembler.h"
#include "memory.h"

// ── Built-in test programs ────────────────────────────────────────────────────

// Test 1: Data forwarding — back-to-back dependent instructions
const char* PROG_FORWARDING = R"(
# Test: Data Forwarding
# r1 = 10, r2 = r1+5 = 15, r3 = r1+r2 = 25
ADDI r1, r0, 10      # r1 = 10
ADDI r2, r1, 5       # r2 = 15  (EX/MEM → EX forward)
ADD  r3, r1, r2      # r3 = 25  (MEM/WB → EX forward)
ADDI r4, r3, 1       # r4 = 26
HALT
)";

// Test 2: Load-use hazard — LW followed immediately by dependent instruction
const char* PROG_LOAD_USE = R"(
# Test: Load-Use Hazard (1 stall cycle inserted)
# Memory[0] pre-loaded with 42
LW   r1, 0(r0)       # r1 = mem[0] = 42  (load)
ADD  r2, r1, r1      # r2 = 84  (load-use: 1 stall)
ADDI r3, r2, 8       # r3 = 92
HALT
)";

// Test 3: Branch taken — control hazard with flush
const char* PROG_BRANCH = R"(
# Test: Branch Control Hazard
ADDI r1, r0, 5       # r1 = 5
ADDI r2, r0, 5       # r2 = 5
BEQ  r1, r2, target  # branch taken → 2 flushes
ADDI r5, r0, 99      # FLUSHED (should not execute)
ADDI r6, r0, 99      # FLUSHED (should not execute)
target:
ADDI r3, r0, 42      # r3 = 42 (executes after branch)
HALT
)";

// Test 4: Loop — sum 1..5 into r10
const char* PROG_LOOP = R"(
# Test: Loop — sum = 1+2+3+4+5 = 15
ADDI r1, r0, 1       # i = 1
ADDI r2, r0, 0       # sum = 0
ADDI r3, r0, 5       # limit = 5
loop:
ADD  r2, r2, r1      # sum += i
ADDI r1, r1, 1       # i++
BLE_HACK:
BNE  r1, r3, -16     # if i != 5 goto loop  (offset = -4 instrs = -16 bytes)
ADDI r10, r2, 0      # r10 = sum = 15
HALT
)";

// Test 5: Memory load/store
const char* PROG_MEMORY = R"(
# Test: Store then Load
ADDI r1, r0, 100     # r1 = 100
SW   r1, 4(r0)       # mem[4] = 100
ADDI r2, r0, 200     # r2 = 200
SW   r2, 8(r0)       # mem[8] = 200
LW   r3, 4(r0)       # r3 = 100
LW   r4, 8(r0)       # r4 = 200
ADD  r5, r3, r4      # r5 = 300
HALT
)";

// ── Run one test ──────────────────────────────────────────────────────────────
void runTest(const std::string& name, const char* src, bool preloadMem = false) {
    std::cout << "\n" << std::string(120, '#') << "\n";
    std::cout << "  TEST: " << name << "\n";
    std::cout << std::string(120, '#') << "\n\n";

    Assembler asm_;
    auto prog = asm_.assemble(src);

    DataMemory dmem;
    if (preloadMem) dmem.preload(0, 42);   // for load-use test

    Pipeline cpu(prog, dmem, /*verbose=*/true);
    auto stats = cpu.run();
    stats.print();

    cpu.regfile().dump();
}

// ── Load from file ────────────────────────────────────────────────────────────
void runFile(const std::string& path) {
    std::ifstream f(path);
    if (!f) { std::cerr << "Cannot open: " << path << "\n"; return; }
    std::ostringstream ss;
    ss << f.rdbuf();

    Assembler asm_;
    auto prog = asm_.assemble(ss.str());
    DataMemory dmem;

    std::cout << "\nRunning: " << path << "\n";
    Pipeline cpu(prog, dmem, true);
    auto stats = cpu.run();
    stats.print();
    cpu.regfile().dump();
}

// ─────────────────────────────────────────────────────────────────────────────
int main(int argc, char* argv[]) {
    if (argc >= 2) {
        runFile(argv[1]);
        return 0;
    }

    // Run all built-in tests
    runTest("Data Forwarding",   PROG_FORWARDING);
    runTest("Load-Use Hazard",   PROG_LOAD_USE, /*preloadMem=*/true);
    runTest("Branch / Flush",    PROG_BRANCH);
    runTest("Memory Load/Store", PROG_MEMORY);

    std::cout << "\nAll tests complete.\n";
    return 0;
}
