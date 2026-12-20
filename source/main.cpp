#include <switch.h>
#include <cstdio>
#include "cpu6502.hpp"
#include "nes_bus.hpp"

int main(int argc, char* argv[]) {
    consoleInit(nullptr);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    Result rc = fsInitialize();
    bool fsReady = R_SUCCEEDED(rc);
    if (fsReady) fsReady = R_SUCCEEDED(fsdevMountSdmc());

    NesBus bus;
    Cpu6502 cpu({&bus, NesBus::readCallback, NesBus::writeCallback});

    printf("\x1b[1;36mNES Emulator\x1b[0m\n");
    printf("==============================\n\n");
    printf("CPU: MOS 6502 / Ricoh 2A03\n");
    printf("Memory bus: integrated\n");
    printf("PPU: register and scanline core\n");
    printf("Cartridge: iNES mapper 0\n\n");

    const char* romPath = "sdmc:/switch/nes_emulator/roms/game.nes";
    bool romLoaded = fsReady && bus.loadCartridge(romPath);
    if (romLoaded) {
        cpu.reset();
        printf("\x1b[1;32mROM loaded\x1b[0m\n");
        printf("Mapper: 0 (NROM)\n");
        printf("Reset vector: $%04X\n", cpu.pc());
        printf("PPU framebuffer: 256 x 240\n\n");
        printf("Rendering core is in development.\n");
        printf("Gameplay is not ready yet.\n\n");
    } else {
        printf("\x1b[1;33mROM not loaded\x1b[0m\n");
        printf("Expected: %s\n", romPath);
        printf("Status: %s\n\n", fsReady ? bus.cartridgeError() : "SD card mount failed");
    }

    printf("Press PLUS to exit.\n");
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
        consoleUpdate(nullptr);
    }
    if (fsReady) fsdevUnmountDevice("sdmc");
    fsExit();
    padExit();
    consoleExit(nullptr);
    return 0;
}
