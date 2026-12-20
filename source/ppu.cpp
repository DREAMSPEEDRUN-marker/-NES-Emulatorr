#include "ppu.hpp"

static const uint32_t NES_PALETTE[64] = {
    0x666666,0x002A88,0x1412A7,0x3B00A4,0x5C007E,0x6E0040,0x6C0600,0x561D00,
    0x333500,0x0B4800,0x005200,0x004F08,0x00404D,0x000000,0x000000,0x000000,
    0xADADAD,0x155FD9,0x4240FF,0x7527FE,0xA01ACC,0xB71E7B,0xB53120,0x994E00,
    0x6B6D00,0x388700,0x0C9300,0x008F32,0x007C8D,0x000000,0x000000,0x000000,
    0xFFFFFF,0x64B0FF,0x9290FF,0xC676FF,0xF36AFF,0xFE6ECC,0xFE8170,0xEA9E22,
    0xBCBE00,0x88D800,0x5CE430,0x45E082,0x48CDDE,0x4F4F4F,0x000000,0x000000,
    0xFFFFFF,0xC0DFFF,0xD3D2FF,0xE8C8FF,0xFBC2FF,0xFEC4EA,0xFECCC5,0xF7D8A5,
    0xE4E594,0xCFEF96,0xBDF4AB,0xB3F2CC,0xB5EBF2,0xB8B8B8,0x000000,0x000000
};

Ppu::Ppu(Cartridge& cart) : cartridge(cart) {}

uint8_t Ppu::ppuRead(uint16_t address) {
    address &= 0x3FFF;
    if (address < 0x2000) return cartridge.ppuRead(address);
    if (address < 0x3F00) {
        uint16_t a = uint16_t((address - 0x2000) & 0x0FFF);
        // Horizontal mirroring is used as the current NROM default.
        uint16_t table = (a >> 10) & 3;
        uint16_t offset = a & 0x03FF;
        uint16_t physical = uint16_t((table & 1) * 0x400 + offset);
        return nametable[physical & 0x07FF];
    }
    uint8_t index = uint8_t(address & 0x1F);
    if ((index & 0x13) == 0x10) index &= 0x0F;
    return palette[index] & 0x3F;
}

void Ppu::ppuWrite(uint16_t address, uint8_t value) {
    address &= 0x3FFF;
    if (address < 0x2000) {
        cartridge.ppuWrite(address, value);
    } else if (address < 0x3F00) {
        uint16_t a = uint16_t((address - 0x2000) & 0x0FFF);
        uint16_t table = (a >> 10) & 3;
        uint16_t offset = a & 0x03FF;
        uint16_t physical = uint16_t((table & 1) * 0x400 + offset);
        nametable[physical & 0x07FF] = value;
    } else {
        uint8_t index = uint8_t(address & 0x1F);
        if ((index & 0x13) == 0x10) index &= 0x0F;
        palette[index] = value & 0x3F;
    }
}

uint8_t Ppu::cpuReadRegister(uint16_t address) {
    address = uint16_t(0x2000 | (address & 7));
    uint8_t result = openBus;
    switch (address) {
    case 0x2002:
        result = uint8_t((status & 0xE0) | (openBus & 0x1F));
        status &= uint8_t(~0x80);
        writeToggle = false;
        break;
    case 0x2004:
        result = oam[oamAddress];
        break;
    case 0x2007: {
        uint16_t current = v & 0x3FFF;
        uint8_t fetched = ppuRead(current);
        if (current < 0x3F00) {
            result = readBuffer;
            readBuffer = fetched;
        } else {
            result = fetched;
            readBuffer = ppuRead(uint16_t(current - 0x1000));
        }
        v = uint16_t(v + ((ctrl & 0x04) ? 32 : 1));
        break;
    }
    default:
        break;
    }
    openBus = result;
    return result;
}

void Ppu::cpuWriteRegister(uint16_t address, uint8_t value) {
    address = uint16_t(0x2000 | (address & 7));
    openBus = value;
    switch (address) {
    case 0x2000:
        ctrl = value;
        t = uint16_t((t & 0xF3FF) | ((value & 3) << 10));
        break;
    case 0x2001: mask = value; break;
    case 0x2003: oamAddress = value; break;
    case 0x2004: oam[oamAddress++] = value; break;
    case 0x2005:
        if (!writeToggle) {
            fineX = value & 7;
            t = uint16_t((t & 0x7FE0) | (value >> 3));
        } else {
            t = uint16_t((t & 0x0C1F) | ((value & 7) << 12) | ((value & 0xF8) << 2));
        }
        writeToggle = !writeToggle;
        break;
    case 0x2006:
        if (!writeToggle) t = uint16_t((t & 0x00FF) | ((value & 0x3F) << 8));
        else { t = uint16_t((t & 0x7F00) | value); v = t; }
        writeToggle = !writeToggle;
        break;
    case 0x2007:
        ppuWrite(v & 0x3FFF, value);
        v = uint16_t(v + ((ctrl & 0x04) ? 32 : 1));
        break;
    default: break;
    }
}

uint32_t Ppu::color(uint8_t index) const {
    uint32_t rgb = NES_PALETTE[index & 0x3F];
    if (mask & 0xE0) {
        // Greyscale/emphasis are approximated until color emphasis is modeled.
        if (mask & 1) rgb &= 0x303030;
    }
    return 0xFF000000 | rgb;
}

void Ppu::renderScanline(int y) {
    if (y < 0 || y >= 240) return;
    const bool showBg = (mask & 0x08) != 0;
    const bool showSprites = (mask & 0x10) != 0;
    const int bgPatternBase = (ctrl & 0x10) ? 0x1000 : 0x0000;
    const int baseX = (t & 0x001F) * 8 + fineX;
    const int baseY = ((t >> 5) & 0x1F) * 8 + ((t >> 12) & 7);

    for (int x = 0; x < 256; ++x) {
        uint8_t pixel = 0;
        uint8_t paletteIndex = 0;
        if (showBg && (x >= 8 || (mask & 0x02))) {
            int worldX = (baseX + x) % 512;
            int worldY = (baseY + y) % 480;
            int tableX = worldX / 256;
            int tableY = worldY / 240;
            int localX = worldX & 255;
            int localY = worldY % 240;
            int nt = ((tableY & 1) * 2 + (tableX & 1));
            int tileX = localX / 8, tileY = localY / 8;
            uint8_t tile = nametable[(nt & 1) * 0x400 + tileY * 32 + tileX];
            int row = localY & 7, col = 7 - (localX & 7);
            uint16_t pattern = uint16_t(bgPatternBase + tile * 16 + row);
            uint8_t lo = ppuRead(pattern);
            uint8_t hi = ppuRead(uint16_t(pattern + 8));
            pixel = uint8_t(((lo >> col) & 1) | (((hi >> col) & 1) << 1));
            if (pixel) {
                int attrAddr = (nt & 1) * 0x400 + 0x3C0 + (tileY / 4) * 8 + tileX / 4;
                uint8_t attr = nametable[attrAddr];
                int shift = ((tileY & 2) << 1) | (tileX & 2);
                paletteIndex = uint8_t((attr >> shift) & 3);
            }
        }
        uint8_t pal = pixel ? ppuRead(uint16_t(0x3F00 + paletteIndex * 4 + pixel))
                            : ppuRead(0x3F00);
        frame[y * 256 + x] = color(pal);
    }

    // Basic 8x8 sprite pass (priority, flips and 8x16 mode are future refinements).
    if (showSprites) {
        int visible = 0;
        for (int i = 0; i < 64 && visible < 8; ++i) {
            int sy = int(oam[i * 4]) + 1;
            int sx = oam[i * 4 + 3];
            if (y < sy || y >= sy + 8) continue;
            ++visible;
            uint8_t tile = oam[i * 4 + 1];
            uint8_t attr = oam[i * 4 + 2];
            int row = y - sy;
            if (attr & 0x80) row = 7 - row;
            int base = (ctrl & 0x08) ? 0x1000 : 0;
            uint16_t pattern = uint16_t(base + tile * 16 + row);
            uint8_t lo = ppuRead(pattern), hi = ppuRead(uint16_t(pattern + 8));
            for (int px = 0; px < 8; ++px) {
                int screenX = sx + px;
                if (screenX < 0 || screenX >= 256 || (screenX < 8 && !(mask & 0x04))) continue;
                int bit = (attr & 0x40) ? px : 7 - px;
                uint8_t sp = uint8_t(((lo >> bit) & 1) | (((hi >> bit) & 1) << 1));
                if (!sp) continue;
                if ((attr & 0x20) && showBg) continue; // behind-background priority (approx.)
                uint8_t pal = ppuRead(uint16_t(0x3F10 + (attr & 3) * 4 + sp));
                frame[y * 256 + screenX] = color(pal);
            }
        }
    }
}

void Ppu::tick(uint32_t cycles) {
    while (cycles--) {
        ++dot;
        if (scanline == 241 && dot == 1) {
            status |= 0x80;
            frameReady = true;
        }
        if (scanline == 261 && dot == 1) status &= uint8_t(~0xE0);
        if (scanline >= 0 && scanline < 240 && dot == 260) renderScanline(scanline);
        if (dot >= 341) {
            dot = 0;
            ++scanline;
            if (scanline > 261) scanline = 0;
        }
    }
}
bool Ppu::takeFrameReady() {
    bool ready = frameReady;
    frameReady = false;
    return ready;
}
