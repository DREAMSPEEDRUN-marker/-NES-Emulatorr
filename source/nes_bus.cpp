#include "nes_bus.hpp"

NesBus::NesBus() : graphics(cartridge) {}
bool NesBus::loadCartridge(const char* path) { return cartridge.load(path); }

uint8_t NesBus::cpuRead(uint16_t address) {
    if (address < 0x2000) return ram[address & 0x07FF];
    if (address < 0x4000) return graphics.cpuReadRegister(address);
    if (address < 0x4020) return ioRegisters[address - 0x4000];
    if (address >= 0x6000 && address < 0x8000) return 0;
    if (address >= 0x8000) return cartridge.cpuRead(address);
    return 0;
}
void NesBus::cpuWrite(uint16_t address, uint8_t value) {
    if (address < 0x2000) { ram[address & 0x07FF] = value; return; }
    if (address < 0x4000) { graphics.cpuWriteRegister(address, value); return; }
    if (address < 0x4020) { ioRegisters[address - 0x4000] = value; return; }
}
void NesBus::tickCpu(uint8_t cycles) { graphics.tick(uint32_t(cycles) * 3); }
uint8_t NesBus::readCallback(void* context, uint16_t address) {
    return static_cast<NesBus*>(context)->cpuRead(address);
}
void NesBus::writeCallback(void* context, uint16_t address, uint8_t value) {
    static_cast<NesBus*>(context)->cpuWrite(address, value);
}
