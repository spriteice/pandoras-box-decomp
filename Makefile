# Rebuilds SCUS_973.99 from the splat output plus src/, and checks it against
# the original. Run inside the gow-decomp WSL distro through tools/limit.sh,
# which keeps it on the project's processors (see docs/build.md):
#     wsl -d gow-decomp -- sh tools/limit.sh make

# The byte match runs on at most two processors.
GOW_JOBS ?= 2
MAKEFLAGS += -j$(GOW_JOBS)

TARGET   := SCUS_973.99
BUILD    := build
ORIG     := disc/$(TARGET)

CROSS    := mips-linux-gnu-
AS       := $(CROSS)as
LD       := $(CROSS)ld
OBJCOPY  := $(CROSS)objcopy

# The game's compiler: SN Systems ee-gcc 2.95.3 build 136, a Windows program,
# with its own assembler. docs/compiler-survey.md says how this was established.
EEGCC    := /opt/compilers/ee-gcc2.95.3-136/bin/ee-gcc.exe
CXXFLAGS := -Os -G0 -fno-exceptions
# What runs the Win32 compiler: Wine, or wibo where Wine cannot run, such as
# inside a GPT subagent's sandbox (docs/subagents.md). Both give the same
# objects, byte for byte.
GOW_WIN32_RUNNER ?= wine
export WINEDEBUG  := -all
export WINEPREFIX := /opt/wineprefix

ASFLAGS  := -EL -march=r5900 -mabi=eabi -G0 -no-pad-sections -Iinclude
LDFLAGS  := -EL -nostdlib --no-check-sections \
            -T $(TARGET).ld \
            -T config/undefined_syms_auto.txt \
            -T config/undefined_funcs_auto.txt \
            -Map $(BUILD)/$(TARGET).map

# Every object the splat linker script names.
O_FILES  := $(shell grep -o '$(BUILD)/[^ ()]*\.o' $(TARGET).ld 2>/dev/null | sort -u)

.PHONY: all check clean
all: check

# GNU as gives every MIPS .text section 16-byte alignment. Functions here are
# 8-aligned, so an assembly segment that starts on an 8-byte boundary would be
# padded out of place; set the alignment the original objects had.
$(BUILD)/%.s.o: %.s
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) -o $@ $<
	$(OBJCOPY) --set-section-alignment .text=8 $@

# Wine takes the relative paths as they are, so this must run from the
# repository root. SN's assembler writes a symbol table whose local-symbol
# count (sh_info) is too low, which GNU ld rejects; objcopy rewrites the
# table without touching code or relocations.
$(BUILD)/%.cpp.o: %.cpp
	@mkdir -p $(dir $@)
	$(GOW_WIN32_RUNNER) $(EEGCC) -c $(CXXFLAGS) -Iinclude -o $@.sn $<
	$(OBJCOPY) $@.sn $@
	@rm -f $@.sn

$(BUILD)/$(TARGET).elf: $(O_FILES) $(TARGET).ld
	$(LD) $(LDFLAGS) -o $@

$(BUILD)/$(TARGET): $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@

check: $(BUILD)/$(TARGET)
	@cmp $(BUILD)/$(TARGET) $(ORIG) && echo "$(TARGET): OK (matches original)"

clean:
	rm -rf $(BUILD)
