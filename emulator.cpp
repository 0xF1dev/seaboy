#include <vector>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include "emulator.h"

constexpr uint8_t NINTENDO_LOGO[] = {
    0xCE, 0xED, 0x66, 0x66, 0xCC, 0x0D, 0x00, 0x0B, 0x03, 0x73, 0x00, 0x83, 0x00, 0x0C, 0x00, 0x0D, 0x00, 0x08, 0x11,
    0x1F, 0x88, 0x89, 0x00, 0x0E, 0xDC, 0xCC, 0x6E, 0xE6, 0xDD, 0xDD, 0xD9, 0x99, 0xBB, 0xBB, 0x67, 0x63, 0x6E, 0x0E,
    0xEC, 0xCC, 0xDD, 0xDC, 0x99, 0x9F, 0xBB, 0xB9, 0x33, 0x3E
};

bool Emulator::loadCartridge(const std::string &path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        std::cout << "Could not open file " << path << std::endl;
        return false;
    }

    const std::streamsize fileSize = file.tellg();
    file.seekg(0, std::ios::beg);

    cartridge.resize(fileSize);

    if (!file.read(reinterpret_cast<char *>(cartridge.data()), fileSize)) {
        std::cout << "Could not read file " << path << std::endl;
        return false;
    }

    // check nintendo logo
    for (uint8_t i = 0; i <= 0x133 - 0x104; i++) {
        if (cartridge[i + 0x104] != NINTENDO_LOGO[i]) {
            std::cout << "Invalid cartridge: Nintendo check failed." << std::endl;
        }
    }

    // calculate checksum
    uint8_t checksum = 0;
    for (uint16_t address = 0x134; address <= 0x14C; address++) {
        checksum = checksum - cartridge[address] - 1;
    }

    if ((checksum & 0xFF) != cartridge[0x14D]) {
        std::cout << "Invalid cartridge: Checksum check failed." << std::endl;
    }

    // get title
    std::string rom_title(cartridge.begin() + 0x134, cartridge.begin() + 0x142);
    if (const size_t null_pos = rom_title.find('\0'); null_pos != std::string::npos) {
        rom_title.resize(null_pos);
    }
    title = rom_title;

    std::cout << "Cartridge loaded: " << path << std::endl;

    return true;
}

void Emulator::step() {
    const uint8_t cycles = stepInstr();

    // timer logic
    const uint16_t old_clock = clock;
    clock += cycles;

    uint16_t timer_mask{};
    switch (tac & 0x03) {
        case 0b00: timer_mask = (1 << 9); break; // 4096 hz
        case 0b01: timer_mask = (1 << 3); break; // 262144 hz
        case 0b10: timer_mask = (1 << 5); break; // 65536 hz
        case 0b11: timer_mask = (1 << 7); break; // 16384 hz
        default: {};
    }
    const bool old_bit = (old_clock & timer_mask) && (tac & 0x04) != 0;
    const bool new_bit = (clock & timer_mask) && (tac & 0x04) != 0;
    if (old_bit == true && new_bit == false) {
        tima++;
        if (tima > 0xFF) {
            tima = tma;
            interrupt(2);
        }
    }

    ppu.step(cycles);
}

uint8_t Emulator::stepInstr() {
    // dont look at this garbage pls

    uint8_t interrupts = read(0xFFFF) & read(0xFF0F) & 0x1F;

    if (halt && interrupts != 0) {
        halt = false;
    }

    if (ime && interrupts != 0) {
        ime = false;

        for (int bit = 0; bit < 5; bit++) {
            if (interrupts & (1 << bit)) {
                uint8_t if_r = read(0xFF0F);
                write(0xFF0F, if_r & ~(1 << bit));

                sp -= 1;
                write(sp, pc);

                pc = 0x0040 + (bit * 0x0008);

                return 20;
            }
        }
    }

    if (halt_bug) {
        temp_pc = pc;
        trigger = true;
        halt_bug = false;
    }

    if (!halt) {
        std::cout << "INSTRUCTION " + std::to_string(pc) << std::endl;

        switch (read(pc)) {
            // NOP
            case 0x00: {
                pc++;
                return 1;
            }

            // JP a16
            case 0xC3: {
                uint16_t addr = read(pc + 2);
                addr <<= 8;
                addr += read(pc + 1);
                std::cout << "Jump to address " << addr << std::endl;
                pc = addr;
                return 3;
            }

            // LD BC, n16
            case 0x01: {
                reg_b = read(pc + 2);
                reg_c = read(pc + 1);
                pc += 3;
                return 12;
            }

            // LD [BC], A
            case 0x02: {
                write(getBc(), reg_a);
                pc++;
                return 8;
            }

            // INC BC
            case 0x03: {
                uint16_t bc = getBc();
                bc++;
                reg_b = (bc >> 8) & 0xFF;
                reg_c = bc & 0xFF;
                pc++;
                return 8;
            }

            // INC B
            case 0x04: {
                const uint8_t old_b = reg_b;
                reg_b++;

                setZ(reg_b == 0);
                setN(false);
                setH((old_b & 0x0F) == 0x0F);
                pc++;
                return 4;
            }

            // DEC B
            case 0x05: {
                const uint8_t old_b = reg_b;
                reg_b--;

                setZ(reg_b == 0);
                setN(true);
                setH((old_b & 0x0F) == 0x0F);
                pc++;
                return 4;
            }

            // LD B, n8
            case 0x06: {
                reg_b = read(pc + 1);
                pc += 2;
                return 8;
            }

            // RLCA
            case 0x07: {
                setC((reg_a >> 7) & 1);
                reg_a = std::rotl(reg_a, 1);
                setZ(false);
                setN(false);
                setH(false);
                pc++;
                return 4;
            }

            // LD [a16], SP
            case 0x08: {
                uint16_t addr = read(pc + 2);
                addr <<= 8;
                addr += read(pc + 1);
                write(addr, sp & 0xFF);
                write(addr + 1, (sp >> 8) & 0xFF);
                pc += 3;
                return 20;
            }

            // ADD HL, BC
            case 0x09: {
                const uint16_t old_hl = getHl();
                const uint16_t old_bc = getBc();

                const uint32_t result = static_cast<uint32_t>(old_hl) + static_cast<uint32_t>(old_bc);

                reg_h = (result >> 8) & 0xFF;
                reg_l = result & 0xFF;

                pc++;
                return 8;
            }

            // LD A, [BC]
            case 0x0A: {
                reg_a = read(getBc());
                pc++;
                return 8;
            }

            // DEC BC
            case 0x0B: {
                uint16_t bc = getBc();
                bc--;
                reg_b = (bc >> 8) & 0xFF;
                reg_c = bc & 0xFF;
                pc++;
                return 8;
            }

            // INC C
            case 0x0C: {
                const uint8_t old_c = reg_c;
                reg_c++;

                setZ(reg_c == 0);
                setN(false);
                setH((old_c & 0x0F) == 0x0F);
                pc++;
                return 4;
            }

            // DEC C
            case 0x0D: {
                const uint8_t old_c = reg_c;
                reg_c--;

                setZ(reg_c == 0);
                setN(true);
                setH((old_c & 0x0F) == 0x0F);
                pc++;
                return 4;
            }

            // LD C, n8
            case 0x0E: {
                reg_c = read(pc + 1);
                pc += 2;
                return 8;
            }

            // RLCA
            case 0x0F: {
                setC((reg_a >> 7) & 1);
                reg_a = std::rotr(reg_a, 1);
                setZ(false);
                setN(false);
                setH(false);
                pc++;
                return 4;
            }

            // STOP n8
            case 0x10: {
                notImplemented("STOP");
                pc += 2;
                return 0;
            }

            // LD DE, n16
            case 0x11: {
                reg_d = read(pc + 2);
                reg_e = read(pc + 1);
                pc += 3;
                return 12;
            }

            // LD [DE], A
            case 0x12: {
                write(getDe(), reg_a);
                pc++;
                return 8;
            }

            // INC DE
            case 0x13: {
                uint16_t de = getBc();
                de++;
                reg_d = (de >> 8) & 0xFF;
                reg_e = de & 0xFF;
                pc++;
                return 8;
            }

            // INC D
            case 0x14: {
                const uint8_t old_d = reg_d;
                reg_d++;

                setZ(reg_d == 0);
                setN(false);
                setH((old_d & 0x0F) == 0x0F);
                pc++;
                return 4;
            }

            // DEC D
            case 0x15: {
                const uint8_t old_d = reg_d;
                reg_d--;

                setZ(reg_d == 0);
                setN(true);
                setH((old_d & 0x0F) == 0x0F);
                pc++;
                return 4;
            }

            // LD D, n8
            case 0x16: {
                reg_d = read(pc + 1);
                pc += 2;
                return 8;
            }

            // RLA
            case 0x17: {
                const bool carry = (reg_a & 0b10000000) != 0;
                reg_a <<= 1;
                reg_a |= getC();
                setC(carry);
                setZ(false);
                setH(false);
                setN(false);
                pc++;
                return 4;
            }

            // JR e8
            case 0x18: {
                pc += read(pc + 1);
                return 12;
            }

            // ADD HL, DE
            case 0x19: {
                const uint16_t old_hl = getHl();
                const uint16_t old_de = getDe();

                const uint32_t result = static_cast<uint32_t>(old_hl) + static_cast<uint32_t>(old_de);

                reg_h = (result >> 8) & 0xFF;
                reg_l = result & 0xFF;

                pc++;
                return 8;
            }

            // LD A, [DE]
            case 0x1A: {
                reg_a = read(getDe());
                pc++;
                return 8;
            }

            // DEC DE
            case 0x1B: {
                uint16_t de = getDe();
                de--;
                reg_d = (de >> 8) & 0xFF;
                reg_e = de & 0xFF;
                pc++;
                return 8;
            }

            // INC E
            case 0x1C: {
                const uint8_t old_e = reg_e;
                reg_e++;

                setZ(reg_e == 0);
                setN(false);
                setH((old_e & 0x0F) == 0x0F);
                pc++;
                return 4;
            }

            // DEC E
            case 0x1D: {
                const uint8_t old_e = reg_e;
                reg_e--;

                setZ(reg_e == 0);
                setN(true);
                setH((old_e & 0x0F) == 0x0F);
                pc++;
                return 4;
            }

            // LD E, n8
            case 0x1E: {
                reg_e = read(pc + 1);
                pc += 2;
                return 8;
            }

            // RRA
            case 0x1F: {
                const bool carry = (reg_a & 0b10000000) != 0;
                reg_a >>= 1;
                reg_a |= getC();
                setC(carry);
                setZ(false);
                setH(false);
                setN(false);
                pc++;
                return 4;
            }

            // JR NZ, e8
            case 0x20: {
                if (!getZ()) {
                    pc += read(pc + 1);
                    return 12;
                }
                pc += 2;
                return 8;
            }

            // LD HL, n16
            case 0x21: {
                reg_h = read(pc + 2);
                reg_l = read(pc + 1);
                pc += 3;
                return 12;
            }

            // LD [HL+], A
            case 0x22: {
                uint16_t hl = getHl();
                write(hl, reg_a);
                hl++;
                reg_h = (hl >> 8) & 0xFF;
                reg_l = hl & 0xFF;
                pc++;
                return 8;
            }

            // INC HL
            case 0x23: {
                uint16_t hl = getHl();
                hl++;
                reg_h = (hl >> 8) & 0xFF;
                reg_l = hl & 0xFF;
                pc++;
                return 8;
            }

            // INC H
            case 0x24: {
                const uint8_t old_h = reg_h;
                reg_h++;

                setZ(reg_h == 0);
                setN(false);
                setH((old_h & 0x0F) == 0x0F);
                pc++;
                return 4;
            }

            // DEC H
            case 0x25: {
                const uint8_t old_h = reg_h;
                reg_h--;

                setZ(reg_h == 0);
                setN(true);
                setH((old_h & 0x0F) == 0x0F);
                pc++;
                return 4;
            }

            // LD H, n8
            case 0x26: {
                reg_h = read(pc + 1);
                pc += 2;
                return 8;
            }

            // DAA
            case 0x27: {
                bool set_carry = false;

                if (!getN()) {
                    if (getH() || (reg_a & 0x0F) > 0x09) {
                        reg_a += 0x06;
                    }
                    if (getC() || reg_a > 0x99) {
                        reg_a += 0x60;
                        set_carry = true;
                    }
                } else {
                    if (getH()) {
                        reg_a -= 0x06;
                    }
                    if (getC()) {
                        reg_a -= 0x60;
                    }
                }

                setZ(reg_a == 0);
                setH(false);
                if (set_carry) {
                    setC(true);
                }

                pc++;
                return 4;
            }

            // JR Z, e8
            case 0x28: {
                if (getZ()) {
                    pc += read(pc + 1);
                    return 12;
                }
                pc += 2;
                return 8;
            }

            // ADD HL, HL
            case 0x29: {
                const uint16_t old_hl = getHl();

                const uint32_t result = static_cast<uint32_t>(old_hl) + static_cast<uint32_t>(old_hl);

                reg_h = (result >> 8) & 0xFF;
                reg_l = result & 0xFF;

                pc++;
                return 8;
            }

            // LD A, [HL+]
            case 0x2A: {
                uint8_t hl = getHl();
                reg_a = read(hl);
                hl++;
                reg_h = (hl >> 8) & 0xFF;
                reg_l = hl & 0xFF;
                pc++;
                return 8;
            }

            // DEC HL
            case 0x2B: {
                uint16_t hl = getHl();
                hl--;
                reg_h = (hl >> 8) & 0xFF;
                reg_l = hl & 0xFF;
                pc++;
                return 8;
            }

            // INC L
            case 0x2C: {
                const uint8_t old_l = reg_l;
                reg_l++;

                setZ(reg_l == 0);
                setN(false);
                setH((old_l & 0x0F) == 0x0F);
                pc++;
                return 4;
            }

            // DEC L
            case 0x2D: {
                const uint8_t old_l = reg_l;
                reg_l--;

                setZ(reg_l == 0);
                setN(true);
                setH((old_l & 0x0F) == 0x0F);
                pc++;
                return 4;
            }

            // LD L, n8
            case 0x2E: {
                reg_l = read(pc + 1);
                pc += 2;
                return 8;
            }

            // CPL
            case 0x2F: {
                reg_a = ~reg_a;
                setN(true);
                setH(true);
                pc++;
                return 4;
            }

            // JR NC, e8
            case 0x30: {
                if (!getC()) {
                    pc += read(pc + 1);
                    return 12;
                }
                pc += 2;
                return 8;
            }

            // LD SP, n16
            case 0x31: {
                uint16_t addr = read(pc + 2);
                addr <<= 8;
                addr += read(pc + 1);
                sp = addr;
                pc += 3;
                return 12;
            }

            // LD [HL-], A
            case 0x32: {
                uint16_t hl = getHl();
                write(hl, reg_a);
                hl--;
                reg_h = (hl >> 8) & 0xFF;
                reg_l = hl & 0xFF;
                pc++;
                return 8;
            }

            // INC SP
            case 0x33: {
                sp++;
                pc++;
                return 8;
            }

            // INC [HL]
            case 0x34: {
                const uint8_t old = read(getHl());
                const uint8_t new_val = old + 1;
                write(getHl(), new_val);

                setZ(new_val == 0);
                setN(false);
                setH((old & 0x0F) == 0x0F);
                pc++;
                return 12;
            }

            // DEC [HL]
            case 0x35: {
                const uint8_t old = read(getHl());
                const uint8_t new_val = old + 1;
                write(getHl(), new_val);

                setZ(new_val == 0);
                setN(true);
                setH((old & 0x0F) == 0x0F);
                pc++;
                return 12;
            }

            // LD [HL], n8
            case 0x36: {
                write(getHl(), read(pc + 1));
                pc += 2;
                return 12;
            }

            // SCF
            case 0x37: {
                setC(true);
                setN(false);
                setH(false);
                pc++;
                return 4;
            }

            // JR C, e8
            case 0x38: {
                if (getC()) {
                    pc += read(pc + 1);
                    return 12;
                }
                pc += 2;
                return 8;
            }

            // ADD HL, SP
            case 0x39: {
                const uint16_t old_hl = getHl();

                const uint32_t result = static_cast<uint32_t>(old_hl) + static_cast<uint32_t>(sp);

                reg_h = (result >> 8) & 0xFF;
                reg_l = result & 0xFF;

                pc++;
                return 8;
            }

            // LD A, [HL-]
            case 0x3A: {
                uint8_t hl = getHl();
                reg_a = read(hl);
                hl--;
                reg_h = (hl >> 8) & 0xFF;
                reg_l = hl & 0xFF;
                pc++;
                return 8;
            }

            // DEC SP
            case 0x3B: {
                sp--;
                pc++;
                return 8;
            }

            // INC A
            case 0x3C: {
                const uint8_t old_a = reg_a;
                reg_a++;

                setZ(reg_a == 0);
                setN(false);
                setH((old_a & 0x0F) == 0x0F);
                pc++;
                return 4;
            }

            // DEC A
            case 0x3D: {
                const uint8_t old_a = reg_a;
                reg_a--;

                setZ(reg_a == 0);
                setN(true);
                setH((old_a & 0x0F) == 0x0F);
                pc++;
                return 4;
            }

            // LD A, n8
            case 0x3E: {
                reg_a = read(pc + 1);
                pc += 2;
                return 8;
            }

            // CCL
            case 0x3F: {
                setC(~getC());
                setN(false);
                setH(false);
                pc++;
                return 4;
            }

            // LD B, B
            case 0x40: {
                // not needed
                // reg_b = reg_b;
                pc++;
                return 4;
            }

            // LD B, C
            case 0x41: {
                reg_b = reg_c;
                pc++;
                return 4;
            }

            // LD B, D
            case 0x42: {
                reg_b = reg_d;
                pc++;
                return 4;
            }

            // LD B, E
            case 0x43: {
                reg_b = reg_e;
                pc++;
                return 4;
            }

            // LD B, H
            case 0x44: {
                reg_b = reg_h;
                pc++;
                return 4;
            }

            // LD B, L
            case 0x45: {
                reg_b = reg_l;
                pc++;
                return 4;
            }

            // LD B, [HL]
            case 0x46: {
                reg_b = read(getHl());
                pc++;
                return 8;
            }

            // LD B, A
            case 0x47: {
                reg_b = reg_a;
                pc++;
                return 4;
            }

            // LD C, B
            case 0x48: {
                reg_c = reg_b;
                pc++;
                return 4;
            }

            // LD C, C
            case 0x49: {
                // not needed
                // reg_c = reg_c;
                pc++;
                return 4;
            }

            // LD C, D
            case 0x4A: {
                reg_c = reg_d;
                pc++;
                return 4;
            }

            // LD C, E
            case 0x4B: {
                reg_c = reg_e;
                pc++;
                return 4;
            }

            // LD C, H
            case 0x4C: {
                reg_c = reg_h;
                pc++;
                return 4;
            }

            // LD C, L
            case 0x4D: {
                reg_c = reg_l;
                pc++;
                return 4;
            }

            // LD C, [HL]
            case 0x4E: {
                reg_c = read(getHl());
                pc++;
                return 8;
            }

            // LD C, A
            case 0x4F: {
                reg_c = reg_a;
                pc++;
                return 4;
            }

            // LD D, B
            case 0x50: {
                reg_d = reg_b;
                pc++;
                return 4;
            }

            // LD D, C
            case 0x51: {
                reg_d = reg_c;
                pc++;
                return 4;
            }

            // LD D, D
            case 0x52: {
                // not needed
                // reg_d = reg_d;
                pc++;
                return 4;
            }

            // LD D, E
            case 0x53: {
                reg_d = reg_e;
                pc++;
                return 4;
            }

            // LD D, H
            case 0x54: {
                reg_d = reg_h;
                pc++;
                return 4;
            }

            // LD D, L
            case 0x55: {
                reg_d = reg_l;
                pc++;
                return 4;
            }

            // LD D, [HL]
            case 0x56: {
                reg_d = read(getHl());
                pc++;
                return 8;
            }

            // LD D, A
            case 0x57: {
                reg_d = reg_a;
                pc++;
                return 4;
            }

            // LD E, B
            case 0x58: {
                reg_e = reg_b;
                pc++;
                return 4;
            }

            // LD E, C
            case 0x59: {
                reg_e = reg_c;
                pc++;
                return 4;
            }

            // LD E, D
            case 0x5A: {
                reg_e = reg_d;
                pc++;
                return 4;
            }

            // LD E, E
            case 0x5B: {
                // not needed
                // reg_e = reg_b;
                pc++;
                return 4;
            }

            // LD E, H
            case 0x5C: {
                reg_e = reg_h;
                pc++;
                return 4;
            }

            // LD E, L
            case 0x5D: {
                reg_e = reg_l;
                pc++;
                return 4;
            }

            // LD E, [HL]
            case 0x5E: {
                reg_e = read(getHl());
                pc++;
                return 8;
            }

            // LD E, A
            case 0x5F: {
                reg_e = reg_a;
                pc++;
                return 4;
            }

            // LD H, B
            case 0x60: {
                reg_h = reg_b;
                pc++;
                return 4;
            }

            // LD H, C
            case 0x61: {
                reg_h = reg_c;
                pc++;
                return 4;
            }

            // LD H, D
            case 0x62: {
                reg_h = reg_d;
                pc++;
                return 4;
            }

            // LD H, E
            case 0x63: {
                reg_h = reg_e;
                pc++;
                return 4;
            }

            // LD H, H
            case 0x64: {
                // not needed
                // reg_h = reg_h;
                pc++;
                return 4;
            }

            // LD H, L
            case 0x65: {
                reg_h = reg_l;
                pc++;
                return 4;
            }

            // LD H, [HL]
            case 0x66: {
                reg_h = read(getHl());
                pc++;
                return 8;
            }

            // LD H, A
            case 0x67: {
                reg_h = reg_a;
                pc++;
                return 4;
            }

            // LD L, B
            case 0x68: {
                reg_l = reg_b;
                pc++;
                return 4;
            }

            // LD L, C
            case 0x69: {
                reg_l = reg_c;
                pc++;
                return 4;
            }

            // LD L, D
            case 0x6A: {
                reg_l = reg_d;
                pc++;
                return 4;
            }

            // LD L, E
            case 0x6B: {
                reg_l = reg_e;
                pc++;
                return 4;
            }

            // LD L, H
            case 0x6C: {
                reg_l = reg_h;
                pc++;
                return 4;
            }

            // LD L, L
            case 0x6D: {
                // not needed
                // reg_l = reg_l;
                pc++;
                return 4;
            }

            // LD L, [HL]
            case 0x6E: {
                reg_l = read(getHl());
                pc++;
                return 8;
            }

            // LD L, A
            case 0x6F: {
                reg_l = reg_a;
                pc++;
                return 4;
            }

            // LD [HL], B
            case 0x70: {
                write(getHl(), reg_b);
                pc++;
                return 8;
            }

            // LD [HL], C
            case 0x71: {
                write(getHl(), reg_c);
                pc++;
                return 8;
            }

            // LD [HL], D
            case 0x72: {
                write(getHl(), reg_d);
                pc++;
                return 8;
            }

            // LD [HL], E
            case 0x73: {
                write(getHl(), reg_e);
                pc++;
                return 8;
            }

            // LD [HL], H
            case 0x74: {
                write(getHl(), reg_h);
                pc++;
                return 8;
            }

            // LD [HL], L
            case 0x75: {
                write(getHl(), reg_l);
                pc++;
                return 8;
            }

            // HALT
            case 0x76: {
                uint8_t pending = read(0xFFFF) & read(0xFF0F) & 0x1F;

                if (ime) {
                    halt = true;
                } else {
                    if (pending != 0) {
                        halt_bug = true;
                    } else {
                        halt = true;
                    }
                }
                pc++;
                return 4;
            }

            // LD [HL], A
            case 0x77: {
                write(getHl(), reg_a);
                pc++;
                return 8;
            }

            // LD A, B
            case 0x78: {
                reg_a = reg_b;
                pc++;
                return 4;
            }

            // LD A, C
            case 0x79: {
                reg_a = reg_c;
                pc++;
                return 4;
            }

            // LD A, D
            case 0x7A: {
                reg_a = reg_d;
                pc++;
                return 4;
            }

            // LD A, E
            case 0x7B: {
                reg_a = reg_e;
                pc++;
                return 4;
            }

            // LD A, H
            case 0x7C: {
                reg_a = reg_h;
                pc++;
                return 4;
            }

            // LD A, L
            case 0x7D: {
                reg_a = reg_l;
                pc++;
                return 4;
            }

            // LD A, [HL]
            case 0x7E: {
                reg_a = read(getHl());
                pc++;
                return 8;
            }

            // LD A, A
            case 0x7F: {
                // not needed
                // reg_a = reg_a;
                pc++;
                return 4;
            }

            // ADD A, B
            case 0x80: {
                add(reg_b);
                pc++;
                return 4;
            }

            // ADD A, C
            case 0x81: {
                add(reg_c);
                pc++;
                return 4;
            }

            // ADD A, D
            case 0x82: {
                add(reg_d);
                pc++;
                return 4;
            }

            // ADD A, E
            case 0x83: {
                add(reg_e);
                pc++;
                return 4;
            }

            // ADD A, H
            case 0x84: {
                add(reg_h);
                pc++;
                return 4;
            }

            // ADD A, L
            case 0x85: {
                add(reg_l);
                pc++;
                return 4;
            }

            // ADD A, [HL]
            case 0x86: {
                add(read(getHl()));
                pc++;
                return 8;
            }

            // ADD A, A
            case 0x87: {
                add(reg_a);
                pc++;
                return 4;
            }

            // ADC A, B
            case 0x88: {
                adc(reg_b);
                pc++;
                return 4;
            }

            // ADC A, C
            case 0x89: {
                adc(reg_c);
                pc++;
                return 4;
            }

            // ADC A, D
            case 0x8A: {
                adc(reg_d);
                pc++;
                return 4;
            }

            // ADC A, E
            case 0x8B: {
                adc(reg_e);
                pc++;
                return 4;
            }

            // ADC A, H
            case 0x8C: {
                adc(reg_h);
                pc++;
                return 4;
            }

            // ADC A, L
            case 0x8D: {
                adc(reg_l);
                pc++;
                return 4;
            }

            // ADC A, [HL]
            case 0x8E: {
                adc(read(getHl()));
                pc++;
                return 8;
            }

            // ADC A, A
            case 0x8F: {
                adc(reg_a);
                pc++;
                return 4;
            }

            // SUB A, B
            case 0x90: {
                sub(reg_b);
                pc++;
                return 4;
            }

            // SUB A, C
            case 0x91: {
                sub(reg_c);
                pc++;
                return 4;
            }

            // SUB A, D
            case 0x92: {
                sub(reg_d);
                pc++;
                return 4;
            }

            // SUB A, E
            case 0x93: {
                sub(reg_e);
                pc++;
                return 4;
            }

            // SUB A, H
            case 0x94: {
                sub(reg_h);
                pc++;
                return 4;
            }

            // SUB A, L
            case 0x95: {
                sub(reg_l);
                pc++;
                return 4;
            }

            // SUB A, [HL]
            case 0x96: {
                sub(read(getHl()));
                pc++;
                return 8;
            }

            // SUB A, A
            case 0x97: {
                sub(reg_a);
                pc++;
                return 4;
            }

            // SBC A, B
            case 0x98: {
                sbc(reg_b);
                pc++;
                return 4;
            }

            // SBC A, C
            case 0x99: {
                sbc(reg_c);
                pc++;
                return 4;
            }

            // SBC A, D
            case 0x9A: {
                sbc(reg_d);
                pc++;
                return 4;
            }

            // SBC A, E
            case 0x9B: {
                sbc(reg_e);
                pc++;
                return 4;
            }

            // SBC A, H
            case 0x9C: {
                sbc(reg_h);
                pc++;
                return 4;
            }

            // SBC A, L
            case 0x9D: {
                sbc(reg_l);
                pc++;
                return 4;
            }

            // SBC A, [HL]
            case 0x9E: {
                sbc(read(getHl()));
                pc++;
                return 8;
            }

            // SBC A, A
            case 0x9F: {
                sbc(reg_a);
                pc++;
                return 4;
            }

            // AND A, B
            case 0xA0: {
                andInstr(reg_b);
                pc++;
                return 4;
            }

            // AND A, C
            case 0xA1: {
                andInstr(reg_c);
                pc++;
                return 4;
            }

            // AND A, D
            case 0xA2: {
                andInstr(reg_d);
                pc++;
                return 4;
            }

            // AND A, E
            case 0xA3: {
                andInstr(reg_e);
                pc++;
                return 4;
            }

            // AND A, H
            case 0xA4: {
                andInstr(reg_h);
                pc++;
                return 4;
            }

            // AND A, L
            case 0xA5: {
                andInstr(reg_l);
                pc++;
                return 4;
            }

            // AND A, [HL]
            case 0xA6: {
                andInstr(read(getHl()));
                pc++;
                return 8;
            }

            // AND A, A
            case 0xA7: {
                andInstr(reg_a);
                pc++;
                return 4;
            }

            // XOR A, B
            case 0xA8: {
                xorInstr(reg_b);
                pc++;
                return 4;
            }

            // XOR A, C
            case 0xA9: {
                xorInstr(reg_c);
                pc++;
                return 4;
            }

            // XOR A, D
            case 0xAA: {
                xorInstr(reg_d);
                pc++;
                return 4;
            }

            // XOR A, E
            case 0xAB: {
                xorInstr(reg_e);
                pc++;
                return 4;
            }

            // XOR A, H
            case 0xAC: {
                xorInstr(reg_h);
                pc++;
                return 4;
            }

            // XOR A, L
            case 0xAD: {
                xorInstr(reg_l);
                pc++;
                return 4;
            }

            // XOR A, [HL]
            case 0xAE: {
                xorInstr(read(getHl()));
                pc++;
                return 8;
            }

            // XOR A, A
            case 0xAF: {
                xorInstr(reg_a);
                pc++;
                return 4;
            }

            // OR A, B
            case 0xB0: {
                orInstr(reg_b);
                pc++;
                return 4;
            }

            // OR A, C
            case 0xB1: {
                orInstr(reg_c);
                pc++;
                return 4;
            }

            // OR A, D
            case 0xB2: {
                orInstr(reg_d);
                pc++;
                return 4;
            }

            // OR A, E
            case 0xB3: {
                orInstr(reg_e);
                pc++;
                return 4;
            }

            // OR A, H
            case 0xB4: {
                orInstr(reg_h);
                pc++;
                return 4;
            }

            // OR A, L
            case 0xB5: {
                orInstr(reg_l);
                pc++;
                return 4;
            }

            // OR A, [HL]
            case 0xB6: {
                orInstr(read(getHl()));
                pc++;
                return 8;
            }

            // OR A, A
            case 0xB7: {
                orInstr(reg_a);
                pc++;
                return 4;
            }

            // CP A, B
            case 0xB8: {
                cp(reg_b);
                pc++;
                return 4;
            }

            // CP A, C
            case 0xB9: {
                cp(reg_c);
                pc++;
                return 4;
            }

            // CP A, D
            case 0xBA: {
                cp(reg_d);
                pc++;
                return 4;
            }

            // CP A, E
            case 0xBB: {
                cp(reg_e);
                pc++;
                return 4;
            }

            // CP A, H
            case 0xBC: {
                cp(reg_h);
                pc++;
                return 4;
            }

            // CP A, L
            case 0xBD: {
                cp(reg_l);
                pc++;
                return 4;
            }

            // CP A, [HL]
            case 0xBE: {
                cp(read(getHl()));
                pc++;
                return 8;
            }

            // CP A, A
            case 0xBF: {
                cp(reg_a);
                pc++;
                return 4;
            }

            // RET NZ
            case 0xC0: {
                if (!getZ()) {
                    uint16_t addr = read(sp + 2);
                    addr <<= 8;
                    addr += read(sp + 1);
                    sp += 3;
                    pc = addr;
                    return 20;
                }
                pc++;
                return 8;
            }

            // POP BC
            case 0xC1: {
                uint16_t val = read(sp + 2);
                val <<= 8;
                val += read(sp + 1);
                sp += 3;
                reg_b = (val >> 8) & 0xFF;
                reg_c = val & 0xFF;
                pc++;
                return 12;
            }

            // JP NZ, a16
            case 0xC2: {
                uint16_t addr = read(pc + 2);
                addr <<= 8;
                addr += read(pc + 1);
                if (!getZ()) {
                    pc = addr;
                    return 16;
                }
                pc += 3;
                return 12;
            }

            // JP a16
            // case 0xC3: {
            //     uint16_t addr = read(pc + 2);
            //     addr <<= 8;
            //     addr += read(pc + 1);
            //     pc = addr;
            //     return 16;
            // }

            // CALL NZ, a16
            case 0xC4: {
                uint16_t addr = read(pc + 2);
                addr <<= 8;
                addr += read(pc + 1);
                pc += 3;
                if (!getZ()) {
                    sp -= 1;
                    write(sp, (pc >> 8) & 0xFF);
                    write(sp, pc & 0xFF);
                    pc = addr;
                    return 24;
                }
                return 12;
            }

            // PUSH BC
            case 0xC5: {
                sp -= 1;
                write(sp, (getBc() >> 8) & 0xFF);
                sp -= 1;
                write(sp, getBc() & 0xFF);
                pc++;
                return 16;
            }

            // ADD A, n8
            case 0xC6: {
                add(read(pc + 1));
                pc += 2;
                return 8;
            }

            // RST $00
            case 0xC7: {
                sp -= 1;
                write(sp, (pc >> 8) & 0xFF);
                sp -= 1;
                write(sp, pc & 0xFF);
                pc = 0;
                return 16;
            }

            // RET Z
            case 0xC8: {
                if (getZ()) {
                    uint16_t addr = read(sp + 2);
                    addr <<= 8;
                    addr += read(sp + 1);
                    sp += 3;
                    pc = addr;
                    return 20;
                }
                pc++;
                return 8;
            }

            // RET
            case 0xC9: {
                uint16_t addr = read(sp + 2);
                addr <<= 8;
                addr += read(sp + 1);
                sp += 3;
                pc = addr;
                return 16;
            }

            // JP Z, a16
            case 0xCA: {
                if (getZ()) {
                    uint16_t addr = read(pc + 2);
                    addr <<= 8;
                    addr += read(pc + 1);
                    pc = addr;
                    return 16;
                }
                pc += 3;
                return 12;
            }

            // PREFIX
            case 0xCB: {
                notImplemented("PREFIX");
                pc++;
                return 4;
            }

            // CALL Z, a16
            case 0xCC: {
                uint16_t addr = read(pc + 2);
                addr <<= 8;
                addr += read(pc + 1);
                pc += 3;
                if (getZ()) {
                    sp -= 1;
                    write(sp, (pc >> 8) & 0xFF);
                    write(sp, pc & 0xFF);
                    pc = addr;
                    return 24;
                }
                return 12;
            }

            // CALL a16
            case 0xCD: {
                uint16_t addr = read(pc + 2);
                addr <<= 8;
                addr += read(pc + 1);
                pc += 3;
                sp -= 1;
                write(sp, (pc >> 8) & 0xFF);
                write(sp, pc & 0xFF);
                pc = addr;
                return 24;
            }

            // ADC A, n8
            case 0xCE: {
                adc(read(pc + 1));
                pc += 2;
                return 8;
            }

            // RST $08
            case 0xCF: {
                sp -= 1;
                write(sp, (pc >> 8) & 0xFF);
                sp -= 1;
                write(sp, pc & 0xFF);
                pc = 0x08;
                return 16;
            }

            // RET NC
            case 0xD0: {
                if (!getC()) {
                    uint16_t addr = read(sp + 2);
                    addr <<= 8;
                    addr += read(sp + 1);
                    sp += 3;
                    pc = addr;
                    return 20;
                }
                pc++;
                return 8;
            }

            // POP DE
            case 0xD1: {
                uint16_t val = read(sp + 2);
                val <<= 8;
                val += read(sp + 1);
                sp += 3;
                reg_d = (val >> 8) & 0xFF;
                reg_e = val & 0xFF;
                pc++;
                return 12;
            }

            // JP NC, a16
            case 0xD2: {
                uint16_t addr = read(pc + 2);
                addr <<= 8;
                addr += read(pc + 1);
                if (!getC()) {
                    pc = addr;
                    return 16;
                }
                pc += 3;
                return 12;
            }

            // CALL NC, a16
            case 0xD4: {
                uint16_t addr = read(pc + 2);
                addr <<= 8;
                addr += read(pc + 1);
                pc += 3;
                if (!getC()) {
                    sp -= 1;
                    write(sp, (pc >> 8) & 0xFF);
                    write(sp, pc & 0xFF);
                    pc = addr;
                    return 24;
                }
                return 12;
            }

            // PUSH DE
            case 0xD5: {
                sp -= 1;
                write(sp, (getDe() >> 8) & 0xFF);
                sp -= 1;
                write(sp, getDe() & 0xFF);
                pc++;
                return 16;
            }

            // SUB A, n8
            case 0xD6: {
                sub(read(pc + 1));
                pc += 2;
                return 8;
            }

            // RST $10
            case 0xD7: {
                sp -= 1;
                write(sp, (pc >> 8) & 0xFF);
                sp -= 1;
                write(sp, pc & 0xFF);
                pc = 0x10;
                return 16;
            }

            // RET C
            case 0xD8: {
                if (getC()) {
                    uint16_t addr = read(sp + 2);
                    addr <<= 8;
                    addr += read(sp + 1);
                    sp += 3;
                    pc = addr;
                    return 20;
                }
                pc++;
                return 8;
            }

            // RETI
            case 0xD9: {
                uint16_t addr = read(sp + 2);
                addr <<= 8;
                addr += read(sp + 1);
                sp += 3;
                pc = addr;
                ime = true;
                return 16;
            }

            // JP C, a16
            case 0xDA: {
                if (getC()) {
                    uint16_t addr = read(pc + 2);
                    addr <<= 8;
                    addr += read(pc + 1);
                    pc = addr;
                    return 16;
                }
                pc += 3;
                return 12;
            }

            // CALL C, a16
            case 0xDC: {
                uint16_t addr = read(pc + 2);
                addr <<= 8;
                addr += read(pc + 1);
                pc += 3;
                if (getC()) {
                    sp -= 1;
                    write(sp, (pc >> 8) & 0xFF);
                    write(sp, pc & 0xFF);
                    pc = addr;
                    return 24;
                }
                return 12;
            }

            // SBC A, n8
            case 0xDE: {
                sbc(read(pc + 1));
                pc += 2;
                return 8;
            }

            // RST $18
            case 0xDF: {
                sp -= 1;
                write(sp, (pc >> 8) & 0xFF);
                sp -= 1;
                write(sp, pc & 0xFF);
                pc = 0x18;
                return 16;
            }

            // LDH [a8], A
            case 0xE0: {
                uint16_t addr = 0xFF;
                addr <<= 8;
                addr += read(pc + 1);
                write(addr, reg_a);
                pc += 2;
                return 12;
            }

            // POP HL
            case 0xE1: {
                uint16_t val = read(sp + 2);
                val <<= 8;
                val += read(sp + 1);
                sp += 3;
                reg_h = (val >> 8) & 0xFF;
                reg_l = val & 0xFF;
                pc++;
                return 12;
            }

            // LDH [C], A
            case 0xE2: {
                uint16_t addr = 0xFF;
                addr <<= 8;
                addr += read(reg_c);
                write(addr, reg_a);
                pc++;
                return 8;
            }

            // PUSH HL
            case 0xE5: {
                sp -= 1;
                write(sp, (getHl() >> 8) & 0xFF);
                sp -= 1;
                write(sp, getHl() & 0xFF);
                pc++;
                return 16;
            }

            // AND A, n8
            case 0xE6: {
                andInstr(read(pc + 1));
                pc += 2;
                return 8;
            }

            // RST $20
            case 0xE7: {
                sp -= 1;
                write(sp, (pc >> 8) & 0xFF);
                sp -= 1;
                write(sp, pc & 0xFF);
                pc = 0x20;
                return 16;
            }

            // ADD SP, e8
            case 0xE8: {
                const uint16_t old_sp = sp;

                const uint32_t result = static_cast<uint32_t>(old_sp) + static_cast<uint32_t>(read(pc + 1));

                reg_h = (result >> 8) & 0xFF;
                reg_l = result & 0xFF;

                pc += 2;
                return 16;
            }

            // JP HL
            case 0xE9: {
                pc = getHl();
                return 4;
            }

            // LD [a16], A
            case 0xEA: {
                uint16_t addr = read(pc + 2);
                addr <<= 8;
                addr += read(pc + 1);
                write(addr, reg_a);
                pc += 3;
                return 16;
            }

            // XOR A, n8
            case 0xEE: {
                xorInstr(read(pc + 1));
                pc += 2;
                return 8;
            }

            // RST $28
            case 0xEF: {
                sp -= 1;
                write(sp, (pc >> 8) & 0xFF);
                sp -= 1;
                write(sp, pc & 0xFF);
                pc = 0x28;
                return 16;
            }

            // LDH A, [a8]
            case 0xF0: {
                uint16_t addr = 0xFF;
                addr <<= 8;
                addr += read(pc + 1);
                reg_a = read(addr);
                pc += 2;
                return 12;
            }

            // POP AF
            case 0xF1: {
                uint16_t val = read(sp + 2);
                val <<= 8;
                val += read(sp + 1);
                sp += 3;
                reg_a = (val >> 8) & 0xFF;
                reg_f = val & 0xFF;
                pc++;
                return 12;
            }

            // LDH A, [C]
            case 0xF2: {
                uint16_t addr = 0xFF;
                addr <<= 8;
                addr += read(reg_c);
                reg_a = read(addr);
                pc++;
                return 8;
            }

            // DI
            case 0xF3: {
                ime = false;
                pc++;
                return 4;
            }

            // PUSH AF
            case 0xF5: {
                sp -= 1;
                write(sp, (getAf() >> 8) & 0xFF);
                sp -= 1;
                write(sp, getAf() & 0xFF);
                pc++;
                return 16;
            }

            // OR A, n8
            case 0xF6: {
                orInstr(read(pc + 1));
                pc += 2;
                return 8;
            }

            // RST $30
            case 0xF7: {
                sp -= 1;
                write(sp, (pc >> 8) & 0xFF);
                sp -= 1;
                write(sp, pc & 0xFF);
                pc = 0x30;
                return 16;
            }

            // LD HL, SP + e8
            case 0xF8: {
                uint8_t e = read(pc + 1);
                uint16_t result = sp + e;
                reg_h = (result >> 8) & 0xFF;
                reg_l = result & 0xFF;

                uint32_t sp_low = sp & 0xFF;

                setZ(false);
                setN(false);
                setH(((sp_low & 0x0F) + (e & 0x0F)) > 0x0F);
                setC(sp_low > 0xFF);
                pc += 2;
                return 12;
            }

            // LD SP, HL
            case 0xF9: {
                sp = getHl();
                pc++;
                return 8;
            }

            // LD A, [a16]
            case 0xFA: {
                uint16_t addr = read(pc + 2);
                addr <<= 8;
                addr += read(pc + 1);
                reg_a = read(addr);
                pc += 3;
                return 16;
            }

            // EI
            case 0xFB: {
                ime = true;
                pc++;
                return 4;
            }

            // CP A, n8
            case 0xFE: {
                cp(read(pc + 1));
                pc += 2;
                return 8;
            }

            // RST $38
            case 0xFF: {
                sp -= 1;
                write(sp, (pc >> 8) & 0xFF);
                sp -= 1;
                write(sp, pc & 0xFF);
                pc = 0x38;
                return 16;
            }

            default: {
                notImplemented("Unknown");
                pc++;
                return 0;
            };
        }
    }
    return 4;
}

void Emulator::add(const uint8_t val) {
    const uint8_t old_a = reg_a;
    const uint16_t result = static_cast<uint16_t>(old_a) + static_cast<uint16_t>(val);

    reg_a = static_cast<uint8_t>(result);

    setZ(reg_a == 0);
    setN(false);
    setH(((old_a & 0x0F) + (val & 0x0F)) > 0x0F);
    setC(result > 0xFF);
}

void Emulator::adc(const uint8_t val) {
    const uint8_t old_a = reg_a;
    const uint8_t c = getC() ? 1 : 0;
    const uint16_t result = static_cast<uint16_t>(old_a) + static_cast<uint16_t>(val) + c;

    reg_a = static_cast<uint8_t>(result);

    setZ(reg_a == 0);
    setN(false);
    setH(((old_a & 0x0F) + (val & 0x0F) + c) > 0x0F);
    setC(result > 0xFF);
}

void Emulator::sub(const uint8_t val) {
    const uint8_t old_a = reg_a;
    const uint16_t result = static_cast<uint16_t>(old_a) - static_cast<uint16_t>(val);

    reg_a = static_cast<uint8_t>(result);

    setZ(reg_a == 0);
    setN(false);
    setH(((old_a & 0x0F) - (val & 0x0F)) > 0x0F);
    setC(result > 0xFF);
}

void Emulator::sbc(const uint8_t val) {
    const uint8_t old_a = reg_a;
    const uint8_t c = getC() ? 1 : 0;
    const uint16_t result = static_cast<uint16_t>(old_a) - static_cast<uint16_t>(val) - c;

    reg_a = static_cast<uint8_t>(result);

    setZ(reg_a == 0);
    setN(false);
    setH(((old_a & 0x0F) - (val & 0x0F) - c) > 0x0F);
    setC(result < 0xFF);
}

void Emulator::andInstr(const uint8_t val) {
    reg_a &= val;
    setZ(reg_a == 0);
    setN(false);
    setH(true);
    setC(false);
}

void Emulator::xorInstr(const uint8_t val) {
    reg_a ^= val;
    setZ(reg_a == 0);
    setN(false);
    setH(false);
    setC(false);
}

void Emulator::orInstr(const uint8_t val) {
    reg_a |= val;
    setZ(reg_a == 0);
    setN(false);
    setH(false);
    setC(false);
}

void Emulator::cp(const uint8_t val) {
    setZ(reg_a == val);
    setN(true);
    setH(((reg_a & 0x0F) - (val & 0x0F)) > 0x0F);
    setC(reg_a < 0xFF);
}
