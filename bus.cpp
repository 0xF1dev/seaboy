#include "emulator.h"
#include <iostream>
#include <format>

uint8_t Emulator::read(const uint16_t addr) const {
    if (addr < 0x8000) {
        return cartridge[addr];
    } else if (addr >= 0x8000 && addr <= 0x9FFF) {
        if (vram_locked) return 0xFF;
        return vram[addr - 0x8000];
    } else if (addr >= 0xC000 && addr <= 0xDFFF) {
        return wram[addr - 0xC000];
    } else if (addr >= 0xFE00 && addr <= 0xFE9F) {
        if (oam_locked) return 0xFF;
        return oam[addr - 0xFE00];
    } else if (addr >= 0xFF80 && addr <= 0xFFFE) {
        return hram[addr - 0xFF80];
    }
    notImplemented(std::format("Read {:x}", addr));
    return 0;
}

void Emulator::write(const uint16_t addr, const uint8_t value) {
    if (addr < 0x8000) {
        cartridge[addr] = value;
    } else if (addr >= 0x8000 && addr <= 0x9FFF && !ppu.isVramLocked()) {
        vram[addr - 0x8000] = value;
    } else if (addr >= 0xC000 && addr <= 0xDFFF) {
        wram[addr - 0xC000] = value;
    } else if (addr >= 0xFE00 && addr <= 0xFE9F && !ppu.isOamLocked()) {
        oam[addr - 0xFE00] = value;
    } else if (addr == 0xFF01) {
        std::cout << value << std::endl;
    } else if (addr == 0xFF40) {
        lcdc = value;

        if (lcdc & 0b01000000) {
            std::copy(vram + 1024, vram + 2047, tilemap);
        } else {
            std::copy(vram + 0, vram + 1023, tilemap);
        }
    } else if (addr >= 0xFF80 && addr <= 0xFFFE) {
        hram[addr - 0xFF80] = value;
    } else {
        notImplemented(std::format("Write {:x} {:b}", addr, value));
    }
}
