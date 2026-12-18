# dock.mk - build rules of a Dock package. A package Makefile names its components and includes this file:
#
#     PKG   := hello                 # output build/hello.cpk (package.json describes the package)
#     COMPS := main                  # components, in the order of package.json "components"
#     main_KIND := app               # app | skin | resident | input | popup   (execution slot + RAM window + linker script)
#     main_SRCS := main.c
#     include ../../sdk/dock.mk
#
# A skin package with an app component:  COMPS := face menu   face_KIND := skin  menu_KIND := app ...
# <comp>_RAM_TOP := 1  (app components) links .data/.bss at the top of the RAM window: the canvas keeps 76 rows.
# <comp>_LDS := my.ld  (app components) an own linker script, e.g. apptop.ld with a bigger WRAM at the top of the window
#                      (0x20009600 - size): the canvas keeps (0x20009600 - size - 0x20000000) / 480 rows. Ready: app30k.ld (30 KB static, 16 rows).
# ASSETS := assets.json packs images / fonts / tables into build/assets.bin + build/assets.h (package.json "assets").
# Build: make   (cmd / PowerShell, GNU make + arm-none-eabi-gcc)  ->  build/<PKG>.cpk
.DEFAULT_GOAL := all
SDK       := $(dir $(lastword $(MAKEFILE_LIST)))
# the compiler: TOOLCHAIN = its bin folder (make TOOLCHAIN=C:/arm/bin, or an environment variable), else sdk/toolchain.mk
# (one line: TOOLCHAIN := ...), else a known install folder, else arm-none-eabi-gcc on the PATH
-include $(SDK)toolchain.mk
ifeq ($(strip $(TOOLCHAIN)),)
TOOLCHAIN := $(firstword $(wildcard D:/tools/arm-gnu-toolchain-14.2.rel1/bin C:/tools/arm-gnu-toolchain-14.2.rel1/bin))
endif
EXE       := $(if $(filter Windows_NT,$(OS)),.exe,)
TC        := $(if $(strip $(TOOLCHAIN)),$(strip $(TOOLCHAIN))/,)
CC        := $(TC)arm-none-eabi-gcc$(EXE)
OBJCOPY   := $(TC)arm-none-eabi-objcopy$(EXE)
SIZE      := $(TC)arm-none-eabi-size$(EXE)
PYTHON    ?= python
BUILD     := build

CFLAGS_COMMON := -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -Os -g -std=gnu11 \
          -ffunction-sections -fdata-sections -fno-common -ffreestanding -fsingle-precision-constant -fno-tree-loop-distribute-patterns \
          -Wall -Wextra -Wdouble-promotion -Wno-unused-parameter \
          -I$(SDK)include -I. $(EXTRA_CFLAGS)

ASSETS ?=
ifneq ($(strip $(ASSETS)),)
CFLAGS_COMMON += -I$(BUILD)
ASSET_DEPS := $(BUILD)/assets.h
ASSET_FILES := $(shell $(PYTHON) -I -c "import json,sys; d=json.load(open(sys.argv[1],encoding='utf-8')); print(' '.join(a['file'] for a in d.get('assets',[]) if a.get('file')))" $(ASSETS) 2>/dev/null)
$(BUILD)/assets.bin $(BUILD)/assets.h: $(ASSETS) $(ASSET_FILES)   # work18: the files it lists too (a changed raw file was missed)
	@$(PYTHON) -c "import os; os.makedirs('$(BUILD)', exist_ok=True)"
	$(PYTHON) -I $(SDK)tools/mkassets.py $(ASSETS) $(BUILD)/assets.bin $(BUILD)/assets.h
endif

kind_num = $(if $(filter skin,$(1)),1,$(if $(filter resident,$(1)),2,$(if $(filter input,$(1)),3,$(if $(filter popup,$(1)),4,0))))

# one component: objects in build/<comp>/, linked with the script of its kind -> build/<comp>.bin
define COMP_RULES
$(1)_KIND    ?= app
$(1)_LD      := $$(if $$($(1)_LDS),$$($(1)_LDS),$(SDK)link/$$(if $$(filter 1,$$($(1)_RAM_TOP)),apptop,$$(strip $$($(1)_KIND))).ld)
$(1)_CFLAGS  := $(CFLAGS_COMMON) -DCDK_KIND_BUILD=$$(call kind_num,$$(strip $$($(1)_KIND))) $$($(1)_EXTRA_CFLAGS)
$(1)_ALL     := $(SDK)lib/crt0.c $(SDK)lib/dklib.c $$($(1)_SRCS)
$(1)_OBJS    := $$(foreach s,$$($(1)_ALL),$(BUILD)/$(1)/$$(notdir $$(s:.c=.o)))

$(BUILD)/$(1).elf: $$($(1)_OBJS) $$($(1)_LD)
	$(CC) $$($(1)_CFLAGS) $$($(1)_OBJS) -T $$($(1)_LD) -nostdlib -nostartfiles -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(1).map -lgcc -o $$@
	$(SIZE) $$@
$(BUILD)/$(1).bin: $(BUILD)/$(1).elf
	$(OBJCOPY) -O binary $$< $$@
-include $$($(1)_OBJS:.o=.d)
endef

$(foreach c,$(COMPS),$(eval $(call COMP_RULES,$(c))))

# one object: build/<comp>/<file>.o from its source (an explicit rule per file: equal file names in different components never mix)
define OBJ_RULE
$(BUILD)/$(1)/$(notdir $(2:.c=.o)): $(2) $(ASSET_DEPS)
	@$(PYTHON) -c "import os; os.makedirs('$(BUILD)/$(1)', exist_ok=True)"
	$(CC) $$($(1)_CFLAGS) -MMD -MP -c $$< -o $$@
endef
$(foreach c,$(COMPS),$(foreach s,$($(c)_ALL),$(eval $(call OBJ_RULE,$(c),$(s)))))

PKG_JSON ?= package.json
all: $(BUILD)/$(PKG).cpk $(if $(wildcard manual.json),$(BUILD)/$(PKG).json)

# the app's manual (work14, docs/APP_MANUAL.md): manual.json -> build/<pkg>.json beside the package, for the Manager and its AI
$(BUILD)/$(PKG).json: manual.json $(PKG_JSON)
	$(PYTHON) -I $(SDK)tools/mkmanual.py manual.json $@ $(PKG_JSON)

$(BUILD)/$(PKG).cpk: $(foreach c,$(COMPS),$(BUILD)/$(c).bin) $(PKG_JSON) $(if $(strip $(ASSETS)),$(BUILD)/assets.bin) $(wildcard *.png *.txt)
	$(PYTHON) -I $(SDK)tools/mkcpk.py $(PKG_JSON) $@

clean:
	@$(PYTHON) -c "import shutil; shutil.rmtree('$(BUILD)', ignore_errors=True)"

.PHONY: all clean
