#include "assembler.h"
#include <sstream>
#include <stdexcept>
#include <algorithm>
#include <cctype>

// ── Utilities ─────────────────────────────────────────────────────────────────
std::string Assembler::trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    size_t b = s.find_last_not_of(" \t\r\n");
    return (a == std::string::npos) ? "" : s.substr(a, b - a + 1);
}

std::string Assembler::stripComment(const std::string& s) {
    auto p = s.find('#');
    return (p == std::string::npos) ? s : s.substr(0, p);
}

std::vector<std::string> Assembler::split(const std::string& s, char delim) {
    std::vector<std::string> parts;
    std::istringstream ss(s);
    std::string tok;
    while (std::getline(ss, tok, delim)) {
        tok = trim(tok);
        if (!tok.empty()) parts.push_back(tok);
    }
    return parts;
}

int Assembler::regNum(const std::string& s) {
    std::string r = s;
    if (!r.empty() && r.back() == ',') r.pop_back();
    if (r[0] == 'r' || r[0] == 'R') return std::stoi(r.substr(1));
    throw std::runtime_error("Invalid register: " + s);
}

int32_t Assembler::parseInt(const std::string& s) {
    std::string v = s;
    if (!v.empty() && v.back() == ',') v.pop_back();
    return (int32_t)std::stol(v, nullptr, 0);
}

Opcode Assembler::strToOpcode(const std::string& s) {
    std::string u = s;
    std::transform(u.begin(), u.end(), u.begin(), ::toupper);
    if (u == "ADD")  return Opcode::ADD;
    if (u == "SUB")  return Opcode::SUB;
    if (u == "MUL")  return Opcode::MUL;
    if (u == "AND")  return Opcode::AND;
    if (u == "OR")   return Opcode::OR;
    if (u == "XOR")  return Opcode::XOR;
    if (u == "SLL")  return Opcode::SLL;
    if (u == "SRL")  return Opcode::SRL;
    if (u == "ADDI") return Opcode::ADDI;
    if (u == "ANDI") return Opcode::ANDI;
    if (u == "ORI")  return Opcode::ORI;
    if (u == "LW")   return Opcode::LW;
    if (u == "SW")   return Opcode::SW;
    if (u == "BEQ")  return Opcode::BEQ;
    if (u == "BNE")  return Opcode::BNE;
    if (u == "BLT")  return Opcode::BLT;
    if (u == "BGE")  return Opcode::BGE;
    if (u == "J")    return Opcode::J;
    if (u == "JAL")  return Opcode::JAL;
    if (u == "JR")   return Opcode::JR;
    if (u == "NOP")  return Opcode::NOP;
    if (u == "HALT") return Opcode::HALT;
    throw std::runtime_error("Unknown opcode: " + s);
}

// ── First pass: collect labels ────────────────────────────────────────────────
void Assembler::firstPass(const std::vector<std::string>& lines) {
    uint32_t pc = 0;
    for (auto& raw : lines) {
        std::string line = trim(stripComment(raw));
        if (line.empty()) continue;
        // Label?
        if (line.back() == ':') {
            labels_[line.substr(0, line.size() - 1)] = pc;
        } else {
            pc += 4;
        }
    }
}

// ── Parse one instruction line ────────────────────────────────────────────────
Instruction Assembler::parseLine(const std::string& rawLine, uint32_t pc) {
    std::string line = trim(stripComment(rawLine));
    if (line.empty() || line.back() == ':') return {};   // label or empty

    // Replace commas with spaces for easier parsing
    for (char& c : line) if (c == ',') c = ' ';

    std::istringstream ss(line);
    std::string opstr;
    ss >> opstr;

    Instruction instr;
    instr.pc   = pc;
    instr.text = trim(rawLine);
    instr.opcode = strToOpcode(opstr);

    std::string a, b, c_tok;

    switch (instr.opcode) {
        // R-type: ADD rd rs rt
        case Opcode::ADD: case Opcode::SUB: case Opcode::MUL:
        case Opcode::AND: case Opcode::OR:  case Opcode::XOR:
        case Opcode::SLL: case Opcode::SRL:
            ss >> a >> b >> c_tok;
            instr.format = InstrFormat::R;
            instr.rd = regNum(a);
            instr.rs = regNum(b);
            instr.rt = regNum(c_tok);
            break;

        // I-type: ADDI rd rs imm
        case Opcode::ADDI: case Opcode::ANDI: case Opcode::ORI:
            ss >> a >> b >> c_tok;
            instr.format = InstrFormat::I;
            instr.rd = regNum(a);
            instr.rs = regNum(b);
            instr.imm = parseInt(c_tok);
            break;

        // LW rd imm(rs)
        case Opcode::LW: {
            std::string offset_rs;
            ss >> a >> offset_rs;
            instr.format = InstrFormat::I;
            instr.rd = regNum(a);
            auto lp = offset_rs.find('(');
            auto rp = offset_rs.find(')');
            if (lp != std::string::npos) {
                instr.imm = parseInt(offset_rs.substr(0, lp));
                instr.rs  = regNum(offset_rs.substr(lp + 1, rp - lp - 1));
            } else {
                instr.imm = parseInt(offset_rs);
                instr.rs  = 0;
            }
            break;
        }

        // SW rt imm(rs)
        case Opcode::SW: {
            std::string offset_rs;
            ss >> a >> offset_rs;
            instr.format = InstrFormat::I;
            instr.rt = regNum(a);
            auto lp = offset_rs.find('(');
            auto rp = offset_rs.find(')');
            if (lp != std::string::npos) {
                instr.imm = parseInt(offset_rs.substr(0, lp));
                instr.rs  = regNum(offset_rs.substr(lp + 1, rp - lp - 1));
            } else {
                instr.imm = parseInt(offset_rs);
                instr.rs  = 0;
            }
            break;
        }

        // Branch: BEQ rs rt label/offset
        case Opcode::BEQ: case Opcode::BNE:
        case Opcode::BLT: case Opcode::BGE:
            ss >> a >> b >> c_tok;
            instr.format = InstrFormat::I;
            instr.rs = regNum(a);
            instr.rt = regNum(b);
            // Resolve label or numeric offset
            if (labels_.count(c_tok))
                instr.imm = (int32_t)labels_[c_tok] - (int32_t)(pc + 4);
            else
                instr.imm = parseInt(c_tok);
            break;

        // J / JAL: J label
        case Opcode::J: case Opcode::JAL:
            ss >> a;
            instr.format = InstrFormat::J;
            if (labels_.count(a)) instr.imm = (int32_t)labels_[a];
            else instr.imm = parseInt(a);
            if (instr.opcode == Opcode::JAL) instr.rd = 31;
            break;

        // JR rs
        case Opcode::JR:
            ss >> a;
            instr.format = InstrFormat::R;
            instr.rs = regNum(a);
            break;

        case Opcode::NOP:
        case Opcode::HALT:
            instr.format = InstrFormat::SPECIAL;
            break;

        default:
            throw std::runtime_error("Unhandled opcode in parser");
    }

    return instr;
}

uint32_t Assembler::encode(const Instruction& instr) {
    // Simple encoding: opcode(8) | rd(5) | rs(5) | rt(5) | imm(9)
    uint32_t op = (uint32_t)instr.opcode & 0xFF;
    return (op << 24) | ((instr.rd & 0x1F) << 19)
         | ((instr.rs & 0x1F) << 14) | ((instr.rt & 0x1F) << 9)
         | (instr.imm & 0x1FF);
}

Assembler::Program Assembler::assemble(const std::string& source) {
    Program prog;
    std::istringstream ss(source);
    std::string line;
    lines_.clear();
    while (std::getline(ss, line)) lines_.push_back(line);

    firstPass(lines_);

    uint32_t pc = 0;
    for (auto& raw : lines_) {
        std::string trimmed = trim(stripComment(raw));
        if (trimmed.empty() || trimmed.back() == ':') continue;
        Instruction instr = parseLine(raw, pc);
        instr.pc = pc;
        prog.instructions.push_back(instr);
        prog.binary.push_back(encode(instr));
        pc += 4;
    }
    return prog;
}
