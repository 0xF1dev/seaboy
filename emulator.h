#ifndef SEABOY_EMULATOR_H
#define SEABOY_EMULATOR_H
#include <cstdint>
#include <string>
#include <vector>
#include <iostream>
#include <SFML/Graphics.hpp>

#include "ppu.h"

class Emulator {
private:
    uint8_t reg_a = 0;
    uint8_t reg_f = 0;
    uint8_t reg_b = 0;
    uint8_t reg_c = 0;
    uint8_t reg_d = 0;
    uint8_t reg_e = 0;
    uint8_t reg_h = 0;
    uint8_t reg_l = 0;
    unsigned long int pc = 0x100;
    uint16_t sp = 0xFFFE;
    std::vector<uint8_t> stack;
    std::vector<uint8_t> cartridge;

    bool ime;

    uint8_t hram[127];
    uint8_t wram[8192];
    uint8_t vram[8192];
    uint8_t oam[160];

    PPU ppu;

    static bool notImplemented(std::string val) {
        std::cerr << "Not implemented: " << val << std::endl;
        return false;
    }

    void add(uint8_t val);
    void adc(uint8_t val);
    void sub(uint8_t val);
    void sbc(uint8_t val);
    void and_instr(uint8_t val);
    void xor_instr(uint8_t val);
    void or_instr(uint8_t val);
    void cp(uint8_t val);

public:
    Emulator() = default;

    bool loadCartridge(const std::string &path);

    uint8_t step();

    [[nodiscard]] uint8_t read(uint16_t addr) const;

    void write(uint16_t addr, uint8_t value);

    [[nodiscard]] uint16_t get_bc() const { return (static_cast<uint16_t>(reg_b) << 8) | reg_c; }
    [[nodiscard]] uint16_t get_de() const { return (static_cast<uint16_t>(reg_d) << 8) | reg_e; }
    [[nodiscard]] uint16_t get_hl() const { return (static_cast<uint16_t>(reg_h) << 8) | reg_l; }
    [[nodiscard]] uint16_t get_af() const { return (static_cast<uint16_t>(reg_a) << 8) | reg_f; }

    void set_z(const bool value) { if (value) { reg_f |= (1 << 7); } else { reg_f &= ~(0 << 7); } }
    void set_n(const bool value) { if (value) { reg_f |= (1 << 6); } else { reg_f &= ~(0 << 6); } }
    void set_h(const bool value) { if (value) { reg_f |= (1 << 5); } else { reg_f &= ~(0 << 5); } }
    void set_c(const bool value) { if (value) { reg_f |= (1 << 4); } else { reg_f &= ~(0 << 4); } }

    [[nodiscard]] bool get_z() const { return (reg_f & 0b10000000) != 0; }
    [[nodiscard]] bool get_n() const { return (reg_f & 0b01000000) != 0; }
    [[nodiscard]] bool get_h() const { return (reg_f & 0b00100000) != 0; }
    [[nodiscard]] bool get_c() const { return (reg_f & 0b00010000) != 0; }

    std::string title;
};

#endif //SEABOY_EMULATOR_H
