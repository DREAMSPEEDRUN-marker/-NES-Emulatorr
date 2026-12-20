# NES Emulator for Nintendo Switch

A clean homebrew project for Nintendo Switch. No HOST branding.

## Current stage
This starter builds a launchable `.nro` shell. It is not yet an NES emulator.
The next stages are the 6502 CPU, NES memory map, PPU, APU, controller input,
ROM loader, and save states.

## Build
Build with the devkitPro `devkita64` environment:

```sh
make
```

The output is `nes_emulator.nro`.

## GitHub Actions
Push this repository to GitHub and run the workflow from the Actions tab.
Download the `nes-emulator-nro` artifact and copy the NRO to:
`/switch/nes_emulator/nes_emulator.nro`


## Stage 2: MOS 6502 CPU core
Added `source/cpu6502.hpp` and `source/cpu6502.cpp`:
- 8-bit registers, status flags and stack
- reset vector, NMI and IRQ entry points
- official instruction set and addressing modes
- NES 2A03 arithmetic behavior (decimal mode disabled)
- instruction cycle counts, including branch/page-cross penalties

The CPU is a standalone core with a callback-based memory bus. The next step
is to connect it to the NES CPU memory map and cartridge mapper. Undocumented
opcodes, cycle-exact bus behavior, PPU/APU, ROM loading and save states are
not implemented yet.


## Stage 3: NES bus and iNES cartridge loader
Added:
- 2KB internal RAM and its mirrors at `$0000-$1FFF`
- PPU register address placeholders at `$2000-$3FFF`
- NROM / mapper 0 PRG ROM mapping at `$8000-$FFFF`
- iNES 1.0 header parsing, optional trainer skipping, PRG and CHR data loading
- SD card ROM path: `/switch/nes_emulator/roms/game.nes`
- CPU reset-vector connection to the loaded cartridge

Current limitation: only mapper 0 is accepted. PPU register behavior, rendering,
APU, controller ports, and actual gameplay are not implemented yet. CPU execution
is intentionally paused after loading because the PPU/APU timing loop is not ready.


## Stage 4: PPU foundation
Added a first-pass PPU core:
- CPU-visible PPU register reads/writes, scroll/address latches and buffered PPUDATA reads
- nametable and palette memory
- CHR-ROM reads and CHR-RAM writes
- 256x240 RGBA framebuffer
- scanline timing, vblank flag and frame-ready notification
- basic background tile and 8x8 sprite drawing

Important limitations: this is not a cycle-accurate PPU. Current nametable mirroring
is a simplified horizontal layout; cartridge mirroring metadata is not yet applied.
Sprite priority/overflow, exact scrolling, sprite flips/8x16 mode, odd-frame timing,
NMI signaling, color emphasis and many rendering edge cases still need work.
The main app remains a diagnostic shell and does not yet present the framebuffer
on screen or run the CPU/PPU continuously.
