#################################################################
# THIS is the ONLY Makefile that should be modified.            #
#                                                               #
# Do NOT customize files in /mekkogx                           #
#                                                               #
# Read mekkogx/README.md for more information                   #
#################################################################

# TO BUILD: 		make <platform>

# C64 SPECIFIC:
# To test in VICE:  make c64 VICE=1
# You must run support/c64/fuji_mock_network.py as a bridge

# COCO SPECIFIC:
# 	Coco 1/2: 		make coco
# 	Coco 3: 		make coco3
#   Combined Dist:  make coco-dist
#   Test Dist:      make coco-dist test-coco-dist

define HEADER
  ______     _ _ _   _      _     ____        _   _   _           _     _       
 │  ____│   (_│_) ╲ │ │    │ │   │  _ ╲      │ │ │ │ │ │         │ │   (_)      
 │ │__ _   _ _ _│  ╲│ │ ___│ │_  │ │_) │ __ _│ │_│ │_│ │ ___  ___│ │__  _ _ __  
 │  __│ │ │ │ │ │ . ` │╱ _ ╲ __│ │  _ < ╱ _` │ __│ __│ │╱ _ ╲╱ __│ '_ ╲│ │ '_ ╲ 
 │ │  │ │_│ │ │ │ │╲  │  __╱ │_  │ │_) │ (_│ │ │_│ │_│ │  __╱╲__ ╲ │ │ │ │ │_) │
 │_│   ╲__,_│ │_│_│ ╲_│╲___│╲__│ │____╱ ╲__,_│╲__│╲__│_│╲___││___╱_│ │_│_│ .__╱ 
           _╱ │                                                          │ │    
          │__╱                                                           │_│          
  
endef

PRODUCT = fbs
PRODUCT_UPPER = FBS
PLATFORMS = coco atari apple2 adam dragon msdos nes coleco h89-cpm h89-hdos model2 pmd85
# Cannot currently build against fujinet-lib.
#PLATFORMS += sms atari7800 atari5200
# TODO: c64 (builds, not playable yet), msxrom (needs a src/msxrom port)

PLATFORM_COMBOS = \
  dragon+=coco

# SRC_DIRS may use the literal %PLATFORM% token.
# It expands to the chosen PLATFORM plus any of its combos.
SRC_DIRS = src src/%PLATFORM%

# FUJINET_LIB - a version such as 4.7.6, a directory, a git URL, or empty for latest
FUJINET_LIB = https://github.com/FujiNetWIFI/fujinet-lib.git

## Compiler / Linker flags                                     ##
#################################################################

## Include platform specific vars.h
CFLAGS += -DPLATFORM_VARS="\"../$(PLATFORM)/vars.h\""

## MS-DOS hack - combination of wine/wcc doesn't like \" above, so resorting to manual include in vars.h
ifeq ($(PLATFORM),msdos)
  CFLAGS =
endif

## Adam (z88dk) - same vars.h hack
ifeq ($(PLATFORM),adam)
  CFLAGS =
endif
LDFLAGS_EXTRA_ADAM = -m

## ColecoVision (z88dk +coleco, FujiNet mailbox cartridge).
## z88dk puts -D__COLECO__ in the target-wide OPTIONS line, so the Adam
## subtype defines it too -- __COLECO__ alone does not mean ColecoVision.
## src/coleco is therefore guarded by BUILD_COLECO.
ifeq ($(PLATFORM),coleco)
  CFLAGS =
endif
CFLAGS_EXTRA_COLECO = -DBUILD_COLECO -DCUSTOM_FUJINET_CALLS -O3
# The console has 1K of RAM and the BIOS owns both ends of it: $7000-$702B is
# the cartridge header's own tables, $73B9-$73FF is BIOS scratch, and what is
# left -- 908 bytes -- holds BSS, DATA and the C stack. -m leaves a map next to
# the image so that total can actually be read off. No generic console: the
# game drives the VDP itself (src/coleco/graphics.c), so the crt0 is told to
# leave the screen mode alone.
LDFLAGS_EXTRA_COLECO += -m \
  -pragma-define:CRT_ORG_BSS=0x702C \
  -pragma-define:REGISTER_SP=0x73B8 \
  -pragma-define:CRT_ENABLE_STDIO=0 \
  -pragma-define:CLIB_FOPEN_MAX=0 \
  -pragma-define:CLIB_EXIT_STACK_SIZE=0 \
  -pragma-define:CLIB_DEFAULT_SCREEN_MODE=-1

## NES (cc65, FujiNet mailbox cartridge).
## src/nes is guarded by BUILD_NES the way src/coleco is. The linker config is
## the lib's FujiNet layout with the CHR-ROM split so the game's own pattern
## table (src/nes/chr.s, from the msdos art) sits at $1000 beside the cc65 font
## the runtime insists on (see src/nes/nes.cfg).
CFLAGS_EXTRA_NES = -DBUILD_NES -DCUSTOM_FUJINET_CALLS -Os
NES_CFG = src/nes/nes.cfg

## Sega Master System (z88dk +sms, FujiNet mailbox cartridge). Not in
## PLATFORMS: fujinet-lib has no sms bus.
## src/sms is guarded by BUILD_SMS the way src/coleco is, and gets the same
## vars.h quoting hack. The image is a flat 32K: mekkogx/sms-romstamp.py stamps
## the "FUJI" claim at $7FDC and keeps $7FD8-$7FEF clear for it. The art is the
## CoCo 3's 16-color sheet, which src/sms/mktiles.py turns into Mode 4 tiles.
ifeq ($(PLATFORM),sms)
  CFLAGS =
endif
CFLAGS_EXTRA_SMS = -DBUILD_SMS -DCUSTOM_FUJINET_CALLS -O3
# 8K of RAM at $C000, stack from $DFF0 down; -m leaves the map beside the
# image so BSS and the code's end ($7FD8 is the limit) can be read off. No
# stdio: the game drives the VDP itself (src/sms/graphics.c).
LDFLAGS_EXTRA_SMS += -m \
  -pragma-define:CRT_ENABLE_STDIO=0 \
  -pragma-define:CLIB_FOPEN_MAX=0 \
  -pragma-define:CLIB_EXIT_STACK_SIZE=0

## Heathkit H89 (z88dk +hdos / +cpm, H89 FujiNet card on the 8255 at 0xD0).
##   make h89-hdos      HDOS:  r2r/h89-hdos/fbs.abs + fbs.h8d
##   make h89-cpm       CP/M:  r2r/h89-cpm/fbs.com + fbs.h8d
## Both builds share src/h89 through the combos below, and src/h89 is guarded
## by __H89__ (which both platform .mk files define; the lib keys on it too).
## The game draws on the H19 terminal with its graphics characters and escape
## codes; the .h8d is a 100K H17 data disk (MOUNT SY1: / RUN SY1:FBS.ABS under
## HDOS, B:FBS under CP/M).
PLATFORM_COMBOS += h89-cpm+=h89 h89-hdos+=h89
ifneq ($(filter h89-cpm h89-hdos,$(PLATFORM)),)
  CFLAGS =
endif
CFLAGS_EXTRA_H89_CPM = -DCUSTOM_FUJINET_CALLS -O3
CFLAGS_EXTRA_H89_HDOS = -DCUSTOM_FUJINET_CALLS -O3
# No stdio or file handles: the game talks to the console itself
# (src/h89/console.c). -m leaves the map beside the program so the end of BSS
# can be checked against the OS's top of memory.
H89_LDFLAGS = -m \
  -pragma-define:CRT_ENABLE_STDIO=0 \
  -pragma-define:CLIB_FOPEN_MAX=0 \
  -pragma-define:CLIB_OPEN_MAX=0 \
  -pragma-define:CLIB_EXIT_STACK_SIZE=0 \
  -pragma-define:CRT_ENABLE_COMMANDLINE=0
LDFLAGS_EXTRA_H89_CPM = $(H89_LDFLAGS)
LDFLAGS_EXTRA_H89_HDOS = $(H89_LDFLAGS)
H89_APPMAKE ?= z88dk-appmake

## TRS-80 Model II (z88dk +cpm, Pickles & Trout CP/M): r2r/model2/fbs.imd.
## The H89's board and no-stdio link, drawn through the P&T video driver.
ifeq ($(PLATFORM),model2)
  CFLAGS =
endif
CFLAGS_EXTRA_MODEL2 = -DCUSTOM_FUJINET_CALLS -O3
# CRT_TRIM_BSS leaves BSS out of the .com, so less loads over the bus
LDFLAGS_EXTRA_MODEL2 = $(H89_LDFLAGS) -pragma-define:CRT_TRIM_BSS=1

## Tesla PMD 85 (z88dk +pmd85, an 8080: sccz80 and 8080 asm only). The bus is
## the DriveWire Becker port in fujinet-lib (5.1.0 on), whose appkey calls are
## macros, so every lib call is in src/pmd85/fujinet.c (CUSTOM_FUJINET_CALLS)
## the way src/h89 does it. Build with
##   make pmd85                     r2r/pmd85/fbs.bin, and the ROM module
##                                  fbs.rmm (support/pmd85/mkrmm.py)
##   make pmd85 PMD85_SOFT_TIMER=1  r2r/pmd85/fbs-soft.bin (.rmm): time from busy
##                                  waits, not the 8253, for a PMD 85 whose
##                                  8253 reads unreliably (src/pmd85/timer.asm)
##   make pmd85-both                both of them
##   make pmd85 PMD85_TEST=1        the drawing/timer test screen instead
##                                  (with either timer)
##   make pmd85 PMD85_DEMO=1        a made-up game board instead, to check
##                                  the symbols and layout without a server
##                                  (=2 starts in RGBM, =3 in ColorACE)
ifeq ($(PLATFORM),pmd85)
  CFLAGS =
endif
CFLAGS_EXTRA_PMD85 = -DBUILD_PMD85 -DCUSTOM_FUJINET_CALLS
ifeq ($(PMD85_TEST),1)
  CFLAGS_EXTRA_PMD85 += -DPMD85_TEST
  ASFLAGS_EXTRA_PMD85 += -DPMD85_TEST
endif
ifneq ($(PMD85_DEMO),)
  CFLAGS_EXTRA_PMD85 += -DPMD85_DEMO=$(PMD85_DEMO)
endif
ifeq ($(PMD85_SOFT_TIMER),1)
  PRODUCT = fbs-soft
  CFLAGS_EXTRA_PMD85 += -DPMD85_SOFT_TIMER
  ASFLAGS_EXTRA_PMD85 += -DPMD85_SOFT_TIMER
endif
LDFLAGS_EXTRA_PMD85 = -m \
  -pragma-define:CRT_ENABLE_STDIO=0 \
  -pragma-define:CLIB_FOPEN_MAX=0 \
  -pragma-define:CLIB_OPEN_MAX=0 \
  -pragma-define:CLIB_EXIT_STACK_SIZE=0 \
  -pragma-define:CRT_ENABLE_COMMANDLINE=0

## Atari 7800 (cc65, FujiNet 7800 cartridge). Not in PLATFORMS: fujinet-lib
## has no atari7800 bus.
## src/atari7800 is guarded by BUILD_ATARI7800 the way src/nes is. The screen
## is the shared MARIA engine (src/atari7800/maria.s), its 128 tiles made from
## the msdos art by src/atari7800/mkchr.py.
CFLAGS_EXTRA_ATARI7800 = -DBUILD_ATARI7800 -DCUSTOM_FUJINET_CALLS -Os

## Atari 5200 (cc65, FujiNet 5200 cartridge). Not in PLATFORMS: src/atari5200
## calls fuji_a5200_*, which fujinet-lib does not export to clients.
## src/atari5200 is guarded by BUILD_ATARI5200 the way src/atari7800 is. The
## screen is the Atari 8-bit's (src/atari), moved out of the cart window: the
## top 4K of RAM holds its charset copy, screen and player graphics
## (src/atari5200/graphics.c), so the C stack sits below $3000.
CFLAGS_EXTRA_ATARI5200 = -DBUILD_ATARI5200 -DCUSTOM_FUJINET_CALLS -Os
LDFLAGS_EXTRA_ATARI5200 = --ld-args -D,__RESERVED_MEMORY__=0x1000

## Ohio Scientific Challenger 1P (and Superboard II), with the C1P FujiNet card.
## Not in PLATFORMS: fujinet-lib main has no osic1p target yet, so FUJINET_LIB
## is a checkout that has it. src/osic1p is guarded by BUILD_OSIC1P the way
## src/nes is. One source, two programs: OSI_LAYOUT is the screen the program
## draws for, 24 (the stock 24x24) or 48 (the C1P Series 2's 48x12), and a
## build makes r2r/osic1p/fbs.bin for it. osic1p-dist builds both and packs
## them with a boot track that picks one from the layout CONFIG saved on the
## card. The program loads at $1000 and the card's RAM at $2000-$7FFF must be
## on, so it wants an 8K C1P; -m leaves a map so the size can be read off.
##   make FUJINET_LIB=<fujinet-lib checkout> PLATFORMS=osic1p OSI_LAYOUT=48 osic1p
OSI_LAYOUT ?= 24
CFLAGS_EXTRA_OSIC1P = -DBUILD_OSIC1P -DOSI_LAYOUT=$(OSI_LAYOUT) -Os
LDFLAGS_EXTRA_OSIC1P = --start-addr 0x1000 -Wl -D,__STACKSIZE__=0x300 \
  -m $(CURDIR)/build/osic1p-$(OSI_LAYOUT).map
# ENDPOINT=http://127.0.0.1:8080/ builds for a private server, for the rig in
# support/osic1p; without it the program plays the live one.
ifneq ($(ENDPOINT),)
  CFLAGS_EXTRA_OSIC1P += -DDEFAULT_SERVER_ENDPOINT=$(DSTRING_OPEN)$(ENDPOINT)$(DSTRING_CLOSE)
endif

## Coco specific flags (cmoc)
CFLAGS_EXTRA_COCO = \
	-Wno-assign-in-condition \
	--no-relocate \
	--intermediate
COCO_ORG = 1000

ifeq ($(MAKE_COCO3),COCO3)
# 	Coco 3
	CFLAGS_EXTRA_COCO += -DCOCO3
	LDFLAGS_EXTRA_COCO = --limit=7800 --org=$(COCO_ORG)
	COCO_FLAVOR = coco3
else
# 	Coco 1/2
	LDFLAGS_EXTRA_COCO = --limit=5ff0 --org=$(COCO_ORG)
	COCO_FLAVOR = coco12
endif

# Coco 1/2 and Coco 3 share one object dir: wipe it when switching between them.
COCO_OBJ_DIR = build/$(PRODUCT)/coco
ifeq ($(PLATFORM),coco)
  ifneq ($(shell cat $(COCO_OBJ_DIR)/.flavor 2>/dev/null),$(COCO_FLAVOR))
    $(shell rm -rf $(COCO_OBJ_DIR) && mkdir -p $(COCO_OBJ_DIR) && echo $(COCO_FLAVOR) > $(COCO_OBJ_DIR)/.flavor)
  endif
endif

## Dragon specific flags (cmoc)
CFLAGS_EXTRA_DRAGON = \
	-Wno-assign-in-condition \
	--no-relocate \
	--intermediate \
	-DDRAGON \
	--dragon
LDFLAGS_EXTRA_DRAGON = --limit=5ff0 --org=$(COCO_ORG) --dragon


ifeq ($(VICE),1)
# VICE C64 emulator specific flags
	CFLAGS_EXTRA_C64 += -DUSE_EMULATOR=1
	LDFLAGS_EXTRA_C64 += -DUSE_EMULATOR=1
endif

# Variables for coco-dist
R2R_PRODUCT = r2r/coco/$(PRODUCT)
COCO_DISK = $(R2R_PRODUCT).dsk

# Support 'make coco3'
coco3:
	make coco MAKE_COCO3=COCO3

# Apple II specific flags (cc65)
CFLAGS_EXTRA_APPLE2 += -Os
LDFLAGS_EXTRA_APPLE2 += --start-addr 0x4000 --ld-args -D,__HIMEM__=0xBF00


# C64 specific flags (cc65)
# Use custom linker configuration to move stack from $CFFF to $BFFF
LDFLAGS_EXTRA_C64 += -C support/c64/c64-custom.cfg

#################################################################
## PRE BUILD STEPS                                             ##
#################################################################


$(PLATFORM)/r2r::
	$(info $(HEADER) )	

#   TEMP USE - Uncomment to clean entire obj dir
#	rm -rf $(OBJ_DIR)

#	Delete charset objects so every build gets the latest charset
#	from /support/[platform] without needing to clean.
	rm -f $(OBJ_DIR)/src/*/charset.o $(OBJ_DIR)/src/*/hires.o

#   COLECO ONLY - regenerate the charset from the msdos art
ifeq ($(PLATFORM),coleco)
	python3 support/coleco/make_charset.py
endif

#   NES ONLY - regenerate the pattern table from the msdos art
ifeq ($(PLATFORM),nes)
	python3 src/nes/mkchr.py
endif

#   SMS ONLY - regenerate the Mode 4 tile set from the CoCo 3 art
ifeq ($(PLATFORM),sms)
	python3 src/sms/mktiles.py
endif


#   PMD 85 ONLY - regenerate the font, and rebuild the files that
#   PMD85_TEST, PMD85_DEMO and PMD85_SOFT_TIMER switch so the builds
#   never mix
ifeq ($(PLATFORM),pmd85)
	python3 -I support/pmd85/mkfont.py
	rm -f $(OBJ_DIR)/src/pmd85/graphics.o $(OBJ_DIR)/src/pmd85/test.o \
	  $(OBJ_DIR)/src/pmd85/timer.o $(OBJ_DIR)/src/pmd85/itoa.o \
	  $(OBJ_DIR)/src/pmd85/demo.o
endif

#   ATARI 7800 ONLY - regenerate the tile set from the msdos art
ifeq ($(PLATFORM),atari7800)
	python3 src/atari7800/mkchr.py
endif

#   COCO ONLY - copy proper file for Coco1/2 vs Coco3	
ifeq ($(MAKE_COCO3),COCO3)
	cp support/coco/charset-16.image support/coco/charset.bin
else
# 	The 2bpp charset source file is 1024 bytes (up to 128 characters).
#   CoCo 1/2 has limited space, so copy just the bytes we need
#   Currently: 105 characters -  105*8=840 bytes
	head -c 840 support/coco/charset.fnt > support/coco/charset.bin
endif

#################################################################
# Include MekkoGX makefile system (Make Gen-X)
include mekkogx/toplevel-rules.mk
#################################################################


#################################################################
## POST BUILD STEPS                                            ##
#################################################################

## Show executable size
$(PLATFORM)/disk-post::
	@echo ........................................................................ ;ls -l $(EXECUTABLE);echo ........................................................................

coco/disk-post::
ifneq ($(SKIP_EMU),1)
#	Copy to fujinet-pc SD drive. On first run, mount that drive for future runs
	cp $(DISK) ~/Documents/fujinetpc-coco/SD

#   Mount the disk in FujiNet-PC (assumes host 1 is SD)
	curl -s "http://localhost:8000/browse/host/1/$(PRODUCT).dsk?action=newmount&slot=1&mode=r" >/dev/null
	curl -s "http://localhost:8000/mount?mountall=1&redirect=1" >/dev/null
#
# 	Fast speed: -ui_active and -nothrottle starts the emulator in fast mode to quickly load the app. I then throttle it to 100% speed with a hotkey.

#	cd ~/mame_coco;mame coco3 -ui_active -nothrottle -window -nomaximize -resolution 1300x1024 -autoboot_delay 2 -nounevenstretch  -autoboot_command "runm\"$(PRODUCT)\n"

ifeq ($(MAKE_COCO3),COCO3)
	cd ~/mame_coco;mame coco3 -ui_active -nothrottle -window -nomaximize -resolution 1300x1024 -autoboot_delay 2 -nounevenstretch  -autoboot_command "runm\"$(PRODUCT)\n"
else
	cd ~/mame_coco;mame coco -ui_active -nothrottle -window -nomaximize -resolution 1200x1024 -autoboot_delay 2 -nounevenstretch  -autoboot_command "runm\"$(PRODUCT)\n"
endif
endif
# Start normal speed
#	cd ~/mame_coco;mame coco -ui_active -throttle -window -nomaximize -resolution 1200x1024 -autoboot_delay 2 -nounevenstretch  -autoboot_command "runm\"fbs\n"

c64/disk-post::
	x64sc $(CURDIR)/$(EXECUTABLE)
  
atari/disk-post::
	wine /Users/eric/Documents/Altirra/Altirra64.exe /singleinstance /run $(EXECUTABLE) >/dev/null 2>&1
#	Copy to fujinet-pc SD drive. On first run, mount that drive for future runs
#	cp $(EXECUTABLE) ~/Documents/fujinetpc-atari/SD

msdos/disk-post::
	mcopy -t -i $(DISK) src/msdos/AUTOEXEC.BAT "::AUTOEXEC.BAT"
#	cp $(DISK) ~/tnfs/
#	Copy to fujinet-pc SD drive.
	cp $(DISK) ~/Documents/fujinetpc-rs232/SD
#	Mount the disk in FujiNet-PC (assumes host 1 is SD)
	curl -s "http://localhost:8005/browse/host/1/$(PRODUCT).img?action=newmount&slot=1&mode=r" >/dev/null 2>&1
	curl -s "http://localhost:8005/mount?mountall=1&redirect=1" >/dev/null 2>&1

# PMD 85: a ROM module image (.rmm) next to the .bin, by support/pmd85/mkrmm.py:
# it boots by itself on models 2 and up (JOB 000001100000 on model 1) and
# shows the game's name while it loads.
pmd85/r2r-post::
	python3 -I support/pmd85/mkrmm.py --two-stage-label --label-text="FUJI BATTLESHIP" \
	  $(EXECUTABLE) $(basename $(EXECUTABLE)).rmm

# H89: pack the program onto a 100K H17 data disk.
# HDOS: appmake +hdos wants the bare program (the .abs less its 8-byte
# header: FF 00, load, length, entry) and the load address, and names the
# file after -o -- hence the cd.
h89-hdos/r2r-post::
	tail -c +9 $(EXECUTABLE) > $(R2R_PD)/$(PRODUCT).bin
	cd $(R2R_PD) && $(H89_APPMAKE) +hdos -b $(PRODUCT).bin \
	  --org $$(od -An -tu2 -j2 -N2 $(PRODUCT).abs | tr -d ' ') -o $(PRODUCT_UPPER)
	rm -f $(R2R_PD)/$(PRODUCT).bin
	@echo "$(R2R_PD)/$(PRODUCT).h8d: MOUNT SY1: then RUN SY1:$(PRODUCT_UPPER).ABS"

# CP/M: the hz89 format (H17, 40 tracks, 3 boot tracks), then mark the empty
# directory entries appmake leaves zeroed as erased (support/h89).
h89-cpm/r2r-post::
	cd $(R2R_PD) && $(H89_APPMAKE) +cpmdisk -f hz89 --container raw --no-com-file \
	  -b $(PRODUCT).com -o $(PRODUCT).h8d
	python3 -I support/h89/cpm-dir-fixup.py $(R2R_PD)/$(PRODUCT).h8d
	@echo "$(R2R_PD)/$(PRODUCT).h8d: B:$(PRODUCT_UPPER)"

apple2/disk-post::
# HACK - MekkoGX Currently doesn't use the preferred bootable PO for Apple II, so manually creating
	cp support/apple2/bootable.po $(DISK)
	ac -p "$(DISK)" $(PRODUCT_UPPER).SYSTEM SYS < $(CC65_UTILS_DIR)/$(LOADER_SYSTEM)
	ac -as "$(DISK)" $(PRODUCT_UPPER) bin <$(EXECUTABLE)

adam/r2r-post::
#	Stage the DDP on the local TNFS root for loading via the TMA-3 host slot.
#	Skipped silently inside the defoogi container, where ~/tnfs is not mounted.
	-@[ -d ~/tnfs ] && cp $(EXECUTABLE) ~/tnfs/ && echo "Copied $(EXECUTABLE) to ~/tnfs/" || true
	

# TRS-80 Model 4/4P (LS-DOS 6.3, a FujiNet over RS-232):
#   make model4                  fujinet-nio: r2r/model4/FBS.CMD, and fbs.img
#                                given LSDOS_DSK=<L631NEW.DSK>
#   make model4 FUJINET=fujinet  FujiNet's RS-232 firmware: r2r/model4-fujinet/FBS.CMD
# Not a mekkogx platform, so not in PLATFORMS: fujinet-lib has no Model 4 bus
# (src/model4/fujinet/ supplies one), the nio build uses fujinet-nio-lib, and
# both link their own LS-DOS start-up at 3000h. support/model4/build.sh fetches
# its checkouts (NIO_LIB=, BOOT_4P=, FN_LIB=<dir> use local ones); see
# src/model4/README.md.
.PHONY: model4

model4:
	FUJINET=$(or $(FUJINET),nio) ./support/model4/build.sh

# The C1P disk, both layouts and the boot track that picks one:
# build/osic1p/fbs.65d (see support/osic1p/build.sh). osic1p-rig makes it for
# the private server of support/osic1p/rig.sh, which plays a scenario on it in
# FujiNet Go OSI's headless runner:
#   make osic1p-rig && support/osic1p/rig.sh support/osic1p/scenarios/duo.steps OUT
.PHONY: osic1p-dist osic1p-rig

osic1p-dist:
	FUJINET_LIB=$(FUJINET_LIB) support/osic1p/build.sh

osic1p-rig:
	FUJINET_LIB=$(FUJINET_LIB) support/osic1p/build.sh rig

# ColecoVision: headless smoke test in MAME's coleco driver, against a live
# fujinet-pc (the cartridge device dials its BoIP listener on 127.0.0.1:9995).
# MAME resolves rompath, pluginspath and its Lua search path against its OWN
# working directory, so it is run from the MAME tree and everything handed to
# it is absolute -- run it from anywhere else and -autoboot_script is ignored
# silently. That tree needs fujinet-firmware/pico/coleco/emu/apply.sh run
# against it once for -cartslot fujinet to exist.
#
#   make coleco-smoke                          print the screen
#   make coleco-smoke EXPECT="FUJI BATTLESHIP" and assert on it
#   make coleco-smoke SCRIPT="fire,fire"       drive the controller first
#   make coleco-smoke AT=20                    settle longer before sampling
MAME_DIR    ?= $(HOME)/Workspace/mame
COLECO_ROM  := $(CURDIR)/r2r/coleco/$(PRODUCT).rom
AT          ?= 8
EXPECT      ?=
SCRIPT      ?=
# Each scripted press costs a hold plus a gap; 3s of settle before the first.
SETTLE      ?= 8
comma       := ,
SECS        ?= $(shell echo $$(( $(AT) + $(SETTLE) + 4 + 2 * $(words $(subst $(comma), ,$(SCRIPT))) )))

.PHONY: coleco-smoke

coleco-smoke:
	cd $(MAME_DIR) && \
	FBS_FONT=$(CURDIR)/src/coleco/font.bin FBS_AT=$(AT) FBS_EXPECT="$(EXPECT)" \
	FBS_SCRIPT="$(SCRIPT)" FBS_SETTLE=$(SETTLE) FBS_SNAP="$(SNAP)" \
	./mame coleco -cartslot fujinet -cart $(COLECO_ROM) \
	    -video none -sound none -nothrottle -seconds_to_run $(SECS) \
	    -autoboot_script $(CURDIR)/support/coleco/smoke.lua

# NES: headless smoke test in MAME's nes driver, the same shape as
# coleco-smoke. The MAME tree needs fujinet-firmware/pico/nes/emu/apply.sh run
# against it once for -nes_slot fujinet to exist. The screen is read out of the
# nametable through support/nes/tilemap.lua, which mkchr.py writes.
#
#   make nes-smoke                           print the screen
#   make nes-smoke EXPECT="FUJI BATTLESHIP"  and assert on it
#   make nes-smoke SCRIPT="a,wait5,a"        drive the joypad first
#                                            (a b select start up down left right waitN)
#   make nes-play                            play it in a window, with sound
NES_ROM := $(CURDIR)/r2r/nes/$(PRODUCT).nes

.PHONY: nes-smoke nes-play

nes-smoke:
	cd $(MAME_DIR) && \
	FBS_TILEMAP=$(CURDIR)/support/nes/tilemap.lua FBS_AT=$(AT) FBS_EXPECT="$(EXPECT)" \
	FBS_SCRIPT="$(SCRIPT)" FBS_SETTLE=$(SETTLE) FBS_SNAP="$(SNAP)" \
	./mame nes -nes_slot fujinet -cart $(NES_ROM) \
	    -video none -sound none -nothrottle -seconds_to_run $(SECS) \
	    -autoboot_script $(CURDIR)/support/nes/smoke.lua

nes-play:
	cd $(MAME_DIR) && ./mame nes -nes_slot fujinet -cart $(NES_ROM) -window

# Sega Master System: headless smoke test in MAME's sms1 driver, the same shape
# as nes-smoke. The MAME tree needs fujinet-firmware/pico/sms/emu/apply.sh
# (add-sms branch) run against it once for -slot fujinet to exist. A claimed
# 32K image is served the way the cartridge serves CONFIG. The screen is read
# out of the name table through support/sms/tilemap.lua, which mktiles.py
# writes.
#
#   make sms-smoke                           print the screen
#   make sms-smoke EXPECT="FUJI BATTLESHIP"  and assert on it
#   make sms-smoke SCRIPT="b1,wait5,pause"   drive the joypad first
#                                            (b1 b2 pause up down left right,
#                                             b2+X chords, waitN, snap)
#   make sms-smoke NOTHROTTLE=               run at real speed, so the server's
#                                            wall-clock lobby countdown keeps up
#   SECS counts presses, not waitN steps: pass SECS= for scripts that wait
#   make sms-play                            play it in a window, with sound
SMS_ROM := $(CURDIR)/r2r/sms/$(PRODUCT).sms
NOTHROTTLE ?= -nothrottle

.PHONY: sms-smoke sms-play

sms-smoke:
	cd $(MAME_DIR) && \
	FBS_TILEMAP=$(CURDIR)/support/sms/tilemap.lua FBS_AT=$(AT) FBS_EXPECT="$(EXPECT)" \
	FBS_SCRIPT="$(SCRIPT)" FBS_SETTLE=$(SETTLE) FBS_SNAP="$(SNAP)" \
	./mame sms1 -slot fujinet -cart $(SMS_ROM) \
	    -video none -sound none $(NOTHROTTLE) -seconds_to_run $(SECS) \
	    -autoboot_script $(CURDIR)/support/sms/smoke.lua

sms-play:
	cd $(MAME_DIR) && ./mame sms1 -slot fujinet -cart $(SMS_ROM) -window


# Atari 7800: headless smoke test in MAME's a7800 driver, the same shape as
# nes-smoke. The MAME tree (a single-driver a7800 build) needs
# fujinet-firmware/pico/atari-7800/emu/apply.sh run against it once for
# -cartslot fujinet to exist; the cartridge dials fujinet-pc's BoIP at
# FUJINET_TCP (default 127.0.0.1:9995). The screen is read out of the MARIA
# engine's map through support/atari7800/tilemap.lua, which mkchr.py writes.
#
#   make atari7800-smoke                           print the screen
#   make atari7800-smoke EXPECT="FUJI BATTLESHIP"  and assert on it
#   make atari7800-smoke SCRIPT="until:ai_-_1_on_1,down,fire"
#                                  drive the joystick first (the steps are in
#                                  support/atari7800/smoke.lua's header)
#   make atari7800-smoke A7800_SYSTEM=a7800p       on a PAL console
#   make atari7800-play                            play it in a window, with sound
A7800_MAME_DIR ?= $(HOME)/Workspace/mame-a7800
A7800_MAME     ?= ./a7800
A7800_SYSTEM   ?= a7800
A7800_ROMS     ?= $(HOME)/Workspace/mame/roms
A7800_SECS     ?= 600
A7800_A78      := $(CURDIR)/r2r/atari7800/$(PRODUCT).a78
A7800_OUT      := $(CURDIR)/build/atari7800/mame
A7800_ARGS      = $(A7800_SYSTEM) -rompath $(A7800_ROMS) -cartslot fujinet -cart $(A7800_A78) \
	-snapshot_directory $(A7800_OUT)/snap -nvram_directory $(A7800_OUT)/nvram \
	-cfg_directory $(A7800_OUT)/cfg

.PHONY: atari7800-smoke atari7800-play

atari7800-smoke:
	mkdir -p $(A7800_OUT)/snap $(A7800_OUT)/nvram $(A7800_OUT)/cfg
	cd $(A7800_MAME_DIR) && \
	FBS_TILEMAP=$(CURDIR)/support/atari7800/tilemap.lua \
	FBS_MAPFILE=$(CURDIR)/r2r/atari7800/$(PRODUCT).map FBS_AT=$(AT) \
	FBS_EXPECT="$(EXPECT)" FBS_SCRIPT="$(SCRIPT)" FBS_SETTLE=$(SETTLE) FBS_SNAP="$(SNAP)" \
	$(A7800_MAME) $(A7800_ARGS) -video none -sound none -nothrottle \
	    -seconds_to_run $(A7800_SECS) -autoboot_script $(CURDIR)/support/atari7800/smoke.lua

atari7800-play:
	mkdir -p $(A7800_OUT)/snap $(A7800_OUT)/nvram $(A7800_OUT)/cfg
	cd $(A7800_MAME_DIR) && $(A7800_MAME) $(A7800_ARGS) -window -nomax

# Atari 5200: headless smoke test in MAME's a5200 driver, the same shape as
# atari7800-smoke. The MAME tree (a single-driver a5200 build) needs
# fujinet-firmware/pico/atari-5200/emu/apply.sh run against it once for
# -cartslot fujinet to exist; the cartridge dials fujinet-pc's BoIP at
# FUJINET_TCP (default 127.0.0.1:9995). The screen is read straight out of
# RAM ($3400) through support/atari/charset.fnt's codes.
#
#   make atari5200-smoke                           print the screen
#   make atari5200-smoke EXPECT="FUJI BATTLESHIP"  and assert on it
#   make atari5200-smoke SCRIPT="until:ai_-_1_on_1,down,fire"
#                                  drive the controller first (the steps are
#                                  in support/atari5200/smoke.lua's header)
#   make atari5200-play                            play it in a window, with sound
A5200_MAME_DIR ?= $(HOME)/Workspace/mame-a5200
A5200_MAME     ?= ./a5200
A5200_SYSTEM   ?= a5200
A5200_ROMS     ?= $(HOME)/Workspace/mame/roms
A5200_SECS     ?= 600
A5200_BIN      := $(CURDIR)/r2r/atari5200/$(PRODUCT).bin
A5200_OUT      := $(CURDIR)/build/atari5200/mame
A5200_ARGS      = $(A5200_SYSTEM) -rompath $(A5200_ROMS) -skip_gameinfo -cartslot fujinet \
	-cart $(A5200_BIN) -snapshot_directory $(A5200_OUT)/snap \
	-nvram_directory $(A5200_OUT)/nvram -cfg_directory $(A5200_OUT)/cfg

.PHONY: atari5200-smoke atari5200-play

atari5200-smoke:
	mkdir -p $(A5200_OUT)/snap $(A5200_OUT)/nvram $(A5200_OUT)/cfg
	cd $(A5200_MAME_DIR) && \
	FBS_AT=$(AT) FBS_EXPECT="$(EXPECT)" FBS_SCRIPT="$(SCRIPT)" FBS_SETTLE=$(SETTLE) \
	FBS_SNAP="$(SNAP)" \
	$(A5200_MAME) $(A5200_ARGS) -video none -sound none -nothrottle \
	    -seconds_to_run $(A5200_SECS) -autoboot_script $(CURDIR)/support/atari5200/smoke.lua

atari5200-play:
	mkdir -p $(A5200_OUT)/snap $(A5200_OUT)/nvram $(A5200_OUT)/cfg
	cd $(A5200_MAME_DIR) && $(A5200_MAME) $(A5200_ARGS) -window -nomax

# Reset FujiNet-PC
reset-fn:
	curl http://localhost:8000/restart >/dev/null


#################################################################
## CUSTOM DISTRIBUTION RECIPES                                 ##
#################################################################

# PMD 85: the 8253 build and the soft timer build
pmd85-both:
	$(MAKE) pmd85
	$(MAKE) pmd85 PMD85_SOFT_TIMER=1

coco-dist:
	make clean	
# Build both versions of the program, clearing build dir between builds
	rm -rf $(BUILD_DIR)
	make coco SKIP_EMU=1
	mv r2r/coco/$(PRODUCT).bin $(R2R_PRODUCT)12.bin 

	rm -rf $(BUILD_DIR)
	make coco3 SKIP_EMU=1
	mv r2r/coco/$(PRODUCT).bin $(R2R_PRODUCT)3.bin 

# Build the loader
	cmoc -DPRODUCT=\"$(PRODUCT_UPPER)\" -o $(R2R_PRODUCT).bin support/coco/loader.c

# Create the disk with the loader and both versions of the program
	$(RM) $(COCO_DISK)
	decb dskini $(COCO_DISK)
	echo RUNM\"$(PRODUCT_UPPER)\" > $(BUILD_DIR)/$(PRODUCT)/coco/autoexec.bas
	decb copy -t -0 $(BUILD_DIR)/$(PRODUCT)/coco/autoexec.bas $(COCO_DISK),AUTOEXEC.BAS
	writecocofile $(COCO_DISK) $(R2R_PRODUCT).bin
	writecocofile $(COCO_DISK) $(R2R_PRODUCT)12.bin
	writecocofile $(COCO_DISK) $(R2R_PRODUCT)3.bin

test-coco-dist:
#   Launch dist disk in emulator

#	Copy to fujinet-pc SD drive. On first run, mount that drive for future runs
	cp $(COCO_DISK) ~/Documents/fujinetpc-coco/SD
#	Mount the disk in FujiNet-PC (assumes host 1 is SD)
	curl -s "http://localhost:8000/browse/host/1/$(PRODUCT).dsk?action=newmount&slot=1&mode=r" >/dev/null
	curl -s "http://localhost:8000/mount?mountall=1&redirect=1" >/dev/null
	cd ~/mame_coco;mame coco -ui_active -throttle -window -nomaximize -resolution 1300x1024 -autoboot_delay 2 -nounevenstretch  -autoboot_command ""
#	cd ~/mame_coco;mame coco3 -ui_active -throttle -window -nomaximize -resolution 1300x1024 -autoboot_delay 2 -nounevenstretch  -autoboot_command ""
