#include "emulator.h"
#include <iostream>
#include <format>

uint8_t Emulator::read(const uint16_t addr) const {
    if (addr < 0x8000) {
        return cartridge[addr];
    } else if (addr >= 0x8000 && addr <= 0x9FFF) {
        if (ppu.isVramLocked()) return 0xFF;
        return vram[addr - 0x8000];
    } else if (addr >= 0xC000 && addr <= 0xDFFF) {
        return wram[addr - 0xC000];
    } else if (addr >= 0xE000 && addr <= 0xFDFF) {
        return wram[addr - 0xE000];
    } else if (addr >= 0xFEA0 && addr <= 0xFEFF) {
        // Not Usable region
        if (ppu.isOamLocked()) {
            return 0xFF;
        }
        return 0x00;
    } else if (addr >= 0xFE00 && addr <= 0xFE9F) {
        return ppu.readOam(addr);
    } else if (addr == 0xFF44) {
        return ppu.getLy();
    } else if (addr >= 0xFF80 && addr <= 0xFFFE) {
        return hram[addr - 0xFF80];
    } else if (addr == 0xFFFF) {
        return ie_reg;
    } else if (addr == 0xFF0F) {
        return if_reg;
    }
    notImplemented(std::format("Read {:x}", addr));
    return 0;
}

void Emulator::write(const uint16_t addr, const uint8_t value) {
    if (addr < 0x8000) {
        cartridge[addr] = value;
    } else if (addr >= 0x8000 && addr <= 0x9FFF) {
        if (!ppu.isVramLocked()) {
            vram[addr - 0x8000] = value;
        }
    } else if (addr >= 0xC000 && addr <= 0xDFFF) {
        wram[addr - 0xC000] = value;
    } else if (addr >= 0xE000 && addr <= 0xFDFF) {
        wram[addr - 0xE000] = value;
    } else if (addr >= 0xFE00 && addr <= 0xFE9F) {
        ppu.writeToOam(addr, value);
    } else if (addr >= 0xFEA0 && addr <= 0xFEFF) {
        std::cout << "Not Usable region write." << std::endl;
    } else if (addr == 0xFF01) {
        sb = value;
    } else if (addr == 0xFF02) {
        sc = value;
        if ((sc & (1 << 7)) != 0) {
            std::cout << sb;
            if (sb == '\n') {
                std::cout.flush();
            }
            sc = sc & 0x7F;
            sb = 0xFF; // dummy value
        }
    } else if (addr == 0xFF04) {
        div = 0x00;
    } else if (addr == 0xFF06) {
        tma = value;
    } else if (addr == 0xFF07) {
        tac = value;
    } else if (addr == 0xFF40) {
        ppu.setLcdc(value);
    } else if (addr == 0xFF46) {
        // OAM DMA Write
        uint16_t src_addr = value;
        src_addr <<= 8;
        for (uint8_t i = 0; i <= 0x9F; i++) {
            write(static_cast<uint16_t>(0xFE00 + i), read(src_addr + i));
        }
    } else if (addr >= 0xFF80 && addr <= 0xFFFE) {
        hram[addr - 0xFF80] = value;
    } else if (addr == 0xFFFF) {
        ie_reg = value;
    } else if (addr == 0xFF0F) {
        if_reg = value;
    } else {
        notImplemented(std::format("Write {:x} {:b}", addr, value));
    }
}
