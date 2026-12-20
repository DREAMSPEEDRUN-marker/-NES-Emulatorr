#pragma once
#include "cartridge.hpp"
#include <cstdint>

class Ppu {
public:
    explicit Ppu(Cartridge& cart);
    uint8_t cpuReadRegister(uint16_t address);
    void cpuWriteRegister(uint16_t address, uint8_t value);
    void tick(uint32_t ppuCycles);
    const uint32_t* framebuffer() const { return frame; }
    bool takeFrameReady();

private:
    Cartridge& cartridge;
    uint8_t nametable[2048]{};
    uint8_t palette[32]{};
    uint8_t oam[256]{};
    uint32_t frame[256 * 240]{};

    uint8_t ctrl = 0, mask = 0, status = 0, oamAddress = 0;
    uint8_t readBuffer = 0, openBus = 0;
    uint16_t v = 0, t = 0;
    uint8_t fineX = 0;
    bool writeToggle = false;
    int scanline = 261;
    int dot = 0;
    bool frameReady = false;

    uint8_t ppuRead(uint16_t address);
    void ppuWrite(uint16_t address, uint8_t value);
    void renderScanline(int y);
    uint32_t color(uint8_t index) const;
};
