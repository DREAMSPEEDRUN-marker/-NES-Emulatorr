#include "cartridge.hpp"
#include <cstring>

bool Cartridge::load(const char* path) {
    valid = false;
    chrRam = false;
    prgRom.clear();
    chrRom.clear();
    errorMessage = "Unable to open ROM file";

    FILE* file = std::fopen(path, "rb");
    if (!file) return false;

    uint8_t header[16];
    if (std::fread(header, 1, sizeof(header), file) != sizeof(header)) {
        errorMessage = "ROM header is incomplete";
        std::fclose(file);
        return false;
    }

    if (std::memcmp(header, "NES\x1A", 4) != 0) {
        errorMessage = "Not a valid iNES ROM";
        std::fclose(file);
        return false;
    }

    // NES 2.0 is deliberately rejected until its extended sizes are supported.
    if ((header[7] & 0x0C) == 0x08) {
        errorMessage = "NES 2.0 format is not supported yet";
        std::fclose(file);
        return false;
    }

    mapper = uint8_t((header[6] >> 4) | (header[7] & 0xF0));
    if (mapper != 0) {
        errorMessage = "Only mapper 0 (NROM) is supported in this build";
        std::fclose(file);
        return false;
    }

    // Ignore legacy garbage in bytes 12-15 when the header is not marked clean.
    if ((header[7] & 0x0C) == 0) {
        header[7] &= 0x0F;
    }

    const size_t prgSize = size_t(header[4]) * 16384;
    const size_t chrSize = size_t(header[5]) * 8192;
    if (prgSize != 16384 && prgSize != 32768) {
        errorMessage = "Mapper 0 requires 16KB or 32KB PRG ROM";
        std::fclose(file);
        return false;
    }

    // Skip an optional 512-byte trainer.
    if (header[6] & 0x04) {
        if (std::fseek(file, 512, SEEK_CUR) != 0) {
            errorMessage = "Could not skip ROM trainer";
            std::fclose(file);
            return false;
        }
    }

    prgRom.resize(prgSize);
    if (std::fread(prgRom.data(), 1, prgSize, file) != prgSize) {
        errorMessage = "PRG ROM data is truncated";
        std::fclose(file);
        return false;
    }

    // A zero CHR size means CHR RAM. Allocate 8KB for the PPU to use later.
    if (chrSize == 0) {
        chrRam = true;
        chrRom.assign(8192, 0);
    } else {
        chrRom.resize(chrSize);
        if (std::fread(chrRom.data(), 1, chrSize, file) != chrSize) {
            errorMessage = "CHR ROM data is truncated";
            std::fclose(file);
            return false;
        }
    }

    std::fclose(file);
    valid = true;
    errorMessage = "OK";
    return true;
}

uint8_t Cartridge::cpuRead(uint16_t address) const {
    if (!valid || address < 0x8000) return 0;
    size_t index = size_t(address - 0x8000);
    if (prgRom.size() == 16384) index &= 0x3FFF;
    return prgRom[index % prgRom.size()];
}

uint8_t Cartridge::ppuRead(uint16_t address) const {
    if (!valid || address >= 0x2000 || chrRom.empty()) return 0;
    return chrRom[address % chrRom.size()];
}


void Cartridge::ppuWrite(uint16_t address, uint8_t value) {
    if (!valid || address >= 0x2000) return;
    // CHR RAM is allocated when the iNES header declares zero CHR banks.
    // CHR ROM remains read-only.
    if (!chrRom.empty() && chrRam) chrRom[address % chrRom.size()] = value;
}
