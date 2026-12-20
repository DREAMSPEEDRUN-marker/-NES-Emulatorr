#pragma once
#include "cartridge.hpp"
#include "ppu.hpp"
#include <cstdint>

class NesBus {
public:
    NesBus();
    bool loadCartridge(const char* path);
    uint8_t cpuRead(uint16_t address);
    void cpuWrite(uint16_t address, uint8_t value);
    void tickCpu(uint8_t cpuCycles);
    static uint8_t readCallback(void* context, uint16_t address);
    static void writeCallback(void* context, uint16_t address, uint8_t value);
    bool hasCartridge() const { return cartridge.loaded(); }
    const char* cartridgeError() const { return cartridge.error(); }
    uint8_t mapperId() const { return cartridge.mapperId(); }
    Ppu& ppu() { return graphics; }

private:
    uint8_t ram[2048]{};
    uint8_t ioRegisters[0x20]{};
    Cartridge cartridge;
    Ppu graphics;
};
