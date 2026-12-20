# Nintendo Switch homebrew project
# Requires devkitA64, libnx and the devkitPro toolchain.
.SUFFIXES:
.PHONY: all clean

TARGET := nes_emulator
BUILD := build
SOURCES := source
INCLUDES :=
CXX := aarch64-none-elf-g++
CC := aarch64-none-elf-gcc
AS := aarch64-none-elf-as

ARCH := -march=armv8-a+crc+crypto -mtune=cortex-a57  -fPIE
CFLAGS := -g -Wall -O2 -ffunction-sections -fdata-sections $(ARCH) $(INCLUDES)
CXXFLAGS := $(CFLAGS) -std=gnu++17
LDFLAGS := -specs=$(DEVKITPRO)/libnx/switch.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)
LIBS := -lnx

CFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
OBJS := $(addprefix $(BUILD)/,$(CFILES:.c=.o) $(CPPFILES:.cpp=.o) $(SFILES:.s=.o))
VPATH := $(SOURCES)

.PHONY: all clean
all: $(TARGET).nro

$(TARGET).elf: $(OBJS)
	$(CXX) $(LDFLAGS) $(OBJS) $(LIBS) -o $@

$(TARGET).nro: $(TARGET).elf
	nacptool --create "NES Emulator" "OpenAI" "0.1.0" $(TARGET).nacp
	elf2nro $< $@ --icon=icon.jpg --nacp=$(TARGET).nacp

$(BUILD)/%.o: %.cpp
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD)/%.o: %.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.s
	@mkdir -p $(BUILD)
	$(AS) $(ARCH) -c $< -o $@

clean:
	rm -rf $(BUILD) $(TARGET).elf $(TARGET).nro $(TARGET).nacp
