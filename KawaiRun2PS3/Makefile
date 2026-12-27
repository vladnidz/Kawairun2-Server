# Kawairun 2 PS3 Port (PSL1GHT standard ppu_rules Makefile)

.SUFFIXES:

ifeq ($(strip $(PSL1GHT)),)
$(error "Please set PSL1GHT in your environment. export PSL1GHT=<path>")
endif

TITLE       := Kawairun 2
APPID       := KR2P00001
CONTENTID   := UP0001-$(APPID)_00-0000000000000000
PKGFILES    := $(CURDIR)/pkgfiles
ICON0       := $(PKGFILES)/ICON0.PNG

include $(PSL1GHT)/ppu_rules

TARGET      := kawairun2
BUILD       := build
SOURCES     := src
INCLUDES    := include
DATA        :=

SDL2_CFLAGS := $(shell $(PSL1GHT)/portlibs/ppu/bin/sdl2-config --cflags 2>/dev/null || echo "-I$(PSL1GHT)/portlibs/ppu/include -I$(PSL1GHT)/portlibs/ppu/include/SDL2")

CFLAGS      := -O2 -Wall -Wextra -std=gnu99 -DKR_ENABLE_NET -DKR_ENABLE_AUDIO $(MACHDEP) $(INCLUDE) -I$(PSL1GHT)/ppu/include -I$(PSL1GHT)/portlibs/ppu/include -I$(PSL1GHT)/portlibs/ppu/include/SDL2 $(SDL2_CFLAGS)
LDFLAGS     := $(MACHDEP) -Wl,-Map,$(notdir $@).map -L$(PSL1GHT)/ppu/lib -L$(PSL1GHT)/portlibs/ppu/lib
LIBS        := -lSDL2 -lgcm_sys -lrsx -lio -laudio -lsysutil -lsysmodule -lnet -lrt -llv2 -lm
LD          := $(CC)

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT   := $(CURDIR)/$(TARGET)
export VPATH    := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR  := $(CURDIR)/$(BUILD)
export CFILES   := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
export OFILES   := $(CFILES:.c=.o)
export INCLUDE  := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) -I$(CURDIR)/$(BUILD)

.PHONY: $(BUILD) clean pkg

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

pkg: $(BUILD)
	@rm -rf pkg_stage
	@mkdir -p pkg_stage/USRDIR/music pkg_stage/USRDIR/gfx pkg_stage/USRDIR/sfx
	@[ -f $(ICON0) ] && cp $(ICON0) pkg_stage/ICON0.PNG || true
	@[ -f $(PKGFILES)/PIC1.PNG ] && cp $(PKGFILES)/PIC1.PNG pkg_stage/PIC1.PNG || true
	@[ -f $(PKGFILES)/music/bg.wav ] && cp $(PKGFILES)/music/bg.wav pkg_stage/USRDIR/music/bg.wav || true
	@[ -f $(PKGFILES)/music/graveyard.wav ] && cp $(PKGFILES)/music/graveyard.wav pkg_stage/USRDIR/music/graveyard.wav || true
	@[ -f $(PKGFILES)/music/snow.wav ] && cp $(PKGFILES)/music/snow.wav pkg_stage/USRDIR/music/snow.wav || true
	@cp $(PKGFILES)/gfx/* pkg_stage/USRDIR/gfx/ 2>/dev/null || true
	@cp $(PKGFILES)/sfx/*.wav pkg_stage/USRDIR/sfx/ 2>/dev/null || true
	@if [ -f $(PKGFILES)/PARAM.SFO ]; then \
		cp $(PKGFILES)/PARAM.SFO pkg_stage/PARAM.SFO; \
	elif command -v sfo >/dev/null 2>&1; then \
		sfo -f $(PKGFILES)/PARAM.SFO.xml pkg_stage/PARAM.SFO; \
	elif [ -x $(PSL1GHT)/bin/sfo ]; then \
		$(PSL1GHT)/bin/sfo -f $(PKGFILES)/PARAM.SFO.xml pkg_stage/PARAM.SFO; \
	fi
	$(PSL1GHT)/bin/sprxlinker $(CURDIR)/$(TARGET).elf
	@cp $(CURDIR)/$(TARGET).elf $(CURDIR)/$(TARGET).stripped.elf
	$(PSL1GHT)/ppu/bin/ppu-strip $(CURDIR)/$(TARGET).stripped.elf
	$(PSL1GHT)/bin/make_self_npdrm $(CURDIR)/$(TARGET).stripped.elf pkg_stage/USRDIR/EBOOT.BIN $(CONTENTID)
	$(PSL1GHT)/bin/pkg --contentid $(CONTENTID) pkg_stage/ $(CURDIR)/Kawairun2_PS3_v2.1.0.pkg
	@if command -v package_finalize >/dev/null 2>&1; then \
		cp $(CURDIR)/Kawairun2_PS3_v2.1.0.pkg $(CURDIR)/Kawairun2_PS3_v2.1.0.gnpdrm.pkg; \
		package_finalize $(CURDIR)/Kawairun2_PS3_v2.1.0.gnpdrm.pkg; \
	elif [ -x $(PSL1GHT)/bin/package_finalize ]; then \
		cp $(CURDIR)/Kawairun2_PS3_v2.1.0.pkg $(CURDIR)/Kawairun2_PS3_v2.1.0.gnpdrm.pkg; \
		$(PSL1GHT)/bin/package_finalize $(CURDIR)/Kawairun2_PS3_v2.1.0.gnpdrm.pkg; \
	else \
		echo "package_finalize not found — skipping .gnpdrm.pkg"; \
	fi

clean:
	@rm -fr $(BUILD) pkg_stage $(TARGET).elf $(TARGET).self $(TARGET).map *.pkg

else

DEPENDS := $(OFILES:.o=.d)

$(OUTPUT).self: $(OUTPUT).elf
$(OUTPUT).elf: $(OFILES)

-include $(DEPENDS)

endif
