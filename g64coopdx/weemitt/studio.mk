# The studio build (make studio, make studio-windows): the window program with the brute forcer (bruteforce/).
# The Makefile includes this file when STUDIO is 1.
#
# The game's objects are linked into one relocatable object, game.o, as the brute forcer's engine does
# (bruteforce/docs/engine.md). Its writable data goes into the sections gstate_data and gstate_bss, which a savestate
# copies, and the game's calls of the functions in bruteforce/engine/hooks.def go to the engine's hooks. The game's
# memory (gen/ram.S) gets a section of its own, gram_bss. The platform layer, the renderer and the menu stay outside
# the saved state. devview.c is game code that only the overlays read: it stays outside too.

BF := bruteforce

ifeq ($(TARGET),windows)
STUDIO_LD := $(MINGW)-ld
STUDIO_OBJCOPY := $(MINGW)-objcopy
# A state holds pointers to the program's code and data: the program loads at one fixed address, without ASLR and
# without a relocation table (bruteforce/Makefile). The 64-bit program keeps MinGW's usual base.
ifeq ($(BITS),64)
LDFLAGS += -Wl,--disable-dynamicbase -Wl,--disable-reloc-section -Wl,--image-base=0x140000000
# After the relocatable link, MinGW's inline functions would leave unwind entries that the final link cannot place
# (bruteforce/Makefile). The game's code needs no unwind tables.
GAME_CFLAGS += -fno-asynchronous-unwind-tables -fno-unwind-tables
GAME_CXXFLAGS += -fno-asynchronous-unwind-tables -fno-unwind-tables
else
LDFLAGS += -Wl,--disable-dynamicbase -Wl,--disable-reloc-section -Wl,--large-address-aware -Wl,--image-base=0x08000000
endif
else
STUDIO_LD := ld -m $(if $(filter 64,$(BITS)),elf_x86_64,elf_i386)
STUDIO_OBJCOPY := objcopy
ifeq ($(BITS),64)
# The program loads at one fixed address (bruteforce/Makefile); the game's objects stay position-independent.
LDFLAGS := -no-pie -Wl,-z,noexecstack
endif
endif
# The 64-bit Linux game is position-independent: its data with addresses is in .data.rel sections, which a state copies
# too (bruteforce/Makefile).
STUDIO_DATA_REL := $(if $(and $(filter 64,$(BITS)),$(filter-out windows,$(TARGET))),$(foreach s,.data.rel \
                   .data.rel.local .data.rel.ro .data.rel.ro.local,--rename-section $(s)=gstate_data))

HOST_CFLAGS += -DPORT_STUDIO -I$(BF)/engine -I$(BF)/src
# g64coopdx: the online program keeps its own folder for the player's files (src/port/prefpath.h).
HOST_CFLAGS += -DPORT_PREF_ORG='"g64coopdx"' -DPORT_PREF_APP='"Glover"'
HOST_CXXFLAGS += -DPORT_PREF_ORG='"g64coopdx"' -DPORT_PREF_APP='"Glover"'
HOST_CXXFLAGS += -DPORT_STUDIO -I$(BF)/engine
BF_CFLAGS := $(ARCH_FLAGS) -std=gnu99 -O2 -g -fno-pie -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare \
             -I$(BF)/engine -I$(BF)/src -I$(BUILD)/bf -DBUILD_OPT='"studio"' -DGLOVER_EMBEDDED

STUDIO_HOOKS := $(shell sed -n 's/^\(HOOK[01A]\|OFF0\|DRAW0\|SKIP[0P]\)(\([A-Za-z0-9_]*\)[),].*/\2/p' $(BF)/engine/hooks.def)
STUDIO_GAME_OBJS := $(filter-out $(BUILD)/gen/ram.o $(BUILD)/src/port/devview.o,$(GAME_OBJS))
STUDIO_RAM_OBJ := $(BUILD)/gen/ram-studio.o
BF_ENGINE_OBJS := $(patsubst %.c,$(BUILD)/bf/%.o,$(addprefix engine/,engine.c track.c hooks.c split.c)) \
                  $(BUILD)/bf/symbols.o
BF_PROGRAM_OBJS := $(patsubst $(BF)/%.c,$(BUILD)/bf/%.o,$(wildcard $(BF)/src/*.c))
STUDIO_OBJS := $(BUILD)/src/port/studio.o
# g64coopdx: the online mode (src/client/netplay.c of the repository around this copy) and what it needs.
G64_ROOT := ..
G64_SRCS := $(addprefix $(G64_ROOT)/src/,client/netplay.c client/instances.c client/imsg.c client/pack.c client/packzip.c client/packopts.c client/levcheck.c session/session.c session/seal.c \
            net/udp.c rollback/rollback.c rollback/engine_game.c client/sound.c client/soundout.c client/crowdsound.c client/slotsound.c client/podsound.c client/podwatch.c client/podsave.c client/podtour.c client/podghost.c client/podpick.c \
            client/fla2.c client/rombanks.c client/rombanks_game.c client/bankcheck.c client/bankranges.c \
            client/bankranges_table.c client/packrom.c client/freecam.c client/firstperson.c client/vrview.c client/vrinput.c client/vrxr.c client/forge.c client/cheats.c client/scale.c client/editcam.c client/forgelev.c client/canvas.c client/bossfree.c client/nonstop.c client/flyover.c client/soloslots.c client/packdir.c client/pausestyle.c client/pausedeluxe.c client/pauseslots.c client/pausemenu.c client/osk.c client/practice.c client/practicefile.c client/prmenu.c client/prbind.c client/prmenus.c client/prmemview.c client/swappack.c client/swapload.c client/swaps.c client/soundswap.c client/modelswap.c)
# g64coopdx: the Archipelago client (src/archipelago) and its libraries, mbedTLS and zlib, which
# tools/build_ap_deps.sh builds into deps/ap-linux64 and deps/ap-mingw64.
G64_AP_SRCS := $(addprefix $(G64_ROOT)/src/archipelago/,apclient.c apnet.c approto.c apjson.c apws.c apsave.c)
G64_AP_DIR := deps/$(if $(filter windows,$(TARGET)),ap-mingw64,ap-linux64)
G64_AP_LIBS := -L$(G64_AP_DIR)/lib -lmbedtls -lmbedx509 -lmbedcrypto -lz $(if $(filter windows,$(TARGET)),-lcrypt32)
G64_SRCS += $(G64_AP_SRCS)
# g64coopdx: the updater (src/update, docs/updates.md), with the same libraries.
G64_UPDATE_SRCS := $(addprefix $(G64_ROOT)/src/update/,upver.c uphttp.c uparchive.c upfiles.c upnet.c update.c)
G64_SRCS += $(G64_UPDATE_SRCS)
G64_OBJS := $(patsubst $(G64_ROOT)/src/%.c,$(BUILD)/g64/%.o,$(G64_SRCS))
$(patsubst $(G64_ROOT)/src/%.c,$(BUILD)/g64/%.o,$(G64_AP_SRCS) $(G64_UPDATE_SRCS) $(G64_ROOT)/src/client/swappack.c): BF_CFLAGS += -I$(G64_AP_DIR)/include
STUDIO_OBJS += $(G64_OBJS) $(BUILD)/src/port/g64launcher.o $(BUILD)/src/port/g64pausestyles.o $(BUILD)/g64/monocypher.o

# The Windows program's icon and version (src/port/g64coopdx.rc).
ifeq ($(TARGET),windows)
STUDIO_OBJS += $(BUILD)/g64coopdx.res.o
$(BUILD)/g64coopdx.res.o: src/port/g64coopdx.rc src/port/g64coopdx.ico $(G64_VERSION_FILE)
	@mkdir -p $(dir $@)
	$(MINGW)-windres -Isrc/port -DG64_VERSION='\"$(G64_VERSION)\"' -DG64_VERSION_NUMS=$(G64_VERSION_NUMS) $< -O coff -o $@
endif

# The cryptography library that seals the session's messages (third_party/monocypher of the repository around).
$(BUILD)/g64/monocypher.o: $(G64_ROOT)/third_party/monocypher/monocypher.c
	@mkdir -p $(dir $@)
	$(CC) $(BF_CFLAGS) -c $< -o $@

# The custom options' table (src/game/g64customdef.h) sets the size of arrays in the launcher, the session and the
# instances: each object that includes it is compiled again when it changes.
$(BUILD)/src/port/g64launcher.o: src/port/g64launcher.cpp src/port/g64launcher.h src/game/g64title.h src/game/g64models.h $(G64_ROOT)/src/client/netplay.h src/port/u8file.h $(G64_ROOT)/src/archipelago/apclient.h \
                                 src/port/g64custompage.h src/port/g64settings.h src/game/g64customdef.h
	@mkdir -p $(dir $@)
	$(CXX) $(HOST_CXXFLAGS) -c $< -o $@

# The pause menu's styles drawn with ImGui (src/client/pausestyle.h).
$(BUILD)/src/port/g64pausestyles.o: src/port/g64pausestyles.cpp $(G64_ROOT)/src/client/netplay.h \
        $(G64_ROOT)/src/client/pausestyle.h $(G64_ROOT)/src/client/pausedeluxe.h $(G64_ROOT)/src/client/pauseslots.h $(G64_ROOT)/src/client/pausemenu.h $(G64_ROOT)/src/client/osk.h src/gfx/gfx.h
	@mkdir -p $(dir $@)
	$(CXX) $(HOST_CXXFLAGS) -c $< -o $@

$(BUILD)/g64/%.o: $(G64_ROOT)/src/%.c $(wildcard $(G64_ROOT)/src/*/*.h) src/port/u8file.h src/game/g64customdef.h
	@mkdir -p $(dir $@)
	$(CC) $(BF_CFLAGS) -c $< -o $@

# The build id: the commit the program is built from. The session's hello carries it, and a host refuses a joiner
# of another build (src/session/session.h). The header is written again only when the commit changes, and the online
# mode's code is compiled again then. G64_BUILD overrides it (a release can pass its own).
G64_BUILD ?= $(shell git -C $(G64_ROOT) rev-parse --short=12 HEAD 2>/dev/null || echo dev)
G64_BUILD_H := $(BUILD)/g64/g64build.h
G64_BUILD_LINE := \#define G64_BUILD_ID "$(G64_BUILD)"
$(shell mkdir -p $(BUILD)/g64 && { echo '$(G64_BUILD_LINE)' | cmp -s - $(G64_BUILD_H) || echo '$(G64_BUILD_LINE)' > $(G64_BUILD_H); })

$(BUILD)/g64/client/netplay.o: $(G64_ROOT)/src/client/netplay.c $(wildcard $(G64_ROOT)/src/*/*.h) src/port/u8file.h src/game/g64customdef.h $(G64_BUILD_H)
	@mkdir -p $(dir $@)
	$(CC) $(BF_CFLAGS) -DG64_BUILD_HEADER -I$(BUILD)/g64 -c $< -o $@

# The OpenXR layer of the VR mode talks to SDL and OpenGL, with the Khronos headers of third_party/openxr.
$(BUILD)/g64/client/vrxr.o: $(G64_ROOT)/src/client/vrxr.c $(G64_ROOT)/src/client/vrxr.h $(G64_ROOT)/src/client/vrview.h \
                            $(wildcard $(G64_ROOT)/third_party/openxr/include/openxr/*.h)
	@mkdir -p $(dir $@)
	$(CC) $(HOST_CFLAGS) -I$(G64_ROOT)/third_party/openxr/include -c $< -o $@

# The swap packs talk to SDL and the renderer (src/client/swaps.h).
$(BUILD)/g64/client/swaps.o: $(G64_ROOT)/src/client/swaps.c $(wildcard $(G64_ROOT)/src/*/*.h) src/gfx/gfx.h src/port/u8file.h
	@mkdir -p $(dir $@)
	$(CC) $(HOST_CFLAGS) -c $< -o $@

# The sound output talks to SDL.
$(BUILD)/g64/client/soundout.o: $(G64_ROOT)/src/client/soundout.c $(wildcard $(G64_ROOT)/src/*/*.h) src/lib/glover.h
	@mkdir -p $(dir $@)
	$(CC) $(HOST_CFLAGS) -c $< -o $@

$(BUILD)/game.o: $(STUDIO_GAME_OBJS) $(BF)/engine/hooks.def
	$(STUDIO_LD) -r -d $(addprefix --wrap=,$(STUDIO_HOOKS)) -o $@.tmp $(STUDIO_GAME_OBJS)
	$(STUDIO_OBJCOPY) --rename-section .data=gstate_data --rename-section .bss=gstate_bss $(STUDIO_DATA_REL) $@.tmp $@
	rm -f $@.tmp
	@python3 $(BF)/tools/checkgame.py $@ $(TARGET) $(BITS)

$(STUDIO_RAM_OBJ): $(BUILD)/gen/ram.o
	$(STUDIO_OBJCOPY) --rename-section .bss=gram_bss $< $@

$(BUILD)/bf/symbols.c: gen/ram.S $(BF)/tools/gensyms.py
	@mkdir -p $(dir $@)
	python3 $(BF)/tools/gensyms.py $< > $@

$(BUILD)/bf/symbols.o: $(BUILD)/bf/symbols.c $(BF)/engine/engine.h
	$(CC) $(BF_CFLAGS) -c $< -o $@

$(BUILD)/bf/%.o: $(BF)/%.c $(wildcard $(BF)/engine/*.h $(BF)/src/*.h) $(BF)/engine/hooks.def
	@mkdir -p $(dir $@)
	$(CC) $(BF_CFLAGS) -c $< -o $@

# The build's identity in a state file (src/port/studio.c): a hash of game.o, which holds the game's code and the
# layout of its variables, and the program's version.
$(BUILD)/src/port/studio.o: src/port/studio.c src/port/studio.h $(BF)/engine/engine.h $(BUILD)/game.o $(BUILD)/build-id
	@mkdir -p $(dir $@)
	$(CC) $(HOST_CFLAGS) -DSTUDIO_GAME_HASH=0x$$(sha256sum $(BUILD)/game.o | cut -c1-16)ull \
	    -DSTUDIO_VERSION="\"$$(cat $(BUILD)/build-id)\"" -c $< -o $@

$(BUILD)/src/port/platform.o: src/port/studio.h

$(EXE): $(BUILD)/game.o $(STUDIO_RAM_OBJ) $(BUILD)/src/port/devview.o $(HOST_OBJS) $(BF_ENGINE_OBJS) \
        $(BF_PROGRAM_OBJS) $(STUDIO_OBJS)
	$(CXX) $(ARCH_FLAGS) $(LDFLAGS) -o $@ $^ $(G64_AP_LIBS) $(SDL_LIBS) -lm $(if $(filter windows,$(TARGET)),-lws2_32 -lbcrypt,-lrt -lpthread)

$(BUILD)/src/port/menu.o: src/port/studio.h
