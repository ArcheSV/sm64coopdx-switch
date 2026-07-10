#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------

ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>/devkitpro")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITPRO)/libnx/switch_rules

TARGET      := sm64coopdx-switch
BUILD       := build
SOURCES     := source platform/source sm64coopdx/src/pc/fs
DATA        := data
SHADERS     := platform/shaders
INCLUDES    := include platform/include sm64coopdx/include sm64coopdx/src

APP_TITLE   := SM64CoopDX Switch Smoke
APP_AUTHOR  := ArcheSV
APP_VERSION := 0.0.1
NO_ICON     := 1
DEFINES     := -DNON_MATCHING=1 -DAVOID_UB=1 -DSM64NX_SMOKE=1

ARCH        := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE

CFLAGS      := -g -Wall -O2 -ffunction-sections $(ARCH) $(DEFINES)
CFLAGS      += $(INCLUDE) -D__SWITCH__

CXXFLAGS    := $(CFLAGS) -fno-rtti -fno-exceptions
ASFLAGS     := -g $(ARCH)
LDFLAGS     := -specs=$(DEVKITPRO)/libnx/switch.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)
LIBS        := -ldeko3dd -lm -lnx
LIBDIRS     := $(PORTLIBS) $(LIBNX)

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT    := $(CURDIR)/$(TARGET)
export TOPDIR    := $(CURDIR)

export VPATH     := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
                    $(foreach dir,$(DATA),$(CURDIR)/$(dir)) \
                    $(foreach dir,$(SHADERS),$(CURDIR)/$(dir))

export DEPSDIR   := $(CURDIR)/$(BUILD)

CFILES           := $(filter-out \
	sm64nx_djui_hud_runtime.c sm64nx_game_entry.c sm64nx_lighting_stub.c \
	sm64nx_model_registry.c sm64nx_offline.c sm64nx_offline_features.c sm64nx_offline_sync.c \
	sm64nx_pc_platform.c sm64nx_rom_checker.c sm64nx_vanilla_compat.c, \
	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c))))
CPPFILES         := $(filter-out sm64nx_dynos_compat.cpp,$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp))))
SFILES           := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
BINFILES         := $(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))
SHADERFILES      := $(foreach dir,$(SHADERS),$(notdir $(wildcard $(dir)/*.glsl)))
SHADERBINS       := $(SHADERFILES:.glsl=.dksh)
BINFILES         += $(SHADERBINS)
SHADEROUTPUTS    := $(addprefix data/,$(SHADERBINS))

ifeq ($(strip $(CPPFILES)),)
export LD        := $(CC)
else
export LD        := $(CXX)
endif

export OFILES_BIN := $(addsuffix .o,$(BINFILES))
export OFILES_SRC := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)
export OFILES     := $(OFILES_BIN) $(OFILES_SRC)
export HFILES_BIN := $(addsuffix .h,$(subst .,_,$(BINFILES)))

export INCLUDE    := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
                     $(foreach dir,$(LIBDIRS),-I$(dir)/include) \
                     -I$(CURDIR)/$(BUILD)

export LIBPATHS   := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)

ifeq ($(strip $(NO_ICON)),)
icons := $(wildcard *.jpg)
ifneq (,$(findstring $(TARGET).jpg,$(icons)))
export APP_ICON := $(TOPDIR)/$(TARGET).jpg
else
ifneq (,$(findstring icon.jpg,$(icons)))
export APP_ICON := $(TOPDIR)/icon.jpg
endif
endif
export NROFLAGS += --icon=$(APP_ICON)
endif

export NROFLAGS += --nacp=$(CURDIR)/$(TARGET).nacp

.PHONY: $(BUILD) clean all

all: $(SHADEROUTPUTS) $(BUILD)

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

data:
	@[ -d $@ ] || mkdir -p $@

data/%_vsh.dksh: %_vsh.glsl | data
	@echo {vert} $(notdir $<)
	@uam -s vert -o $@ $<

data/%_fsh.dksh: %_fsh.glsl | data
	@echo {frag} $(notdir $<)
	@uam -s frag -o $@ $<

clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).nro $(TARGET).nacp $(TARGET).elf

else

.PHONY: all

DEPENDS := $(OFILES:.o=.d)

all: $(OUTPUT).nro

$(OUTPUT).nro: $(OUTPUT).elf $(OUTPUT).nacp

$(OUTPUT).elf: $(OFILES)

$(OFILES_SRC): $(HFILES_BIN)

%.bin.o	%_bin.h : %.bin
	@echo $(notdir $<)
	@$(bin2o)

%.dksh.o %_dksh.h : %.dksh
	@echo $(notdir $<)
	@$(bin2o)

-include $(DEPENDS)

endif
