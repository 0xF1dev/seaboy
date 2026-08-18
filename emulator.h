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

    bool ime{};
    bool halt{};
    uint8_t ie_reg{};
    uint8_t if_reg{};

    bool halt_bug{};
    bool trigger{};
    uint16_t temp_pc{};

    uint8_t hram[127]{};
    uint8_t wram[8192]{};
    uint8_t vram[8192]{};

    uint16_t clock{};

    PPU ppu;

    uint8_t sb{}; // serial data
    uint8_t sc{}; // serial control

    // timer regs
    uint8_t tac{};
    uint8_t tma{};
    uint8_t tima{};
    uint8_t div{};

    static bool notImplemented(const std::string& val) {
        std::cerr << "Not implemented: " << val << std::endl;
        return false;
    }

    uint8_t stepInstr();

    void add(uint8_t val);
    void adc(uint8_t val);
    void sub(uint8_t val);
    void sbc(uint8_t val);
    void andInstr(uint8_t val);
    void xorInstr(uint8_t val);
    void orInstr(uint8_t val);
    void cp(uint8_t val);

public:
    Emulator() = default;

    bool loadCartridge(const std::string &path);

    void step();

    [[nodiscard]] uint8_t read(uint16_t addr) const;

    void write(uint16_t addr, uint8_t value);

    [[nodiscard]] uint16_t getBc() const { return (static_cast<uint16_t>(reg_b) << 8) | reg_c; }
    [[nodiscard]] uint16_t getDe() const { return (static_cast<uint16_t>(reg_d) << 8) | reg_e; }
    [[nodiscard]] uint16_t getHl() const { return (static_cast<uint16_t>(reg_h) << 8) | reg_l; }
    [[nodiscard]] uint16_t getAf() const { return (static_cast<uint16_t>(reg_a) << 8) | reg_f; }

    void setZ(const bool value) { if (value) { reg_f |= (1 << 7); } else { reg_f &= ~(0 << 7); } }
    void setN(const bool value) { if (value) { reg_f |= (1 << 6); } else { reg_f &= ~(0 << 6); } }
    void setH(const bool value) { if (value) { reg_f |= (1 << 5); } else { reg_f &= ~(0 << 5); } }
    void setC(const bool value) { if (value) { reg_f |= (1 << 4); } else { reg_f &= ~(0 << 4); } }

    [[nodiscard]] bool getZ() const { return (reg_f & 0b10000000) != 0; }
    [[nodiscard]] bool getN() const { return (reg_f & 0b01000000) != 0; }
    [[nodiscard]] bool getH() const { return (reg_f & 0b00100000) != 0; }
    [[nodiscard]] bool getC() const { return (reg_f & 0b00010000) != 0; }

    void handleHalt() {
        if (trigger) {
            pc = temp_pc;
            trigger = false;
        }
    }

    void interrupt(const uint8_t bit) { if_reg |= (1 << bit); }

    std::string title;
};

#endif //SEABOY_EMULATOR_H
