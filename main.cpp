#include <iostream>
#include <SFML/Graphics.hpp>
#include "emulator.h"

int main() {
    std::cout << "Hello, World!" << std::endl;

    Emulator emulator;

    emulator.loadCartridge("../test.gb");

    sf::RenderWindow window(sf::VideoMode({160 * 4, 144 * 4}), emulator.title + " - Seaboy");
    window.setFramerateLimit(60);

    while (window.isOpen()) {
        while (const std::optional event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) {
                window.close();
            }
        }
        emulator.step();
        emulator.handleHalt();
    }

    return 0;
}
