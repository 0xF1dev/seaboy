#include "ppu.h"

#include <iostream>

void PPU::setLcdc(const uint8_t value) {
    lcdc = value;
}

bool PPU::isLcdEnabled() const {
    return (lcdc & (1 << 7)) != 0;
}

uint16_t PPU::getWindowTileMapAddr() const {
    return (lcdc & (1 << 6)) ? 0x9C00 : 0x9800;
}

bool PPU::isWindowEnabled() const {
    return (lcdc & (1 << 5)) != 0;
}

uint16_t PPU::getTileDataAddr() const {
    return (lcdc & (1 << 4)) ? 0x8000 : 0x8800;
}

bool PPU::isTileDataSigned() const {
    return (lcdc & (1 << 4)) == 0;
}

uint16_t PPU::getBgTileMapAddr() const {
    return (lcdc & (1 << 3)) ? 0x9C00 : 0x9800;
}

uint8_t PPU::getSpriteHeight() const {
    return (lcdc & (1 << 2)) ? 16 : 8;
}

bool PPU::isSpriteEnabled() const { return (lcdc & (1 << 1)) != 0; }

bool PPU::isBgWindowEnabled() const { return (lcdc & (1 << 0)) != 0; }

bool PPU::isVramLocked() const {
    return (!isLcdEnabled() || state != MODE_3_DRAWING);
}

bool PPU::isOamLocked() const {
    return (!isLcdEnabled() || (state != MODE_3_DRAWING && state != MODE_2_OAM_SCAN));
}

void PPU::writeToOam(const uint16_t addr, const uint8_t value) {
    if (!isOamLocked()) {
        oam[addr - 0xFE00] = value;
    }
}

uint8_t PPU::readOam(const uint16_t addr) const {
    if (!isOamLocked()) {
        return oam[addr - 0xFE00];
    }
    return 0xFF;
}

void PPU::setPixel(const int x, const int y, const uint8_t colorIndex) {
    const int index = (y * 160 + x) * 4;
    const sf::Color color = Palette[colorIndex & 0x03];

    pixelBuffer[index + 0] = color.r;
    pixelBuffer[index + 1] = color.g;
    pixelBuffer[index + 2] = color.b;
    pixelBuffer[index + 3] = 255;
}

void PPU::render(sf::RenderWindow &window) {
    texture.update(pixelBuffer.data());
    window.draw(sprite);
}

void PPU::oamScan() {
    uint8_t sprites = 0;
    // scan max 10 objs
    for (uint8_t i = 0; i < 40; i++) {
        const uint8_t index = i * 4;

        if (const uint8_t y_byte = oam[index]; (ly + 16 >= y_byte) && (ly + 16 < y_byte + getSpriteHeight())) {
            OAMEntry entry{};
            entry.y_byte = y_byte;
            entry.x_byte = oam[index + 1];
            entry.tile = oam[index + 2];
            const uint8_t attrs = oam[index + 3];
            entry.priority = (attrs & (1 << 7)) != 0;
            entry.flip_y = (attrs & (1 << 6)) != 0;
            entry.flip_x = (attrs & (1 << 5)) != 0;
            entry.palette = (attrs & (1 << 4)) != 0;
            oam_buffer[sprites++] = entry;
            if (sprites == 10) break;
        }
    }

    sprite_count = sprites;
}

void PPU::step(uint16_t cpu_cycles) {
    if (!isLcdEnabled()) return;
    cycles += cpu_cycles;

    switch (state) {
        case MODE_2_OAM_SCAN: {
            if (cpu_cycles >= 80) {
                cpu_cycles -= 80;
                oamScan();
                state = MODE_3_DRAWING;
            }
            break;
        }

        case MODE_3_DRAWING: {
        }
    }
}
