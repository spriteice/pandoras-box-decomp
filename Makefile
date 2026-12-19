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
SOURCES  := $(shell find src -type f \( -iname '*.cpp' -o -iname '*.cc' -o -iname '*.cxx' -o -iname '*.c' \))
HEADERS  := $(shell find include -type f)
DIFF_TARGETS := $(patsubst src/%,$(BUILD)/objdiff/target/%.o,$(basename $(SOURCES)))

.PHONY: all check clean objdiff
all: check

# GNU as gives every MIPS .text section 16-byte alignment. Functions here are
# 8-aligned, so an assembly segment that starts on an 8-byte boundary would be
# padded out of place; set the alignment the original objects had.
define assemble
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) -o $@ $(1)
	$(OBJCOPY) --set-section-alignment .text=8 $@
endef

$(BUILD)/%.s.o: %.s
	$(call assemble,$<)

# Wine takes the relative paths as they are, so this must run from the
# repository root. SN's assembler writes a symbol table whose local-symbol
# count (sh_info) is too low, which GNU ld rejects; objcopy rewrites the
# table without touching code or relocations.
define compile
	@mkdir -p $(dir $@)
	$(GOW_WIN32_RUNNER) $(EEGCC) -c $(CXXFLAGS) -Iinclude -o $@.sn $<
	$(OBJCOPY) $@.sn $@
	@rm -f $@.sn
endef

$(BUILD)/%.cpp.o: %.cpp $(HEADERS)
	$(compile)

$(BUILD)/src/%.o: src/% $(HEADERS)
	$(compile)

$(BUILD)/$(TARGET).elf: $(O_FILES) $(TARGET).ld
	$(LD) $(LDFLAGS) -o $@

$(BUILD)/$(TARGET): $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@

check: $(BUILD)/$(TARGET)
	@cmp $(BUILD)/$(TARGET) $(ORIG) && echo "$(TARGET): OK (matches original)"
	python3 tools/check_behaviour.py

clean:
	rm -rf $(BUILD)

# The GUI asks make for objdiff and the selected base object. Use the
# regular C++ rule above, including its objcopy pass, for every base.
objdiff: $(SOURCES:%=$(BUILD)/%.o) $(DIFF_TARGETS)
	python3 tools/objdiff_config.py

# Track the directory too, so removing a function after a split rebuilds
# the target. Expand the wildcard once make knows the unit name ($*).
.SECONDEXPANSION:
$(DIFF_TARGETS): $(BUILD)/objdiff/target/%.o: asm/matchings/% \
        $$(wildcard asm/matchings/$$*/*.s) tools/objdiff_config.py \
        tools/unit_layout.py tools/refmap.py config/$(TARGET).yaml \
        config/symbol_addrs.txt include/macro.inc
	@mkdir -p $(dir $@)
	python3 tools/objdiff_config.py --assembly $* > $@.s
	$(call assemble,$@.s)
	@rm -f $@.s
