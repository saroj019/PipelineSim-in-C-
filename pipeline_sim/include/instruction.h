#pragma once
#include <string>
#include <array>
#include <cstdint>

// ── Opcodes ──────────────────────────────────────────────────────────────────
enum class Opcode {
    // Arithmetic
    ADD, SUB, MUL, AND, OR, XOR, SLL, SRL,   // R-type
    ADDI, ANDI, ORI,                           // I-type arithmetic
    // Memory
    LW, SW,                                    // Load / Store
    // Branch / Jump
    BEQ, BNE, BLT, BGE,                       // Branch
    J, JAL, JR,                                // Jump
    // Special
    NOP, HALT
};

// ── Instruction Format ───────────────────────────────────────────────────────
enum class InstrFormat { R, I, J, SPECIAL };

struct Instruction {
    Opcode      opcode   = Opcode::NOP;
    InstrFormat format   = InstrFormat::SPECIAL;

    // Register fields
    int rd = 0;   // destination
    int rs = 0;   // source 1
    int rt = 0;   // source 2

    // Immediate / offset / address
    int32_t imm  = 0;

    // Debug / disassembly
    std::string text;
    uint32_t    pc = 0;

    bool isNOP()  const { return opcode == Opcode::NOP; }
    bool isHALT() const { return opcode == Opcode::HALT; }
    bool isBranch() const {
        return opcode == Opcode::BEQ || opcode == Opcode::BNE
            || opcode == Opcode::BLT || opcode == Opcode::BGE;
    }
    bool isJump() const {
        return opcode == Opcode::J || opcode == Opcode::JAL || opcode == Opcode::JR;
    }
    bool isLoad()  const { return opcode == Opcode::LW; }
    bool isStore() const { return opcode == Opcode::SW; }
    bool isMemory() const { return isLoad() || isStore(); }
};

// ── Register File (32 general-purpose registers) ─────────────────────────────
class RegisterFile {
public:
    static constexpr int NUM_REGS = 32;

    RegisterFile() { regs_.fill(0); }

    int32_t read(int idx) const {
        if (idx == 0) return 0;   // r0 always zero
        return regs_[idx];
    }

    void write(int idx, int32_t val) {
        if (idx == 0) return;     // r0 is read-only
        regs_[idx] = val;
    }

    void dump() const;

private:
    std::array<int32_t, NUM_REGS> regs_{};
};

// ── String helpers ────────────────────────────────────────────────────────────
std::string opcodeToStr(Opcode op);
