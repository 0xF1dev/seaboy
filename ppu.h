//
// Created by giacomo on 18/08/26.
//

#ifndef SEABOY_PPU_H
#define SEABOY_PPU_H
#include <array>
#include <cstdint>
#include <SFML/Graphics.hpp>

enum PPU_STATES {
    MODE_0_HBLANK,
    MODE_1_VBLANK,
    MODE_2_OAM_SCAN,
    MODE_3_DRAWING,
    NONE,
};

constexpr sf::Color Palette[4] = {
    sf::Color(155, 188, 15),
    sf::Color(139, 172, 15),
    sf::Color(48,  98,  48),
    sf::Color(15,  56,  15)
};

struct OAMEntry {
    uint8_t y_byte; // y_screen = y_byte + 16
    uint8_t x_byte; // x_screen = x_byte + 8
    uint8_t tile;
    // attrs
    bool priority;
    bool flip_y;
    bool flip_x;
    bool palette; // false = OBP0, true = OBP1
};

class PPU {
private:
    uint8_t lcdc = 0x91;

    uint8_t oam[160]{};

    uint8_t tilemap[1024]{};

    PPU_STATES state;
    uint8_t ly{};
    uint8_t scx{};
    uint8_t scy{};

    OAMEntry oam_buffer[10]{};
    uint8_t sprite_count{};

    uint16_t cycles{};

    std::array<uint8_t, 160 * 144 * 4> pixelBuffer{};
    sf::Texture texture{sf::Vector2u{160, 144}};
    sf::Sprite sprite{texture};
public:
    PPU() : state(MODE_2_OAM_SCAN) {
        texture.setSmooth(false);
        sprite.setScale({4, 4});
    }

    void setLcdc(uint8_t value);

    uint8_t getLy() const { return ly; };

    bool isLcdEnabled() const;

    uint16_t getWindowTileMapAddr() const;

    bool isWindowEnabled() const;

    uint16_t getTileDataAddr() const;

    bool isTileDataSigned() const;

    uint16_t getBgTileMapAddr() const;

    uint8_t getSpriteHeight() const;

    bool isSpriteEnabled() const;

    bool isBgWindowEnabled() const;

    bool isVramLocked() const;

    bool isOamLocked() const;

    void writeToOam(uint16_t addr, uint8_t value);

    uint8_t readOam(uint16_t addr) const;

    void setPixel(int x, int y, uint8_t colorIndex);

    void render(sf::RenderWindow& window);

    void oamScan();

    void step(uint16_t cycles);
};

#endif //SEABOY_PPU_H
