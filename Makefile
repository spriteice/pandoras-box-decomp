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
CXXFLAGS := -Os -G0 -fno-exceptions -g -fno-rtti -fstrict-aliasing -mvu0-use-vf0-vf31
# Keep local labels so the cutter can find constant boundaries.
KEEP_LABELS := -Wa,-L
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
            -T config/link_symbols.txt \
            -Map $(BUILD)/$(TARGET).map

# Every object the splat linker script names.
O_FILES  := $(shell grep -o '$(BUILD)/[^ ()]*\.o' $(TARGET).ld 2>/dev/null | sort -u)
SOURCE_FILES := $(shell find src -type f)
HEADERS  := $(shell find include -type f)
# Each word is a source followed by its colon-separated piece paths.
UNITS := $(shell python3 $(dir $(firstword $(MAKEFILE_LIST)))tools/unit_layout.py)
ifneq ($(.SHELLSTATUS),0)
$(error cannot list translation units)
endif

.PHONY: all check clean objdiff
all: check

define cut_unit
$(BUILD)/$(1).o: $(1) $(HEADERS) Makefile config/toolchain.toml
	@mkdir -p $$(dir $$@)
	$$(GOW_WIN32_RUNNER) $$(EEGCC) -c $$(CXXFLAGS) $$(KEEP_LABELS) -Iinclude -o $$@ $$<

$(2) &: $(BUILD)/$(1).o config/$(TARGET).yaml config/units.toml config/regions.toml \
        config/constants.toml config/symbol_addrs.txt tools/unit_pieces.py tools/unit_layout.py \
        tools/elf32.py tools/elf_writer.py tools/matches.py tools/hash_functions.py
	python3 tools/unit_pieces.py --cut $(patsubst src/%.cpp,%,$(1))
endef

define unit
$(if $(2),$(call cut_unit,$(1),$(2)))
$(BUILD)/$(1).o: $(filter $(basename $(1))/%,$(SOURCE_FILES))
DIFF_BASES += $(if $(2),$(filter %.cpp.o,$(2)),$(BUILD)/$(1).o)
endef
register_unit = $(eval $(call unit,$(firstword $(1)),$(wordlist 2,$(words $(1)),$(1))))
$(foreach u,$(UNITS),$(call register_unit,$(subst :, ,$(u))))
DIFF_TARGETS := $(patsubst $(BUILD)/src/%,$(BUILD)/objdiff/target/%.o,$(basename $(basename $(DIFF_BASES))))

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
	$(GOW_WIN32_RUNNER) $(EEGCC) -c $(CXXFLAGS) $(KEEP_LABELS) -Iinclude -o $@.sn $<
	$(OBJCOPY) $@.sn $@
	@rm -f $@.sn
endef

$(BUILD)/%.cpp.o: %.cpp $(HEADERS)
	$(compile)

$(BUILD)/src/%.o: src/% $(HEADERS)
	$(compile)

$(BUILD)/$(TARGET).elf: $(O_FILES) $(TARGET).ld config/link_symbols.txt
	$(LD) $(LDFLAGS) -o $@

$(BUILD)/$(TARGET): $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@

check: $(BUILD)/$(TARGET)
	@cmp $(BUILD)/$(TARGET) $(ORIG) && echo "$(TARGET): OK (matches original)"
	python3 tools/check_behaviour.py

clean:
	rm -rf $(BUILD)

# The GUI asks for objdiff and the selected linker input.
objdiff: $(DIFF_BASES) $(DIFF_TARGETS)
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
