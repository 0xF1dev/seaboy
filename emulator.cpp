#include <vector>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include "emulator.h"

constexpr uint8_t NINTENDO_LOGO[] = {
    0xCE, 0xED, 0x66, 0x66, 0xCC, 0x0D, 0x00, 0x0B, 0x03, 0x73, 0x00, 0x83, 0x00, 0x0C, 0x00, 0x0D, 0x00, 0x08, 0x11,
    0x1F, 0x88, 0x89, 0x00, 0x0E, 0xDC, 0xCC, 0x6E, 0xE6, 0xDD, 0xDD, 0xD9, 0x99, 0xBB, 0xBB, 0x67, 0x63, 0x6E, 0x0E,
    0xEC, 0xCC, 0xDD, 0xDC, 0x99, 0x9F, 0xBB, 0xB9, 0x33, 0x3E};

bool Emulator::loadCartridge(const std::string &path)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open())
    {
        std::cout << "Could not open file " << path << std::endl;
        return false;
    }

    const std::streamsize fileSize = file.tellg();
    file.seekg(0, std::ios::beg);

    cartridge.resize(fileSize);

    if (!file.read(reinterpret_cast<char *>(cartridge.data()), fileSize))
    {
        std::cout << "Could not read file " << path << std::endl;
        return false;
    }

    // check nintendo logo
    for (uint8_t i = 0; i <= 0x133 - 0x104; i++)
    {
        if (cartridge[i + 0x104] != NINTENDO_LOGO[i])
        {
            std::cout << "Invalid cartridge: Nintendo check failed." << std::endl;
        }
    }

    // calculate checksum
    uint8_t checksum = 0;
    for (uint16_t address = 0x134; address <= 0x14C; address++)
    {
        checksum = checksum - cartridge[address] - 1;
    }

    if ((checksum & 0xFF) != cartridge[0x14D])
    {
        std::cout << "Invalid cartridge: Checksum check failed." << std::endl;
    }

    // get title
    std::string rom_title(cartridge.begin() + 0x134, cartridge.begin() + 0x142);
    if (const size_t null_pos = rom_title.find('\0'); null_pos != std::string::npos)
    {
        rom_title.resize(null_pos);
    }
    title = rom_title;

    std::cout << "Cartridge loaded: " << path << std::endl;

    return true;
}

uint8_t Emulator::step()
{
    // dont look at this garbage pls

    std::cout << "INSTRUCTION " + std::to_string(pc) << std::endl;

    switch (read(pc))
    {
    // NOP
    case 0x00:
    {
        pc++;
        return 1;
    }

    // JP a16
    case 0xC3:
    {
        uint16_t addr = read(pc + 2);
        addr <<= 8;
        addr += read(pc + 1);
        std::cout << "Jump to address " << addr << std::endl;
        pc = addr;
        return 3;
    }

    // LD BC, n16
    case 0x01:
    {
        reg_b = read(pc + 2);
        reg_c = read(pc + 1);
        pc += 3;
        return 12;
    }

    // LD [BC], A
    case 0x02:
    {
        write(get_bc(), reg_a);
        pc++;
        return 8;
    }

    // INC BC
    case 0x03:
    {
        uint16_t bc = get_bc();
        bc++;
        reg_b = (bc >> 8) & 0xFF;
        reg_c = bc & 0xFF;
        pc++;
        return 8;
    }

    // INC B
    case 0x04:
    {
        const uint8_t old_b = reg_b;
        reg_b++;

        set_z(reg_b == 0);
        set_n(false);
        set_h((old_b & 0x0F) == 0x0F);
        pc++;
        return 4;
    }

    // DEC B
    case 0x05:
    {
        const uint8_t old_b = reg_b;
        reg_b--;

        set_z(reg_b == 0);
        set_n(true);
        set_h((old_b & 0x0F) == 0x0F);
        pc++;
        return 4;
    }

    // LD B, n8
    case 0x06:
    {
        reg_b = read(pc + 1);
        pc += 2;
        return 8;
    }

    // RLCA
    case 0x07:
    {
        set_c((reg_a >> 7) & 1);
        reg_a = std::rotl(reg_a, 1);
        set_z(false);
        set_n(false);
        set_h(false);
        pc++;
        return 4;
    }

    // LD [a16], SP
    case 0x08:
    {
        uint16_t addr = read(pc + 2);
        addr <<= 8;
        addr += read(pc + 1);
        write(addr, sp & 0xFF);
        write(addr + 1, (sp >> 8) & 0xFF);
        pc += 3;
        return 20;
    }

    // ADD HL, BC
    case 0x09:
    {
        const uint16_t old_hl = get_hl();
        const uint16_t old_bc = get_bc();

        const uint32_t result = static_cast<uint32_t>(old_hl) + static_cast<uint32_t>(old_bc);

        reg_h = (result >> 8) & 0xFF;
        reg_l = result & 0xFF;

        pc++;
        return 8;
    }

    // LD A, [BC]
    case 0x0A:
    {
        reg_a = read(get_bc());
        pc++;
        return 8;
    }

    // DEC BC
    case 0x0B:
    {
        uint16_t bc = get_bc();
        bc--;
        reg_b = (bc >> 8) & 0xFF;
        reg_c = bc & 0xFF;
        pc++;
        return 8;
    }

    // INC C
    case 0x0C:
    {
        const uint8_t old_c = reg_c;
        reg_c++;

        set_z(reg_c == 0);
        set_n(false);
        set_h((old_c & 0x0F) == 0x0F);
        pc++;
        return 4;
    }

    // DEC C
    case 0x0D:
    {
        const uint8_t old_c = reg_c;
        reg_c--;

        set_z(reg_c == 0);
        set_n(true);
        set_h((old_c & 0x0F) == 0x0F);
        pc++;
        return 4;
    }

    // LD C, n8
    case 0x0E:
    {
        reg_c = read(pc + 1);
        pc += 2;
        return 8;
    }

    // RLCA
    case 0x0F:
    {
        set_c((reg_a >> 7) & 1);
        reg_a = std::rotr(reg_a, 1);
        set_z(false);
        set_n(false);
        set_h(false);
        pc++;
        return 4;
    }

    // STOP n8
    case 0x10:
    {
        notImplemented("STOP");
        pc += 2;
        return 0;
    }

    // LD DE, n16
    case 0x11:
    {
        reg_d = read(pc + 2);
        reg_e = read(pc + 1);
        pc += 3;
        return 12;
    }

    // LD [DE], A
    case 0x12:
    {
        write(get_de(), reg_a);
        pc++;
        return 8;
    }

    // INC DE
    case 0x13:
    {
        uint16_t de = get_bc();
        de++;
        reg_d = (de >> 8) & 0xFF;
        reg_e = de & 0xFF;
        pc++;
        return 8;
    }

    // INC D
    case 0x14:
    {
        const uint8_t old_d = reg_d;
        reg_d++;

        set_z(reg_d == 0);
        set_n(false);
        set_h((old_d & 0x0F) == 0x0F);
        pc++;
        return 4;
    }

    // DEC D
    case 0x15:
    {
        const uint8_t old_d = reg_d;
        reg_d--;

        set_z(reg_d == 0);
        set_n(true);
        set_h((old_d & 0x0F) == 0x0F);
        pc++;
        return 4;
    }

    // LD D, n8
    case 0x16:
    {
        reg_d = read(pc + 1);
        pc += 2;
        return 8;
    }

    // RLA
    case 0x17:
    {
        const bool carry = (reg_a & 0b10000000) != 0;
        reg_a <<= 1;
        reg_a |= get_c();
        set_c(carry);
        set_z(false);
        set_h(false);
        set_n(false);
        pc++;
        return 4;
    }

    // JR e8
    case 0x18:
    {
        pc += read(pc + 1);
        return 12;
    }

    // ADD HL, DE
    case 0x19:
    {
        const uint16_t old_hl = get_hl();
        const uint16_t old_de = get_de();

        const uint32_t result = static_cast<uint32_t>(old_hl) + static_cast<uint32_t>(old_de);

        reg_h = (result >> 8) & 0xFF;
        reg_l = result & 0xFF;

        pc++;
        return 8;
    }

    // LD A, [DE]
    case 0x1A:
    {
        reg_a = read(get_de());
        pc++;
        return 8;
    }

    // DEC DE
    case 0x1B:
    {
        uint16_t de = get_de();
        de--;
        reg_d = (de >> 8) & 0xFF;
        reg_e = de & 0xFF;
        pc++;
        return 8;
    }

    // INC E
    case 0x1C:
    {
        const uint8_t old_e = reg_e;
        reg_e++;

        set_z(reg_e == 0);
        set_n(false);
        set_h((old_e & 0x0F) == 0x0F);
        pc++;
        return 4;
    }

    // DEC E
    case 0x1D:
    {
        const uint8_t old_e = reg_e;
        reg_e--;

        set_z(reg_e == 0);
        set_n(true);
        set_h((old_e & 0x0F) == 0x0F);
        pc++;
        return 4;
    }

    // LD E, n8
    case 0x1E:
    {
        reg_e = read(pc + 1);
        pc += 2;
        return 8;
    }

    // RRA
    case 0x1F:
    {
        const bool carry = (reg_a & 0b10000000) != 0;
        reg_a >>= 1;
        reg_a |= get_c();
        set_c(carry);
        set_z(false);
        set_h(false);
        set_n(false);
        pc++;
        return 4;
    }

    // JR NZ, e8
    case 0x20:
    {
        if (!get_z())
        {
            pc += read(pc + 1);
            return 12;
        }
        pc += 2;
        return 8;
    }

    // LD HL, n16
    case 0x21:
    {
        reg_h = read(pc + 2);
        reg_l = read(pc + 1);
        pc += 3;
        return 12;
    }

    // LD [HL+], A
    case 0x22:
    {
        uint16_t hl = get_hl();
        write(hl, reg_a);
        hl++;
        reg_h = (hl >> 8) & 0xFF;
        reg_l = hl & 0xFF;
        pc++;
        return 8;
    }

    // INC HL
    case 0x23:
    {
        uint16_t hl = get_hl();
        hl++;
        reg_h = (hl >> 8) & 0xFF;
        reg_l = hl & 0xFF;
        pc++;
        return 8;
    }

    // INC H
    case 0x24:
    {
        const uint8_t old_h = reg_h;
        reg_h++;

        set_z(reg_h == 0);
        set_n(false);
        set_h((old_h & 0x0F) == 0x0F);
        pc++;
        return 4;
    }

    // DEC H
    case 0x25:
    {
        const uint8_t old_h = reg_h;
        reg_h--;

        set_z(reg_h == 0);
        set_n(true);
        set_h((old_h & 0x0F) == 0x0F);
        pc++;
        return 4;
    }

    // LD H, n8
    case 0x26:
    {
        reg_h = read(pc + 1);
        pc += 2;
        return 8;
    }

    // DAA
    case 0x27:
    {
        bool set_carry = false;

        if (!get_n())
        {
            if (get_h() || (reg_a & 0x0F) > 0x09)
            {
                reg_a += 0x06;
            }
            if (get_c() || reg_a > 0x99)
            {
                reg_a += 0x60;
                set_carry = true;
            }
        }
        else
        {
            if (get_h())
            {
                reg_a -= 0x06;
            }
            if (get_c())
            {
                reg_a -= 0x60;
            }
        }

        set_z(reg_a == 0);
        set_h(false);
        if (set_carry)
        {
            set_c(true);
        }

        pc++;
        return 4;
    }

    // JR Z, e8
    case 0x28:
    {
        if (get_z())
        {
            pc += read(pc + 1);
            return 12;
        }
        pc += 2;
        return 8;
    }

    // ADD HL, HL
    case 0x29:
    {
        const uint16_t old_hl = get_hl();

        const uint32_t result = static_cast<uint32_t>(old_hl) + static_cast<uint32_t>(old_hl);

        reg_h = (result >> 8) & 0xFF;
        reg_l = result & 0xFF;

        pc++;
        return 8;
    }

    // LD A, [HL+]
    case 0x2A:
    {
        uint8_t hl = get_hl();
        reg_a = read(hl);
        hl++;
        reg_h = (hl >> 8) & 0xFF;
        reg_l = hl & 0xFF;
        pc++;
        return 8;
    }

    // DEC HL
    case 0x2B:
    {
        uint16_t hl = get_hl();
        hl--;
        reg_h = (hl >> 8) & 0xFF;
        reg_l = hl & 0xFF;
        pc++;
        return 8;
    }

    // INC L
    case 0x2C:
    {
        const uint8_t old_l = reg_l;
        reg_l++;

        set_z(reg_l == 0);
        set_n(false);
        set_h((old_l & 0x0F) == 0x0F);
        pc++;
        return 4;
    }

    // DEC L
    case 0x2D:
    {
        const uint8_t old_l = reg_l;
        reg_l--;

        set_z(reg_l == 0);
        set_n(true);
        set_h((old_l & 0x0F) == 0x0F);
        pc++;
        return 4;
    }

    // LD L, n8
    case 0x2E:
    {
        reg_l = read(pc + 1);
        pc += 2;
        return 8;
    }

    // CPL
    case 0x2F:
    {
        reg_a = ~reg_a;
        set_n(true);
        set_h(true);
        pc++;
        return 4;
    }

    // JR NC, e8
    case 0x30:
    {
        if (!get_c())
        {
            pc += read(pc + 1);
            return 12;
        }
        pc += 2;
        return 8;
    }

    // LD SP, n16
    case 0x31:
    {
        uint16_t addr = read(pc + 2);
        addr <<= 8;
        addr += read(pc + 1);
        sp = addr;
        pc += 3;
        return 12;
    }

    // LD [HL-], A
    case 0x32:
    {
        uint16_t hl = get_hl();
        write(hl, reg_a);
        hl--;
        reg_h = (hl >> 8) & 0xFF;
        reg_l = hl & 0xFF;
        pc++;
        return 8;
    }

    // INC SP
    case 0x33:
    {
        sp++;
        pc++;
        return 8;
    }

    // INC [HL]
    case 0x34:
    {
        const uint8_t old = read(get_hl());
        const uint8_t new_val = old + 1;
        write(get_hl(), new_val);

        set_z(new_val == 0);
        set_n(false);
        set_h((old & 0x0F) == 0x0F);
        pc++;
        return 12;
    }

    // DEC [HL]
    case 0x35:
    {
        const uint8_t old = read(get_hl());
        const uint8_t new_val = old + 1;
        write(get_hl(), new_val);

        set_z(new_val == 0);
        set_n(true);
        set_h((old & 0x0F) == 0x0F);
        pc++;
        return 12;
    }

    // LD [HL], n8
    case 0x36:
    {
        write(get_hl(), read(pc + 1));
        pc += 2;
        return 12;
    }

    // SCF
    case 0x37:
    {
        set_c(true);
        set_n(false);
        set_h(false);
        pc++;
        return 4;
    }

    // JR C, e8
    case 0x38:
    {
        if (get_c())
        {
            pc += read(pc + 1);
            return 12;
        }
        pc += 2;
        return 8;
    }

    // ADD HL, SP
    case 0x39:
    {
        const uint16_t old_hl = get_hl();

        const uint32_t result = static_cast<uint32_t>(old_hl) + static_cast<uint32_t>(sp);

        reg_h = (result >> 8) & 0xFF;
        reg_l = result & 0xFF;

        pc++;
        return 8;
    }

    // LD A, [HL-]
    case 0x3A:
    {
        uint8_t hl = get_hl();
        reg_a = read(hl);
        hl--;
        reg_h = (hl >> 8) & 0xFF;
        reg_l = hl & 0xFF;
        pc++;
        return 8;
    }

    // DEC SP
    case 0x3B:
    {
        sp--;
        pc++;
        return 8;
    }

    // INC A
    case 0x3C:
    {
        const uint8_t old_a = reg_a;
        reg_a++;

        set_z(reg_a == 0);
        set_n(false);
        set_h((old_a & 0x0F) == 0x0F);
        pc++;
        return 4;
    }

    // DEC A
    case 0x3D:
    {
        const uint8_t old_a = reg_a;
        reg_a--;

        set_z(reg_a == 0);
        set_n(true);
        set_h((old_a & 0x0F) == 0x0F);
        pc++;
        return 4;
    }

    // LD A, n8
    case 0x3E:
    {
        reg_a = read(pc + 1);
        pc += 2;
        return 8;
    }

    // CCL
    case 0x3F:
    {
        set_c(~get_c());
        set_n(false);
        set_h(false);
        pc++;
        return 4;
    }

    // LD B, B
    case 0x40:
    {
        // not needed
        // reg_b = reg_b;
        pc++;
        return 4;
    }

    // LD B, C
    case 0x41:
    {
        reg_b = reg_c;
        pc++;
        return 4;
    }

    // LD B, D
    case 0x42:
    {
        reg_b = reg_d;
        pc++;
        return 4;
    }

    // LD B, E
    case 0x43:
    {
        reg_b = reg_e;
        pc++;
        return 4;
    }

    // LD B, H
    case 0x44:
    {
        reg_b = reg_h;
        pc++;
        return 4;
    }

    // LD B, L
    case 0x45:
    {
        reg_b = reg_l;
        pc++;
        return 4;
    }

    // LD B, [HL]
    case 0x46:
    {
        reg_b = read(get_hl());
        pc++;
        return 8;
    }

    // LD B, A
    case 0x47:
    {
        reg_b = reg_a;
        pc++;
        return 4;
    }

    // LD C, B
    case 0x48:
    {
        reg_c = reg_b;
        pc++;
        return 4;
    }

    // LD C, C
    case 0x49:
    {
        // not needed
        // reg_c = reg_c;
        pc++;
        return 4;
    }

    // LD C, D
    case 0x4A:
    {
        reg_c = reg_d;
        pc++;
        return 4;
    }

    // LD C, E
    case 0x4B:
    {
        reg_c = reg_e;
        pc++;
        return 4;
    }

    // LD C, H
    case 0x4C:
    {
        reg_c = reg_h;
        pc++;
        return 4;
    }

    // LD C, L
    case 0x4D:
    {
        reg_c = reg_l;
        pc++;
        return 4;
    }

    // LD C, [HL]
    case 0x4E:
    {
        reg_c = read(get_hl());
        pc++;
        return 8;
    }

    // LD C, A
    case 0x4F:
    {
        reg_c = reg_a;
        pc++;
        return 4;
    }

    // LD D, B
    case 0x50:
    {
        reg_d = reg_b;
        pc++;
        return 4;
    }

    // LD D, C
    case 0x51:
    {
        reg_d = reg_c;
        pc++;
        return 4;
    }

    // LD D, D
    case 0x52:
    {
        // not needed
        // reg_d = reg_d;
        pc++;
        return 4;
    }

    // LD D, E
    case 0x53:
    {
        reg_d = reg_e;
        pc++;
        return 4;
    }

    // LD D, H
    case 0x54:
    {
        reg_d = reg_h;
        pc++;
        return 4;
    }

    // LD D, L
    case 0x55:
    {
        reg_d = reg_l;
        pc++;
        return 4;
    }

    // LD D, [HL]
    case 0x56:
    {
        reg_d = read(get_hl());
        pc++;
        return 8;
    }

    // LD D, A
    case 0x57:
    {
        reg_d = reg_a;
        pc++;
        return 4;
    }

    // LD E, B
    case 0x58:
    {
        reg_e = reg_b;
        pc++;
        return 4;
    }

    // LD E, C
    case 0x59:
    {
        reg_e = reg_c;
        pc++;
        return 4;
    }

    // LD E, D
    case 0x5A:
    {
        reg_e = reg_d;
        pc++;
        return 4;
    }

    // LD E, E
    case 0x5B:
    {
        // not needed
        // reg_e = reg_b;
        pc++;
        return 4;
    }

    // LD E, H
    case 0x5C:
    {
        reg_e = reg_h;
        pc++;
        return 4;
    }

    // LD E, L
    case 0x5D:
    {
        reg_e = reg_l;
        pc++;
        return 4;
    }

    // LD E, [HL]
    case 0x5E:
    {
        reg_e = read(get_hl());
        pc++;
        return 8;
    }

    // LD E, A
    case 0x5F:
    {
        reg_e = reg_a;
        pc++;
        return 4;
    }

    // LD H, B
    case 0x60:
    {
        reg_h = reg_b;
        pc++;
        return 4;
    }

    // LD H, C
    case 0x61:
    {
        reg_h = reg_c;
        pc++;
        return 4;
    }

    // LD H, D
    case 0x62:
    {
        reg_h = reg_d;
        pc++;
        return 4;
    }

    // LD H, E
    case 0x63:
    {
        reg_h = reg_e;
        pc++;
        return 4;
    }

    // LD H, H
    case 0x64:
    {
        // not needed
        // reg_h = reg_h;
        pc++;
        return 4;
    }

    // LD H, L
    case 0x65:
    {
        reg_h = reg_l;
        pc++;
        return 4;
    }

    // LD H, [HL]
    case 0x66:
    {
        reg_h = read(get_hl());
        pc++;
        return 8;
    }

    // LD H, A
    case 0x67:
    {
        reg_h = reg_a;
        pc++;
        return 4;
    }

    // LD L, B
    case 0x68:
    {
        reg_l = reg_b;
        pc++;
        return 4;
    }

    // LD L, C
    case 0x69:
    {
        reg_l = reg_c;
        pc++;
        return 4;
    }

    // LD L, D
    case 0x6A:
    {
        reg_l = reg_d;
        pc++;
        return 4;
    }

    // LD L, E
    case 0x6B:
    {
        reg_l = reg_e;
        pc++;
        return 4;
    }

    // LD L, H
    case 0x6C:
    {
        reg_l = reg_h;
        pc++;
        return 4;
    }

    // LD L, L
    case 0x6D:
    {
        // not needed
        // reg_l = reg_l;
        pc++;
        return 4;
    }

    // LD L, [HL]
    case 0x6E:
    {
        reg_l = read(get_hl());
        pc++;
        return 8;
    }

    // LD L, A
    case 0x6F:
    {
        reg_l = reg_a;
        pc++;
        return 4;
    }

    // LD [HL], B
    case 0x70:
    {
        write(get_hl(), reg_b);
        pc++;
        return 8;
    }

    // LD [HL], C
    case 0x71:
    {
        write(get_hl(), reg_c);
        pc++;
        return 8;
    }

    // LD [HL], D
    case 0x72:
    {
        write(get_hl(), reg_d);
        pc++;
        return 8;
    }

    // LD [HL], E
    case 0x73:
    {
        write(get_hl(), reg_e);
        pc++;
        return 8;
    }

    // LD [HL], H
    case 0x74:
    {
        write(get_hl(), reg_h);
        pc++;
        return 8;
    }

    // LD [HL], L
    case 0x75:
    {
        write(get_hl(), reg_l);
        pc++;
        return 8;
    }

    // HALT
    case 0x76:
    {
        notImplemented("HALT");
        pc++;
        return 4;
    }

    // LD [HL], A
    case 0x77:
    {
        write(get_hl(), reg_a);
        pc++;
        return 8;
    }

    // LD A, B
    case 0x78:
    {
        reg_a = reg_b;
        pc++;
        return 4;
    }

    // LD A, C
    case 0x79:
    {
        reg_a = reg_c;
        pc++;
        return 4;
    }

    // LD A, D
    case 0x7A:
    {
        reg_a = reg_d;
        pc++;
        return 4;
    }

    // LD A, E
    case 0x7B:
    {
        reg_a = reg_e;
        pc++;
        return 4;
    }

    // LD A, H
    case 0x7C:
    {
        reg_a = reg_h;
        pc++;
        return 4;
    }

    // LD A, L
    case 0x7D:
    {
        reg_a = reg_l;
        pc++;
        return 4;
    }

    // LD A, [HL]
    case 0x7E:
    {
        reg_a = read(get_hl());
        pc++;
        return 8;
    }

    // LD A, A
    case 0x7F:
    {
        // not needed
        // reg_a = reg_a;
        pc++;
        return 4;
    }

    // ADD A, B
    case 0x80:
    {
        add(reg_b);
        pc++;
        return 4;
    }

    // ADD A, C
    case 0x81:
    {
        add(reg_c);
        pc++;
        return 4;
    }

    // ADD A, D
    case 0x82:
    {
        add(reg_d);
        pc++;
        return 4;
    }

    // ADD A, E
    case 0x83:
    {
        add(reg_e);
        pc++;
        return 4;
    }

    // ADD A, H
    case 0x84:
    {
        add(reg_h);
        pc++;
        return 4;
    }

    // ADD A, L
    case 0x85:
    {
        add(reg_l);
        pc++;
        return 4;
    }

    // ADD A, [HL]
    case 0x86:
    {
        add(read(get_hl()));
        pc++;
        return 8;
    }

    // ADD A, A
    case 0x87:
    {
        add(reg_a);
        pc++;
        return 4;
    }

    // ADC A, B
    case 0x88:
    {
        adc(reg_b);
        pc++;
        return 4;
    }

    // ADC A, C
    case 0x89:
    {
        adc(reg_c);
        pc++;
        return 4;
    }

    // ADC A, D
    case 0x8A:
    {
        adc(reg_d);
        pc++;
        return 4;
    }

    // ADC A, E
    case 0x8B:
    {
        adc(reg_e);
        pc++;
        return 4;
    }

    // ADC A, H
    case 0x8C:
    {
        adc(reg_h);
        pc++;
        return 4;
    }

    // ADC A, L
    case 0x8D:
    {
        adc(reg_l);
        pc++;
        return 4;
    }

    // ADC A, [HL]
    case 0x8E:
    {
        adc(read(get_hl()));
        pc++;
        return 8;
    }

    // ADC A, A
    case 0x8F:
    {
        adc(reg_a);
        pc++;
        return 4;
    }

    // SUB A, B
    case 0x90:
    {
        sub(reg_b);
        pc++;
        return 4;
    }

    // SUB A, C
    case 0x91:
    {
        sub(reg_c);
        pc++;
        return 4;
    }

    // SUB A, D
    case 0x92:
    {
        sub(reg_d);
        pc++;
        return 4;
    }

    // SUB A, E
    case 0x93:
    {
        sub(reg_e);
        pc++;
        return 4;
    }

    // SUB A, H
    case 0x94:
    {
        sub(reg_h);
        pc++;
        return 4;
    }

    // SUB A, L
    case 0x95:
    {
        sub(reg_l);
        pc++;
        return 4;
    }

    // SUB A, [HL]
    case 0x96:
    {
        sub(read(get_hl()));
        pc++;
        return 8;
    }

    // SUB A, A
    case 0x97:
    {
        sub(reg_a);
        pc++;
        return 4;
    }

    // SBC A, B
    case 0x98:
    {
        sbc(reg_b);
        pc++;
        return 4;
    }

    // SBC A, C
    case 0x99:
    {
        sbc(reg_c);
        pc++;
        return 4;
    }

    // SBC A, D
    case 0x9A:
    {
        sbc(reg_d);
        pc++;
        return 4;
    }

    // SBC A, E
    case 0x9B:
    {
        sbc(reg_e);
        pc++;
        return 4;
    }

    // SBC A, H
    case 0x9C:
    {
        sbc(reg_h);
        pc++;
        return 4;
    }

    // SBC A, L
    case 0x9D:
    {
        sbc(reg_l);
        pc++;
        return 4;
    }

    // SBC A, [HL]
    case 0x9E:
    {
        sbc(read(get_hl()));
        pc++;
        return 8;
    }

    // SBC A, A
    case 0x9F:
    {
        sbc(reg_a);
        pc++;
        return 4;
    }

    // AND A, B
    case 0xA0:
    {
        and_instr(reg_b);
        pc++;
        return 4;
    }

    // AND A, C
    case 0xA1:
    {
        and_instr(reg_c);
        pc++;
        return 4;
    }

    // AND A, D
    case 0xA2:
    {
        and_instr(reg_d);
        pc++;
        return 4;
    }

    // AND A, E
    case 0xA3:
    {
        and_instr(reg_e);
        pc++;
        return 4;
    }

    // AND A, H
    case 0xA4:
    {
        and_instr(reg_h);
        pc++;
        return 4;
    }

    // AND A, L
    case 0xA5:
    {
        and_instr(reg_l);
        pc++;
        return 4;
    }

    // AND A, [HL]
    case 0xA6:
    {
        and_instr(read(get_hl()));
        pc++;
        return 8;
    }

    // AND A, A
    case 0xA7:
    {
        and_instr(reg_a);
        pc++;
        return 4;
    }

    // XOR A, B
    case 0xA8:
    {
        xor_instr(reg_b);
        pc++;
        return 4;
    }

    // XOR A, C
    case 0xA9:
    {
        xor_instr(reg_c);
        pc++;
        return 4;
    }

    // XOR A, D
    case 0xAA:
    {
        xor_instr(reg_d);
        pc++;
        return 4;
    }

    // XOR A, E
    case 0xAB:
    {
        xor_instr(reg_e);
        pc++;
        return 4;
    }

    // XOR A, H
    case 0xAC:
    {
        xor_instr(reg_h);
        pc++;
        return 4;
    }

    // XOR A, L
    case 0xAD:
    {
        xor_instr(reg_l);
        pc++;
        return 4;
    }

    // XOR A, [HL]
    case 0xAE:
    {
        xor_instr(read(get_hl()));
        pc++;
        return 8;
    }

    // XOR A, A
    case 0xAF:
    {
        xor_instr(reg_a);
        pc++;
        return 4;
    }

    // OR A, B
    case 0xB0:
    {
        or_instr(reg_b);
        pc++;
        return 4;
    }

    // OR A, C
    case 0xB1:
    {
        or_instr(reg_c);
        pc++;
        return 4;
    }

    // OR A, D
    case 0xB2:
    {
        or_instr(reg_d);
        pc++;
        return 4;
    }

    // OR A, E
    case 0xB3:
    {
        or_instr(reg_e);
        pc++;
        return 4;
    }

    // OR A, H
    case 0xB4:
    {
        or_instr(reg_h);
        pc++;
        return 4;
    }

    // OR A, L
    case 0xB5:
    {
        or_instr(reg_l);
        pc++;
        return 4;
    }

    // OR A, [HL]
    case 0xB6:
    {
        or_instr(read(get_hl()));
        pc++;
        return 8;
    }

    // OR A, A
    case 0xB7:
    {
        or_instr(reg_a);
        pc++;
        return 4;
    }

    // CP A, B
    case 0xB8:
    {
        cp(reg_b);
        pc++;
        return 4;
    }

    // CP A, C
    case 0xB9:
    {
        cp(reg_c);
        pc++;
        return 4;
    }

    // CP A, D
    case 0xBA:
    {
        cp(reg_d);
        pc++;
        return 4;
    }

    // CP A, E
    case 0xBB:
    {
        cp(reg_e);
        pc++;
        return 4;
    }

    // CP A, H
    case 0xBC:
    {
        cp(reg_h);
        pc++;
        return 4;
    }

    // CP A, L
    case 0xBD:
    {
        cp(reg_l);
        pc++;
        return 4;
    }

    // CP A, [HL]
    case 0xBE:
    {
        cp(read(get_hl()));
        pc++;
        return 8;
    }

    // CP A, A
    case 0xBF:
    {
        cp(reg_a);
        pc++;
        return 4;
    }

    // RET NZ
    case 0xC0:
    {
        if (!get_z())
        {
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
    case 0xC1:
    {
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
    case 0xC2:
    {
        uint16_t addr = read(pc + 2);
        addr <<= 8;
        addr += read(pc + 1);
        if (!get_z())
        {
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
    case 0xC4:
    {
        uint16_t addr = read(pc + 2);
        addr <<= 8;
        addr += read(pc + 1);
        pc += 3;
        if (!get_z())
        {
            sp -= 1;
            write(sp, (pc >> 8) & 0xFF);
            write(sp, pc & 0xFF);
            pc = addr;
            return 24;
        }
        return 12;
    }

    // PUSH BC
    case 0xC5:
    {
        sp -= 1;
        write(sp, (get_bc() >> 8) & 0xFF);
        sp -= 1;
        write(sp, get_bc() & 0xFF);
        pc++;
        return 16;
    }

    // ADD A, n8
    case 0xC6:
    {
        add(read(pc + 1));
        pc += 2;
        return 8;
    }

    // RST $00
    case 0xC7:
    {
        sp -= 1;
        write(sp, (pc >> 8) & 0xFF);
        sp -= 1;
        write(sp, pc & 0xFF);
        pc = 0;
        return 16;
    }

    // RET Z
    case 0xC8:
    {
        if (get_z())
        {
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
    case 0xC9:
    {
        uint16_t addr = read(sp + 2);
        addr <<= 8;
        addr += read(sp + 1);
        sp += 3;
        pc = addr;
        return 16;
    }

    // JP Z, a16
    case 0xCA:
    {
        if (get_z())
        {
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
    case 0xCB:
    {
        notImplemented("PREFIX");
        pc++;
        return 4;
    }

    // CALL Z, a16
    case 0xCC:
    {
        uint16_t addr = read(pc + 2);
        addr <<= 8;
        addr += read(pc + 1);
        pc += 3;
        if (get_z())
        {
            sp -= 1;
            write(sp, (pc >> 8) & 0xFF);
            write(sp, pc & 0xFF);
            pc = addr;
            return 24;
        }
        return 12;
    }

    // CALL a16
    case 0xCD:
    {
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
    case 0xCE:
    {
        adc(read(pc + 1));
        pc += 2;
        return 8;
    }

    // RST $08
    case 0xCF:
    {
        sp -= 1;
        write(sp, (pc >> 8) & 0xFF);
        sp -= 1;
        write(sp, pc & 0xFF);
        pc = 0x08;
        return 16;
    }

    // RET NC
    case 0xD0:
    {
        if (!get_c())
        {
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
    case 0xD1:
    {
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
    case 0xD2:
    {
        uint16_t addr = read(pc + 2);
        addr <<= 8;
        addr += read(pc + 1);
        if (!get_c())
        {
            pc = addr;
            return 16;
        }
        pc += 3;
        return 12;
    }

    // CALL NC, a16
    case 0xD4:
    {
        uint16_t addr = read(pc + 2);
        addr <<= 8;
        addr += read(pc + 1);
        pc += 3;
        if (!get_c())
        {
            sp -= 1;
            write(sp, (pc >> 8) & 0xFF);
            write(sp, pc & 0xFF);
            pc = addr;
            return 24;
        }
        return 12;
    }

    // PUSH DE
    case 0xD5:
    {
        sp -= 1;
        write(sp, (get_de() >> 8) & 0xFF);
        sp -= 1;
        write(sp, get_de() & 0xFF);
        pc++;
        return 16;
    }

    // SUB A, n8
    case 0xD6:
    {
        sub(read(pc + 1));
        pc += 2;
        return 8;
    }

    // RST $10
    case 0xD7:
    {
        sp -= 1;
        write(sp, (pc >> 8) & 0xFF);
        sp -= 1;
        write(sp, pc & 0xFF);
        pc = 0x10;
        return 16;
    }

    // RET C
    case 0xD8:
    {
        if (get_c())
        {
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
    case 0xD9:
    {
        uint16_t addr = read(sp + 2);
        addr <<= 8;
        addr += read(sp + 1);
        sp += 3;
        pc = addr;
        ime = true;
        return 16;
    }

    // JP C, a16
    case 0xDA:
    {
        if (get_c())
        {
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
    case 0xDC:
    {
        uint16_t addr = read(pc + 2);
        addr <<= 8;
        addr += read(pc + 1);
        pc += 3;
        if (get_c())
        {
            sp -= 1;
            write(sp, (pc >> 8) & 0xFF);
            write(sp, pc & 0xFF);
            pc = addr;
            return 24;
        }
        return 12;
    }

    // SBC A, n8
    case 0xDE:
    {
        sbc(read(pc + 1));
        pc += 2;
        return 8;
    }

    // RST $18
    case 0xDF:
    {
        sp -= 1;
        write(sp, (pc >> 8) & 0xFF);
        sp -= 1;
        write(sp, pc & 0xFF);
        pc = 0x18;
        return 16;
    }

    // LDH [a8], A
    case 0xE0:
    {
        uint16_t addr = 0xFF;
        addr <<= 8;
        addr += read(pc + 1);
        write(addr, reg_a);
        pc += 2;
        return 12;
    }

    // POP HL
    case 0xE1:
    {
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
    case 0xE2:
    {
        uint16_t addr = 0xFF;
        addr <<= 8;
        addr += read(reg_c);
        write(addr, reg_a);
        pc++;
        return 8;
    }

    // PUSH HL
    case 0xE5:
    {
        sp -= 1;
        write(sp, (get_hl() >> 8) & 0xFF);
        sp -= 1;
        write(sp, get_hl() & 0xFF);
        pc++;
        return 16;
    }

    // AND A, n8
    case 0xE6:
    {
        and_instr(read(pc + 1));
        pc += 2;
        return 8;
    }

    // RST $20
    case 0xE7:
    {
        sp -= 1;
        write(sp, (pc >> 8) & 0xFF);
        sp -= 1;
        write(sp, pc & 0xFF);
        pc = 0x20;
        return 16;
    }

    // ADD SP, e8
    case 0xE8:
    {
        const uint16_t old_sp = sp;

        const uint32_t result = static_cast<uint32_t>(old_sp) + static_cast<uint32_t>(read(pc + 1));

        reg_h = (result >> 8) & 0xFF;
        reg_l = result & 0xFF;

        pc += 2;
        return 16;
    }

    // JP HL
    case 0xE9:
    {
        pc = get_hl();
        return 4;
    }

    // LD [a16], A
    case 0xEA:
    {
        uint16_t addr = read(pc + 2);
        addr <<= 8;
        addr += read(pc + 1);
        write(addr, reg_a);
        pc += 3;
        return 16;
    }

    // XOR A, n8
    case 0xEE:
    {
        xor_instr(read(pc + 1));
        pc += 2;
        return 8;
    }

    // RST $28
    case 0xEF:
    {
        sp -= 1;
        write(sp, (pc >> 8) & 0xFF);
        sp -= 1;
        write(sp, pc & 0xFF);
        pc = 0x28;
        return 16;
    }

    // LDH A, [a8]
    case 0xF0:
    {
        uint16_t addr = 0xFF;
        addr <<= 8;
        addr += read(pc + 1);
        reg_a = read(addr);
        pc += 2;
        return 12;
    }

    // POP AF
    case 0xF1:
    {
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
    case 0xF2:
    {
        uint16_t addr = 0xFF;
        addr <<= 8;
        addr += read(reg_c);
        reg_a = read(addr);
        pc++;
        return 8;
    }

    // DI
    case 0xF3:
    {
        ime = 0;
        pc++;
        return 4;
    }

    // PUSH AF
    case 0xF5:
    {
        sp -= 1;
        write(sp, (get_af() >> 8) & 0xFF);
        sp -= 1;
        write(sp, get_af() & 0xFF);
        pc++;
        return 16;
    }

    // OR A, n8
    case 0xF6:
    {
        or_instr(read(pc + 1));
        pc += 2;
        return 8;
    }

    // RST $30
    case 0xF7:
    {
        sp -= 1;
        write(sp, (pc >> 8) & 0xFF);
        sp -= 1;
        write(sp, pc & 0xFF);
        pc = 0x30;
        return 16;
    }

    // LD HL, SP + e8
    case 0xF8:
    {
        uint8_t e = read(pc + 1);
        uint16_t result = sp + e;
        reg_h = (result >> 8) & 0xFF;
        reg_l = result & 0xFF;

        uint32_t sp_low = sp & 0xFF;

        set_z(false);
        set_n(false);
        set_h(((sp_low & 0x0F) + (e & 0x0F)) > 0x0F);
        set_c(sp_low > 0xFF);
        pc += 2;
        return 12;
    }

    // LD SP, HL
    case 0xF9: {
        sp = get_hl();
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
        ime = 1;
        pc++;
        return 4;
    }

    // CP A, n8
    case 0xFE:
    {
        cp(read(pc + 1));
        pc += 2;
        return 8;
    }

    // RST $38
    case 0xFF:
    {
        sp -= 1;
        write(sp, (pc >> 8) & 0xFF);
        sp -= 1;
        write(sp, pc & 0xFF);
        pc = 0x38;
        return 16;
    }

    default:
    {
        notImplemented("Unknown");
        pc++;
        return 0;
    };
    }
}

void Emulator::add(const uint8_t val)
{
    const uint8_t old_a = reg_a;
    const uint16_t result = static_cast<uint16_t>(old_a) + static_cast<uint16_t>(val);

    reg_a = static_cast<uint8_t>(result);

    set_z(reg_a == 0);
    set_n(false);
    set_h(((old_a & 0x0F) + (val & 0x0F)) > 0x0F);
    set_c(result > 0xFF);
}

void Emulator::adc(const uint8_t val)
{
    const uint8_t old_a = reg_a;
    const uint8_t c = get_c() ? 1 : 0;
    const uint16_t result = static_cast<uint16_t>(old_a) + static_cast<uint16_t>(val) + c;

    reg_a = static_cast<uint8_t>(result);

    set_z(reg_a == 0);
    set_n(false);
    set_h(((old_a & 0x0F) + (val & 0x0F) + c) > 0x0F);
    set_c(result > 0xFF);
}

void Emulator::sub(const uint8_t val)
{
    const uint8_t old_a = reg_a;
    const uint16_t result = static_cast<uint16_t>(old_a) - static_cast<uint16_t>(val);

    reg_a = static_cast<uint8_t>(result);

    set_z(reg_a == 0);
    set_n(false);
    set_h(((old_a & 0x0F) - (val & 0x0F)) > 0x0F);
    set_c(result > 0xFF);
}

void Emulator::sbc(const uint8_t val)
{
    const uint8_t old_a = reg_a;
    const uint8_t c = get_c() ? 1 : 0;
    const uint16_t result = static_cast<uint16_t>(old_a) - static_cast<uint16_t>(val) - c;

    reg_a = static_cast<uint8_t>(result);

    set_z(reg_a == 0);
    set_n(false);
    set_h(((old_a & 0x0F) - (val & 0x0F) - c) > 0x0F);
    set_c(result < 0xFF);
}

void Emulator::and_instr(const uint8_t val)
{
    reg_a &= val;
    set_z(reg_a == 0);
    set_n(false);
    set_h(true);
    set_c(false);
}

void Emulator::xor_instr(const uint8_t val)
{
    reg_a ^= val;
    set_z(reg_a == 0);
    set_n(false);
    set_h(false);
    set_c(false);
}

void Emulator::or_instr(const uint8_t val)
{
    reg_a |= val;
    set_z(reg_a == 0);
    set_n(false);
    set_h(false);
    set_c(false);
}

void Emulator::cp(const uint8_t val)
{
    set_z(reg_a == val);
    set_n(true);
    set_h(((reg_a & 0x0F) - (val & 0x0F)) > 0x0F);
    set_c(reg_a < 0xFF);
}
