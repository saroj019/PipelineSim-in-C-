#include "pipeline.h"
#include <iostream>
#include <iomanip>
#include <sstream>

// ─────────────────────────────────────────────────────────────────────────────
Pipeline::Pipeline(const Assembler::Program& prog, DataMemory& dmem, bool verbose)
    : imem_(prog.instructions), dmem_(dmem), verbose_(verbose) {}

// ─────────────────────────────────────────────────────────────────────────────
//  ALU
// ─────────────────────────────────────────────────────────────────────────────
int32_t Pipeline::alu(Opcode op, int32_t a, int32_t b) {
    switch (op) {
        case Opcode::ADD: case Opcode::ADDI: case Opcode::LW:
        case Opcode::SW:  case Opcode::JAL:
            return a + b;
        case Opcode::SUB:  return a - b;
        case Opcode::MUL:  return a * b;
        case Opcode::AND: case Opcode::ANDI: return a & b;
        case Opcode::OR:  case Opcode::ORI:  return a | b;
        case Opcode::XOR:  return a ^ b;
        case Opcode::SLL:  return a << b;
        case Opcode::SRL:  return (int32_t)((uint32_t)a >> b);
        case Opcode::BEQ:  return (a == b) ? 1 : 0;
        case Opcode::BNE:  return (a != b) ? 1 : 0;
        case Opcode::BLT:  return (a <  b) ? 1 : 0;
        case Opcode::BGE:  return (a >= b) ? 1 : 0;
        default: return 0;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Set control signals based on opcode
// ─────────────────────────────────────────────────────────────────────────────
void Pipeline::setControlSignals(ID_EX_Latch& l) {
    Opcode op = l.instr.opcode;
    l.reg_write  = (op != Opcode::SW && op != Opcode::BEQ && op != Opcode::BNE
                 && op != Opcode::BLT && op != Opcode::BGE
                 && op != Opcode::J   && op != Opcode::NOP && op != Opcode::HALT
                 && op != Opcode::JR);
    l.mem_read   = (op == Opcode::LW);
    l.mem_write  = (op == Opcode::SW);
    l.mem_to_reg = (op == Opcode::LW);
    l.alu_src    = (op == Opcode::ADDI || op == Opcode::ANDI || op == Opcode::ORI
                 || op == Opcode::LW   || op == Opcode::SW);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Forwarding unit
// ─────────────────────────────────────────────────────────────────────────────
ForwardSrc Pipeline::forwardA() {
    int rs = id_ex_.instr.rs;
    if (ex_mem_.valid && ex_mem_.reg_write && ex_mem_.dst_reg != 0 && ex_mem_.dst_reg == rs)
        return ForwardSrc::EX_MEM;
    if (mem_wb_.valid && mem_wb_.reg_write && mem_wb_.dst_reg != 0 && mem_wb_.dst_reg == rs)
        return ForwardSrc::MEM_WB;
    return ForwardSrc::NONE;
}

ForwardSrc Pipeline::forwardB() {
    int rt = id_ex_.instr.rt;
    if (ex_mem_.valid && ex_mem_.reg_write && ex_mem_.dst_reg != 0 && ex_mem_.dst_reg == rt)
        return ForwardSrc::EX_MEM;
    if (mem_wb_.valid && mem_wb_.reg_write && mem_wb_.dst_reg != 0 && mem_wb_.dst_reg == rt)
        return ForwardSrc::MEM_WB;
    return ForwardSrc::NONE;
}

int32_t Pipeline::resolveForward(ForwardSrc src, int32_t original) {
    if (src == ForwardSrc::EX_MEM) return ex_mem_.alu_result;
    if (src == ForwardSrc::MEM_WB)
        return mem_wb_.mem_to_reg ? mem_wb_.mem_data : mem_wb_.alu_result;
    return original;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Hazard detection
// ─────────────────────────────────────────────────────────────────────────────
HazardType Pipeline::detectHazard() {
    // Load-use hazard: LW in EX, consumer in ID
    if (id_ex_.mem_read && id_ex_.valid) {
        int lt = id_ex_.dst_reg;
        auto& dec = if_id_.instr;
        if (lt != 0 && (lt == dec.rs || lt == dec.rt))
            return HazardType::DATA_RAW;
    }
    return HazardType::NONE;
}

// ─────────────────────────────────────────────────────────────────────────────
//  WB Stage
// ─────────────────────────────────────────────────────────────────────────────
void Pipeline::stageWB() {
    if (!mem_wb_.valid) return;
    if (mem_wb_.reg_write && mem_wb_.dst_reg != 0) {
        int32_t val = mem_wb_.mem_to_reg ? mem_wb_.mem_data : mem_wb_.alu_result;
        regs_.write(mem_wb_.dst_reg, val);
    }
    if (!mem_wb_.instr.isNOP() && !mem_wb_.instr.isHALT())
        stats_.instructions++;
}

// ─────────────────────────────────────────────────────────────────────────────
//  MEM Stage
// ─────────────────────────────────────────────────────────────────────────────
void Pipeline::stageMEM() {
    MEM_WB_Latch next{};
    if (!ex_mem_.valid) { mem_wb_ = next; return; }

    next.valid     = true;
    next.instr     = ex_mem_.instr;
    next.dst_reg   = ex_mem_.dst_reg;
    next.reg_write = ex_mem_.reg_write;
    next.mem_to_reg= ex_mem_.mem_to_reg;
    next.alu_result= ex_mem_.alu_result;

    if (ex_mem_.mem_read) {
        next.mem_data = dmem_.load((uint32_t)ex_mem_.alu_result);
        stats_.loads++;
    }
    if (ex_mem_.mem_write) {
        dmem_.store((uint32_t)ex_mem_.alu_result, ex_mem_.rt_val);
        stats_.stores++;
    }

    mem_wb_ = next;
}

// ─────────────────────────────────────────────────────────────────────────────
//  EX Stage
// ─────────────────────────────────────────────────────────────────────────────
void Pipeline::stageEX() {
    EX_MEM_Latch next{};
    if (!id_ex_.valid) { ex_mem_ = next; return; }

    next.valid     = true;
    next.instr     = id_ex_.instr;
    next.pc        = id_ex_.pc;
    next.dst_reg   = id_ex_.dst_reg;
    next.reg_write = id_ex_.reg_write;
    next.mem_read  = id_ex_.mem_read;
    next.mem_write = id_ex_.mem_write;
    next.mem_to_reg= id_ex_.mem_to_reg;

    // Forwarding
    ForwardSrc fwdA = forwardA();
    ForwardSrc fwdB = forwardB();
    if (fwdA != ForwardSrc::NONE) stats_.forwards_ex_mem += (fwdA == ForwardSrc::EX_MEM);
    if (fwdA != ForwardSrc::NONE) stats_.forwards_mem_wb += (fwdA == ForwardSrc::MEM_WB);
    if (fwdB != ForwardSrc::NONE) stats_.forwards_ex_mem += (fwdB == ForwardSrc::EX_MEM);
    if (fwdB != ForwardSrc::NONE) stats_.forwards_mem_wb += (fwdB == ForwardSrc::MEM_WB);

    int32_t a = resolveForward(fwdA, id_ex_.rs_val);
    int32_t b_reg = resolveForward(fwdB, id_ex_.rt_val);
    int32_t b = id_ex_.alu_src ? id_ex_.imm : b_reg;

    Opcode op = id_ex_.instr.opcode;

    // Branch / Jump resolution
    if (id_ex_.instr.isBranch()) {
        stats_.branches++;
        int32_t cond = alu(op, a, b_reg);
        if (cond) {
            next.branch_taken  = true;
            next.branch_target = id_ex_.pc + 4 + id_ex_.imm;
            stats_.branches_taken++;
        }
        next.alu_result = cond;
        next.reg_write  = false;
    } else if (op == Opcode::J || op == Opcode::JAL) {
        next.branch_taken  = true;
        next.branch_target = (uint32_t)id_ex_.imm;
        if (op == Opcode::JAL) {
            next.alu_result = id_ex_.pc + 8;  // return address
            next.reg_write  = true;
        }
    } else if (op == Opcode::JR) {
        next.branch_taken  = true;
        next.branch_target = (uint32_t)a;
    } else {
        next.alu_result = alu(op, a, b);
    }

    next.rt_val = b_reg;   // for SW
    ex_mem_ = next;
}

// ─────────────────────────────────────────────────────────────────────────────
//  ID Stage
// ─────────────────────────────────────────────────────────────────────────────
void Pipeline::stageID() {
    if (stall_) {
        // Insert NOP bubble into EX latch; keep IF/ID frozen (stageIF also won't advance)
        id_ex_.flush();
        return;
    }
    if (!if_id_.valid) {
        id_ex_.flush();
        return;
    }

    ID_EX_Latch next{};
    next.valid   = true;
    next.instr   = if_id_.instr;
    next.pc      = if_id_.pc;
    next.imm     = if_id_.instr.imm;

    next.rs_val  = regs_.read(if_id_.instr.rs);
    next.rt_val  = regs_.read(if_id_.instr.rt);

    // Destination register
    if (if_id_.instr.format == InstrFormat::R)
        next.dst_reg = if_id_.instr.rd;
    else
        next.dst_reg = if_id_.instr.rd;   // also rd for I-type

    setControlSignals(next);
    id_ex_ = next;
}

// ─────────────────────────────────────────────────────────────────────────────
//  IF Stage
// ─────────────────────────────────────────────────────────────────────────────
void Pipeline::stageIF() {
    if (stall_) return;   // PC frozen during stall

    if (flush_) {
        if_id_.flush();
        return;
    }

    uint32_t idx = pc_ / 4;
    if (idx >= imem_.size()) {
        if_id_.valid = false;
        return;
    }

    if_id_.instr = imem_[idx];
    if_id_.pc    = pc_;
    if_id_.valid = true;

    if (imem_[idx].isHALT()) {
        halted_ = true;
        if_id_.valid = false;
        return;
    }

    pc_ += 4;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Fetch decoded instruction by PC
// ─────────────────────────────────────────────────────────────────────────────
Instruction Pipeline::fetchDecoded(uint32_t pc) const {
    uint32_t idx = pc / 4;
    if (idx < imem_.size()) return imem_[idx];
    return {};
}

// ─────────────────────────────────────────────────────────────────────────────
//  Print one cycle row
// ─────────────────────────────────────────────────────────────────────────────
void Pipeline::printCycle(const CycleStats& cs) const {
    std::cout << "Cycle " << std::setw(4) << cs.cycle << " | "
              << "IF: PC=" << std::setw(3) << cs.if_pc << " | "
              << "ID: " << std::setw(18) << cs.id_instr << " | "
              << "EX: " << std::setw(18) << cs.ex_instr << " | "
              << "MEM: " << std::setw(18) << cs.mem_instr << " | "
              << "WB: " << std::setw(18) << cs.wb_instr;
    if (cs.stall) std::cout << "  [STALL]";
    if (cs.flush) std::cout << "  [FLUSH]";
    if (cs.fwd_a != ForwardSrc::NONE) std::cout << "  [FWD-A]";
    if (cs.fwd_b != ForwardSrc::NONE) std::cout << "  [FWD-B]";
    std::cout << "\n";
}

// ─────────────────────────────────────────────────────────────────────────────
//  Single clock tick  (stages execute in reverse order: WB first, IF last)
// ─────────────────────────────────────────────────────────────────────────────
bool Pipeline::tick() {
    cycle_++;
    stats_.total_cycles++;

    // Capture state for trace BEFORE updates
    CycleStats cs;
    cs.cycle     = cycle_;
    cs.if_pc     = pc_;
    cs.id_instr  = if_id_.valid  ? if_id_.instr.text  : "---";
    cs.ex_instr  = id_ex_.valid  ? id_ex_.instr.text  : "---";
    cs.mem_instr = ex_mem_.valid ? ex_mem_.instr.text : "---";
    cs.wb_instr  = mem_wb_.valid ? mem_wb_.instr.text : "---";

    // ── Hazard detection ──
    HazardType hazard = detectHazard();
    stall_ = (hazard == HazardType::DATA_RAW);
    if (stall_) { stats_.stalls++; stats_.data_hazards++; cs.stall = true; }

    // ── Stages (WB→MEM→EX→ID→IF) ──
    stageWB();
    stageMEM();

    // Branch flush: check AFTER MEM in case branch resolved in EX last cycle
    flush_ = false;
    if (ex_mem_.valid && ex_mem_.branch_taken) {
        pc_    = ex_mem_.branch_target;
        flush_ = true;
        if_id_.flush();
        id_ex_.flush();
        stats_.flushes += 2;
        stats_.control_hazards++;
        cs.flush = true;
    }

    cs.fwd_a = forwardA();
    cs.fwd_b = forwardB();

    stageEX();
    stageID();
    stageIF();

    if (verbose_) printCycle(cs);

    // Done when pipeline drains after HALT or PC runs off end of program
    bool pipeline_empty = !if_id_.valid && !id_ex_.valid && !ex_mem_.valid && !mem_wb_.valid;
    if (halted_ && pipeline_empty) return false;

    // Safety: if PC has gone past program and pipeline is empty
    if (pc_ / 4 >= imem_.size() && pipeline_empty) return false;

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Run
// ─────────────────────────────────────────────────────────────────────────────
SimStats Pipeline::run(uint64_t max_cycles) {
    if (verbose_) {
        std::cout << std::string(120, '=') << "\n";
        std::cout << "  5-Stage Pipeline Simulation\n";
        std::cout << std::string(120, '=') << "\n";
        std::cout << std::left
                  << std::setw(12) << "Cycle"
                  << std::setw(14) << "IF"
                  << std::setw(24) << "ID"
                  << std::setw(24) << "EX"
                  << std::setw(24) << "MEM"
                  << std::setw(24) << "WB"
                  << "\n"
                  << std::string(120, '-') << "\n";
    }

    while (tick() && stats_.total_cycles < max_cycles) {}

    if (verbose_) std::cout << std::string(120, '-') << "\n";
    return stats_;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Statistics report
// ─────────────────────────────────────────────────────────────────────────────
void SimStats::print() const {
    std::cout << "\n" << std::string(50, '=') << "\n";
    std::cout << "  Pipeline Simulation Statistics\n";
    std::cout << std::string(50, '=') << "\n";
    std::cout << std::left << std::setw(30) << "  Total Cycles:"      << total_cycles    << "\n";
    std::cout << std::setw(30) << "  Instructions Retired:"           << instructions    << "\n";
    std::cout << std::setw(30) << "  CPI (Cycles Per Instr):"         << std::fixed << std::setprecision(2) << cpi() << "\n";
    std::cout << std::setw(30) << "  Stall Cycles:"                   << stalls          << "\n";
    std::cout << std::setw(30) << "  Pipeline Flushes:"               << flushes         << "\n";
    std::cout << std::setw(30) << "  Data Hazards (RAW):"             << data_hazards    << "\n";
    std::cout << std::setw(30) << "  Control Hazards:"                << control_hazards << "\n";
    std::cout << std::setw(30) << "  Forwardings (EX/MEM→EX):"        << forwards_ex_mem << "\n";
    std::cout << std::setw(30) << "  Forwardings (MEM/WB→EX):"        << forwards_mem_wb << "\n";
    std::cout << std::setw(30) << "  Load Instructions:"              << loads           << "\n";
    std::cout << std::setw(30) << "  Store Instructions:"             << stores          << "\n";
    std::cout << std::setw(30) << "  Branches:"                       << branches        << "\n";
    std::cout << std::setw(30) << "  Branches Taken:"                 << branches_taken  << "\n";
    std::cout << std::string(50, '=') << "\n";
}
