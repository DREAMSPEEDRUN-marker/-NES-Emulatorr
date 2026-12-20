#include <switch.h>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <dirent.h>
#include "cpu6502.hpp"
#include "nes_bus.hpp"

static constexpr const char* ROM_DIR = "sdmc:/switch/nes_emulator/roms";
static constexpr int MAX_ROMS = 128;
static char romNames[MAX_ROMS][256];
static int romCount = 0;

static bool hasNesExtension(const char* name) {
    const char* dot = std::strrchr(name, '.');
    if (!dot) return false;
    return std::tolower((unsigned char)dot[1]) == 'n' &&
           std::tolower((unsigned char)dot[2]) == 'e' &&
           std::tolower((unsigned char)dot[3]) == 's' && dot[4] == '\0';
}

static void scanRoms() {
    romCount = 0;
    DIR* dir = opendir(ROM_DIR);
    if (!dir) return;
    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr && romCount < MAX_ROMS) {
        if (entry->d_type == DT_DIR) continue;
        if (!hasNesExtension(entry->d_name)) continue;
        std::snprintf(romNames[romCount], sizeof(romNames[romCount]), "%s", entry->d_name);
        ++romCount;
    }
    closedir(dir);
}

int main(int argc, char* argv[]) {
    consoleInit(nullptr);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    Result rc = fsInitialize();
    bool fsReady = R_SUCCEEDED(rc);
    if (fsReady) fsReady = R_SUCCEEDED(fsdevMountSdmc());

    printf("\x1b[1;36mNES Emulator\x1b[0m\n");
    printf("==============================\n\n");
    if (!fsReady) {
        printf("\x1b[1;31mSD card mount failed\x1b[0m\n");
        printf("Press PLUS to exit.\n");
        while (appletMainLoop()) { padUpdate(&pad); if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break; consoleUpdate(nullptr); }
    } else {
        scanRoms();
        int selected = 0;
        bool running = true;
        while (appletMainLoop() && running) {
            padUpdate(&pad);
            u64 down = padGetButtonsDown(&pad);
            if (down & HidNpadButton_Plus) break;
            if (romCount > 0) {
                if (down & HidNpadButton_Up) selected = (selected + romCount - 1) % romCount;
                if (down & HidNpadButton_Down) selected = (selected + 1) % romCount;
            }
            consoleClear();
            printf("\x1b[1;36mNES Emulator - ROM Browser\x1b[0m\n");
            printf("==============================\n");
            printf("Folder: %s\n\n", ROM_DIR);
            if (romCount == 0) {
                printf("\x1b[1;33mNo .nes files found.\x1b[0m\n\n");
                printf("Create this folder on SD card:\n");
                printf("switch/nes_emulator/roms/\n");
                printf("Copy .nes game files into it.\n");
                printf("\nPress Y to rescan, PLUS to exit.\n");
            } else {
                printf("Found %d ROM file(s):\n\n", romCount);
                for (int i = 0; i < romCount; ++i) {
                    printf("%s %s\n", i == selected ? ">" : " ", romNames[i]);
                }
                printf("\nUP/DOWN: select   A: load   Y: rescan\n");
            }
            printf("PLUS: exit\n");
            if (down & HidNpadButton_Y) scanRoms();
            if (romCount > 0 && (down & HidNpadButton_A)) {
                char fullPath[512];
                std::snprintf(fullPath, sizeof(fullPath), "%s/%s", ROM_DIR, romNames[selected]);
                NesBus bus;
                Cpu6502 cpu({&bus, NesBus::readCallback, NesBus::writeCallback});
                consoleClear();
                printf("Loading: %s\n\n", romNames[selected]);
                if (bus.loadCartridge(fullPath)) {
                    cpu.reset();
                    printf("\x1b[1;32mROM loaded successfully.\x1b[0m\n");
                    printf("Mapper: %u\n", bus.mapperId());
                    printf("Reset vector: $%04X\n", cpu.pc());
                    printf("\nGameplay/render loop is not implemented yet.\n");
                } else {
                    printf("\x1b[1;31mCould not load ROM.\x1b[0m\n");
                    printf("Reason: %s\n", bus.cartridgeError());
                }
                printf("\nPress B to return to ROM list.\n");
                while (appletMainLoop()) {
                    padUpdate(&pad);
                    u64 wait = padGetButtonsDown(&pad);
                    if (wait & HidNpadButton_B) break;
                    if (wait & HidNpadButton_Plus) { running = false; break; }
                    consoleUpdate(nullptr);
                }
            }
            consoleUpdate(nullptr);
        }
        fsdevUnmountDevice("sdmc");
    }
    fsExit();
    padExit();
    consoleExit(nullptr);
    return 0;
}

