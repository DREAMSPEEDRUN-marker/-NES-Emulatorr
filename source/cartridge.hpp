#pragma once
#include <cstdint>
#include <cstdio>
#include <vector>

class Cartridge {
public:
    bool load(const char* path);
    bool loaded() const { return valid; }
    uint8_t cpuRead(uint16_t address) const;
    uint8_t ppuRead(uint16_t address) const;
    void ppuWrite(uint16_t address, uint8_t value);
    const char* error() const { return errorMessage; }
    uint8_t mapperId() const { return mapper; }

private:
    bool valid = false;
    bool chrRam = false;
    uint8_t mapper = 0;
    const char* errorMessage = "No ROM loaded";
    std::vector<uint8_t> prgRom;
    std::vector<uint8_t> chrRom;
};
