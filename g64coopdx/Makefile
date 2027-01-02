# The build. The game comes from the copy of weemitt in weemitt/ and is built by its own Makefile, at 64 bits only.
# The game's output goes to weemitt/build/; the rest goes to build/.

VERSION ?= dev
JOBS ?= $(shell nproc 2>/dev/null || echo 4)
WEEMITT := $(MAKE) -C weemitt -j$(JOBS)

PHONY_SOUND := sound sound-build studio-sound-build studio-sound
.PHONY: $(PHONY_SOUND)
.PHONY: test-relay client game windows headless savestates savestates-test rollback-game-build rollback-game twoplayers-build twoplayers levelstart-build levelstart meshguards-build meshguards bankwalk-build bankwalk packbanks-build packbanks scenery-build scenery models-build models levcheck-build levcheck rombanks-build rombanks bots-build bots swaps-build swaps levfuzz-build levfuzz memfull-build memfull platgone-build platgone christmas-build christmas forge-build forge forgesweep cheats-build cheats practice-build practice scale-build scale mods-build mods rules-build rules botplay-build botplay calls-build calls custom-build custom customwindow instances-build instances crossbuild-build crossbuild solosave console startscreen menu forgewindow cheatswindow lobbywindow pausewindow vrtest vrxr regress server test test-c test-windows fuzz $(FUZZ_TARGETS) image packtool packtool-windows hide-build hide apworld ap-build ap ap-deps ap-deps-windows ap-test ap-live

# The online program for Linux: weemitt/build/studio64/weemitt-studio (needs SDL2). It's weemitt's studio at 64 bits
# with g64coopdx's online mode: --host PORT --players N, or --join HOST[:PORT] (docs/playing-online.md). Its sound comes
# from weemitt's library with the real sound player, next to it as g64coopdx-sound.so (src/client/soundout.h).
client: ap-deps
	$(WEEMITT) studio64
	$(WEEMITT) lib64-sound
	cp weemitt/build/lib64-sound/libglover.so weemitt/build/studio64/g64coopdx-sound.so

# The game's window program for Linux: weemitt/build/linux64/weemitt (needs SDL2).
game:
	$(WEEMITT) linux64

# The game's window program for Windows: weemitt/build/windows64/weemitt.exe (needs MinGW-w64 and SDL2 for MinGW,
# weemitt/docs/building.md).
windows:
	$(WEEMITT) windows64

# The test build without a window: weemitt/build/headless64/weemitt.
headless:
	$(WEEMITT) headless64

# The brute forcer's engine with its savestates, at 64 bits: weemitt/bruteforce/build/linux64/glover and
# weemitt/bruteforce/build/windows64/glover.exe.
savestates:
	$(MAKE) -C weemitt/bruteforce -j$(JOBS) BITS=64
	$(MAKE) -C weemitt/bruteforce -j$(JOBS) windows64

# The engine's tests on both 64-bit programs, the Windows one under Wine (needs the ROM, Wine and a 64-bit prefix).
# They compare the game with the 32-bit Linux build, which needs gcc-multilib.
savestates-test: savestates
	$(MAKE) -C weemitt/bruteforce -j$(JOBS)
	cd weemitt/bruteforce && WINE=$(WINE64) WINEPREFIX=$(WINEPREFIX64) python3 tests/run.py --build build/linux64 --wine \
	    --wine-build build/windows64

# The rollback core with the real game (tests/rom/rollback_game.c), for Linux and for Windows. They link the engine
# that make savestates builds.
ENGINE_LINUX := weemitt/bruteforce/build/linux64/libglover.a
ENGINE_WINDOWS := weemitt/bruteforce/build/windows64/libglover.a
# The check of a pack's models.bin and what it needs, for every program that reads packs (src/client/pack.c). The
# table of the game's bank switch (src/client/bankranges.h) is for programs that don't link the game;
# tools/gen_bankranges.py writes it.
BANKRANGES_SRC := src/client/bankranges.c src/client/bankranges_table.c
MODELS_SRC := src/client/bankcheck.c src/client/rombanks.c src/client/fla2.c
MODELS_DEPS := src/client/bankcheck.h src/client/rombanks.h src/client/fla2.h src/client/bankranges.h
ROLLBACK_GAME_SRC := tests/rom/rollback_game.c src/rollback/engine_game.c src/rollback/rollback.c \
                     weemitt/src/port/statehash.c

rollback-game-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/rollback_game $(ROLLBACK_GAME_SRC) \
	    $(ENGINE_LINUX) -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/rollback_game.exe $(ROLLBACK_GAME_SRC) $(ENGINE_WINDOWS) -lm

# The online game's sound with rollbacks (tests/rom/sound.c), on Linux and under Wine; the outputs must be equal (needs
# the ROM in GLOVER_ROM).
SOUND_SRC := tests/rom/sound.c src/client/sound.c src/rollback/engine_game.c src/rollback/rollback.c \
             weemitt/src/port/statehash.c
sound-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/sound $(SOUND_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/sound.exe $(SOUND_SRC) $(ENGINE_WINDOWS) -lm

sound: sound-build
	build/tests/sound "$$GLOVER_ROM" > build/tests/sound.out
	tail -1 build/tests/sound.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/sound.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/sound-windows.out
	cmp build/tests/sound.out build/tests/sound-windows.out

# The studio's sound changes nothing in the game (tests/rom/studio_sound.c, weemitt/docs/studio.md, "Sound"): levels
# with the sound table off and on, the pause and a seek back, then the brute forcer plays the same input and its trace
# must be the same (needs the ROM in GLOVER_ROM).
STUDIO_SOUND_LEVELS := 10 13 16 36
studio-sound-build:
	$(MAKE) -C weemitt/bruteforce -j$(JOBS) BITS=64
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/studio_sound tests/rom/studio_sound.c \
	    src/client/sound.c $(ENGINE_LINUX) -lm -lrt -lpthread

studio-sound: studio-sound-build
	@mkdir -p build/tests/studio-sound
	set -e; for l in $(STUDIO_SOUND_LEVELS); do \
	    build/tests/studio_sound "$$GLOVER_ROM" $$l 900 build/tests/studio-sound/input-$$l.txt \
	        build/tests/studio-sound/sound-$$l.trace; \
	    weemitt/bruteforce/build/linux64/glover play --rom "$$GLOVER_ROM" --level $$l \
	        --input build/tests/studio-sound/input-$$l.txt --trace > build/tests/studio-sound/bruteforce-$$l.trace; \
	    cmp build/tests/studio-sound/sound-$$l.trace build/tests/studio-sound/bruteforce-$$l.trace; \
	    echo "level $$l: the brute forcer's trace is the same"; \
	done

# One host and three clients play level 13 over a lossy simulated network, on Linux and under Wine (needs the ROM in
# GLOVER_ROM).
rollback-game: rollback-game-build
	build/tests/rollback_game "$$GLOVER_ROM" 600 > build/tests/rollback_game.out || \
	    { cat build/tests/rollback_game.out; exit 1; }
	cat build/tests/rollback_game.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/rollback_game.exe "$$GLOVER_ROM" 600 | \
	    tr -d '\r' > build/tests/rollback_game-windows.out
	cat build/tests/rollback_game-windows.out
	grep -q 'offline run' build/tests/rollback_game.out
	grep -c '^FAIL' build/tests/rollback_game-windows.out | grep -qx 0
	grep 'offline run' build/tests/rollback_game.out > build/tests/game-hash-linux.txt
	grep 'offline run' build/tests/rollback_game-windows.out > build/tests/game-hash-windows.txt
	cmp build/tests/game-hash-linux.txt build/tests/game-hash-windows.txt

# Players who join and leave a game (tests/rom/members.c), the pause menu's choices
# (tests/rom/pause.c), each player's crystal scene in the cave (tests/rom/cave.c) and
# exits in the online game (tests/rom/exits.c), enemies, puzzles, respawns, world hazards, garibs, pick-ups, bosses and bonus levels with more than one player
# (tests/rom/enemies.c, tests/rom/puzzles.c, tests/rom/respawn.c, tests/rom/hazards.c, tests/rom/collect.c, tests/rom/bosses.c, tests/rom/bonus.c), the look-around mode (tests/rom/lookaround.c), the mouse's camera and clicks (tests/rom/mouselook.c), the frame's limits with 16 players (tests/rom/limits.c), tips (tests/rom/tips.c), a cameo that a player sets off (tests/rom/cameos.c), each player's ball texture (tests/rom/textures.c), each player's glove and ball models (tests/rom/playermodels.c) and the host's "any ball" rule (tests/rom/anyball.c), on Linux and under Wine; the outputs must be equal (needs the ROM).
MEMBERS_SRC := tests/rom/members.c weemitt/src/port/statehash.c
PAUSE_SRC := tests/rom/pause.c weemitt/src/port/statehash.c
CAVE_SRC := tests/rom/cave.c weemitt/src/port/statehash.c
EXITS_SRC := tests/rom/exits.c weemitt/src/port/statehash.c
ENEMIES_SRC := tests/rom/enemies.c weemitt/src/port/statehash.c
PUZZLES_SRC := tests/rom/puzzles.c weemitt/src/port/statehash.c
RESPAWN_SRC := tests/rom/respawn.c weemitt/src/port/statehash.c
HAZARDS_SRC := tests/rom/hazards.c weemitt/src/port/statehash.c
COLLECT_SRC := tests/rom/collect.c weemitt/src/port/statehash.c
BOSSES_SRC := tests/rom/bosses.c weemitt/src/port/statehash.c
BONUS_SRC := tests/rom/bonus.c weemitt/src/port/statehash.c
LOOKAROUND_SRC := tests/rom/lookaround.c weemitt/src/port/statehash.c
LIMITS_SRC := tests/rom/limits.c weemitt/src/port/statehash.c
TIPS_SRC := tests/rom/tips.c weemitt/src/port/statehash.c
CAMEOS_SRC := tests/rom/cameos.c weemitt/src/port/statehash.c
TEXTURES_SRC := tests/rom/textures.c weemitt/src/port/statehash.c
PLAYERMODELS_SRC := tests/rom/playermodels.c weemitt/src/port/statehash.c
ANYBALL_SRC := tests/rom/anyball.c weemitt/src/port/statehash.c
MOUSELOOK_ROM_SRC := tests/rom/mouselook.c weemitt/src/port/mouselook.c weemitt/src/port/statehash.c
twoplayers-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/members $(MEMBERS_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/members.exe $(MEMBERS_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/exits $(EXITS_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/exits.exe $(EXITS_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/pause $(PAUSE_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/pause.exe $(PAUSE_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/cave $(CAVE_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/cave.exe $(CAVE_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/enemies $(ENEMIES_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/enemies.exe $(ENEMIES_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/puzzles $(PUZZLES_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/puzzles.exe $(PUZZLES_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/respawn $(RESPAWN_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/respawn.exe $(RESPAWN_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/hazards $(HAZARDS_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/hazards.exe $(HAZARDS_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/collect $(COLLECT_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/collect.exe $(COLLECT_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/bosses $(BOSSES_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/bosses.exe $(BOSSES_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/bonus $(BONUS_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/bonus.exe $(BONUS_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/lookaround $(LOOKAROUND_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/lookaround.exe $(LOOKAROUND_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/limits $(LIMITS_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/limits.exe $(LIMITS_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/tips $(TIPS_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/tips.exe $(TIPS_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/cameos $(CAMEOS_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/cameos.exe $(CAMEOS_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/textures $(TEXTURES_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/textures.exe $(TEXTURES_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/playermodels $(PLAYERMODELS_SRC) \
	    $(ENGINE_LINUX) -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/playermodels.exe $(PLAYERMODELS_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/anyball $(ANYBALL_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/anyball.exe $(ANYBALL_SRC) $(ENGINE_WINDOWS) -lm
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/mouselook $(MOUSELOOK_ROM_SRC) \
	    $(ENGINE_LINUX) -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/mouselook.exe $(MOUSELOOK_ROM_SRC) $(ENGINE_WINDOWS) -lm

twoplayers: twoplayers-build
	build/tests/members "$$GLOVER_ROM" > build/tests/members.out
	tail -1 build/tests/members.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/members.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/members-windows.out
	cmp build/tests/members.out build/tests/members-windows.out
	build/tests/pause "$$GLOVER_ROM" > build/tests/pause.out
	tail -1 build/tests/pause.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/pause.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/pause-windows.out
	cmp build/tests/pause.out build/tests/pause-windows.out
	build/tests/cave "$$GLOVER_ROM" > build/tests/cave.out
	tail -1 build/tests/cave.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/cave.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/cave-windows.out
	cmp build/tests/cave.out build/tests/cave-windows.out
	build/tests/exits "$$GLOVER_ROM" > build/tests/exits.out
	tail -1 build/tests/exits.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/exits.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/exits-windows.out
	cmp build/tests/exits.out build/tests/exits-windows.out
	build/tests/enemies "$$GLOVER_ROM" > build/tests/enemies.out
	tail -1 build/tests/enemies.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/enemies.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/enemies-windows.out
	cmp build/tests/enemies.out build/tests/enemies-windows.out
	build/tests/puzzles "$$GLOVER_ROM" > build/tests/puzzles.out
	tail -1 build/tests/puzzles.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/puzzles.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/puzzles-windows.out
	cmp build/tests/puzzles.out build/tests/puzzles-windows.out
	build/tests/respawn "$$GLOVER_ROM" > build/tests/respawn.out
	tail -1 build/tests/respawn.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/respawn.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/respawn-windows.out
	cmp build/tests/respawn.out build/tests/respawn-windows.out
	build/tests/hazards "$$GLOVER_ROM" > build/tests/hazards.out
	tail -1 build/tests/hazards.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/hazards.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/hazards-windows.out
	cmp build/tests/hazards.out build/tests/hazards-windows.out
	build/tests/collect "$$GLOVER_ROM" > build/tests/collect.out
	tail -1 build/tests/collect.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/collect.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/collect-windows.out
	cmp build/tests/collect.out build/tests/collect-windows.out
	build/tests/bosses "$$GLOVER_ROM" > build/tests/bosses.out
	tail -1 build/tests/bosses.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/bosses.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/bosses-windows.out
	cmp build/tests/bosses.out build/tests/bosses-windows.out
	build/tests/bonus "$$GLOVER_ROM" > build/tests/bonus.out
	tail -1 build/tests/bonus.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/bonus.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/bonus-windows.out
	cmp build/tests/bonus.out build/tests/bonus-windows.out
	build/tests/lookaround "$$GLOVER_ROM" > build/tests/lookaround.out
	tail -1 build/tests/lookaround.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/lookaround.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/lookaround-windows.out
	cmp build/tests/lookaround.out build/tests/lookaround-windows.out
	build/tests/mouselook "$$GLOVER_ROM" > build/tests/mouselook.out
	tail -1 build/tests/mouselook.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/mouselook.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/mouselook-windows.out
	cmp build/tests/mouselook.out build/tests/mouselook-windows.out
	build/tests/limits "$$GLOVER_ROM" > build/tests/limits.out
	tail -1 build/tests/limits.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/limits.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/limits-windows.out
	cmp build/tests/limits.out build/tests/limits-windows.out
	build/tests/tips "$$GLOVER_ROM" > build/tests/tips.out
	tail -1 build/tests/tips.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/tips.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/tips-windows.out
	cmp build/tests/tips.out build/tests/tips-windows.out
	build/tests/cameos "$$GLOVER_ROM" > build/tests/cameos.out
	tail -1 build/tests/cameos.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/cameos.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/cameos-windows.out
	cmp build/tests/cameos.out build/tests/cameos-windows.out
	build/tests/textures "$$GLOVER_ROM" > build/tests/textures.out
	tail -1 build/tests/textures.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/textures.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/textures-windows.out
	cmp build/tests/textures.out build/tests/textures-windows.out
	build/tests/playermodels "$$GLOVER_ROM" > build/tests/playermodels.out
	tail -1 build/tests/playermodels.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/playermodels.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/playermodels-windows.out
	cmp build/tests/playermodels.out build/tests/playermodels-windows.out
	build/tests/anyball "$$GLOVER_ROM" > build/tests/anyball.out
	tail -1 build/tests/anyball.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/anyball.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/anyball-windows.out
	cmp build/tests/anyball.out build/tests/anyball-windows.out

# The level file check against the game's own parser, on every level of the ROM, on Linux and under Wine
# (tests/rom/levcheck.c); the two outputs must be equal (needs the ROM in GLOVER_ROM).
LEVCHECK_SRC := tests/rom/levcheck.c src/client/levcheck.c src/client/pack.c src/client/packzip.c src/client/packrom.c $(MODELS_SRC) src/client/rombanks_game.c \
    $(BANKRANGES_SRC) third_party/monocypher/monocypher.c \
    weemitt/src/port/statehash.c
levcheck-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/levcheck $(LEVCHECK_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/levcheck.exe $(LEVCHECK_SRC) $(ENGINE_WINDOWS) -lm

levcheck: levcheck-build
	build/tests/levcheck "$$GLOVER_ROM" > build/tests/levcheck.out || { cat build/tests/levcheck.out; exit 1; }
	tail -1 build/tests/levcheck.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/levcheck.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/levcheck-windows.out
	cmp build/tests/levcheck.out build/tests/levcheck-windows.out

# The index of the ROM's banks and the bounded FLA2 reader against the game's loaders and decompressor, on every bank
# of the ROM, on Linux and under Wine (tests/rom/rombanks.c); the two outputs must be equal (needs the ROM in
# GLOVER_ROM). The time the index took goes to stderr.
ROMBANKS_SRC := tests/rom/rombanks.c src/client/rombanks.c src/client/rombanks_game.c src/client/fla2.c $(BANKRANGES_SRC) \
    third_party/monocypher/monocypher.c weemitt/src/port/statehash.c
rombanks-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/rombanks $(ROMBANKS_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/rombanks.exe $(ROMBANKS_SRC) $(ENGINE_WINDOWS) -lm

rombanks: rombanks-build
	build/tests/rombanks "$$GLOVER_ROM" > build/tests/rombanks.out || { cat build/tests/rombanks.out; exit 1; }
	tail -1 build/tests/rombanks.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/rombanks.exe "$$GLOVER_ROM" \
	    > build/tests/rombanks-windows.raw || { tr -d '\r' < build/tests/rombanks-windows.raw; exit 1; }
	tr -d '\r' < build/tests/rombanks-windows.raw > build/tests/rombanks-windows.out
	cmp build/tests/rombanks.out build/tests/rombanks-windows.out

# Every level built from the power-on state, twice, on Linux and under Wine (tests/rom/levelstart.c); the two outputs
# must be equal (needs the ROM in GLOVER_ROM).
LEVELSTART_SRC := tests/rom/levelstart.c weemitt/src/port/statehash.c
levelstart-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/levelstart $(LEVELSTART_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/levelstart.exe $(LEVELSTART_SRC) $(ENGINE_WINDOWS) -lm

levelstart: levelstart-build
	build/tests/levelstart "$$GLOVER_ROM" > build/tests/levelstart.out
	tail -1 build/tests/levelstart.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/levelstart.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/levelstart-windows.out
	cmp build/tests/levelstart.out build/tests/levelstart-windows.out

# The game with meshes that have no texture coordinates and no vertex colors, as a pack's meshes have none, on Linux
# and under Wine (tests/rom/meshguards.c); the two outputs must be equal (needs the ROM in GLOVER_ROM).
MESHGUARDS_SRC := tests/rom/meshguards.c weemitt/src/port/statehash.c
meshguards-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/meshguards $(MESHGUARDS_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/meshguards.exe $(MESHGUARDS_SRC) $(ENGINE_WINDOWS) -lm

meshguards: meshguards-build
	build/tests/meshguards "$$GLOVER_ROM" > build/tests/meshguards.out
	cat build/tests/meshguards.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/meshguards.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/meshguards-windows.out
	cmp build/tests/meshguards.out build/tests/meshguards-windows.out

# A level pack's own banks loaded by the real game (tests/rom/bankwalk.c): the words the game's loaders change are the
# words the bank check's shadow walk changes, the banks play as scenery, the heap with 16 players, and the collision
# planes' limits, on Linux and under Wine; the two outputs must be equal (needs the ROM in GLOVER_ROM).
BANKWALK_SRC := tests/rom/bankwalk.c tests/fuzz/bankwalk.c src/client/bankcheck.c src/client/rombanks.c \
    src/client/fla2.c src/client/levcheck.c third_party/monocypher/monocypher.c weemitt/src/port/statehash.c
bankwalk-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/bankwalk $(BANKWALK_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/bankwalk.exe $(BANKWALK_SRC) $(ENGINE_WINDOWS) -lm

bankwalk: bankwalk-build
	build/tests/bankwalk "$$GLOVER_ROM" > build/tests/bankwalk.out || { cat build/tests/bankwalk.out; exit 1; }
	grep -E '^(FAIL|heap:|the largest)' build/tests/bankwalk.out || true
	tail -1 build/tests/bankwalk.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/bankwalk.exe "$$GLOVER_ROM" \
	    > build/tests/bankwalk-windows.raw || { tr -d '\r' < build/tests/bankwalk-windows.raw; exit 1; }
	tr -d '\r' < build/tests/bankwalk-windows.raw > build/tests/bankwalk-windows.out
	cmp build/tests/bankwalk.out build/tests/bankwalk-windows.out

# Retail banks that a level pack names, loaded into the game's table (tests/rom/packbanks.c): each bank's cost, every
# allowed object bank 4 at a time in every level with 16 players, the costliest banks, retail objects as scenery, the
# ball's and the hand's names, save and load, and the end of the level, on Linux and under Wine; the two outputs must
# be equal (needs the ROM in GLOVER_ROM).
PACKBANKS_SRC := tests/rom/packbanks.c src/client/levcheck.c src/client/pack.c src/client/packzip.c src/client/packrom.c $(MODELS_SRC) \
    $(BANKRANGES_SRC) src/client/rombanks_game.c third_party/monocypher/monocypher.c weemitt/src/port/statehash.c
packbanks-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/packbanks $(PACKBANKS_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/packbanks.exe $(PACKBANKS_SRC) $(ENGINE_WINDOWS) -lm

packbanks: packbanks-build
	build/tests/packbanks "$$GLOVER_ROM" > build/tests/packbanks.out || { cat build/tests/packbanks.out; exit 1; }
	grep -E '^(FAIL|every level|the costliest)' build/tests/packbanks.out || true
	tail -1 build/tests/packbanks.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/packbanks.exe "$$GLOVER_ROM" \
	    > build/tests/packbanks-windows.raw || { tr -d '\r' < build/tests/packbanks-windows.raw; exit 1; }
	tr -d '\r' < build/tests/packbanks-windows.raw > build/tests/packbanks-windows.out
	cmp build/tests/packbanks.out build/tests/packbanks-windows.out

# Many scenery objects in one level file (tests/rom/scenery.c): the case from docs/discovery/model-banks.md (object
# bank 29 in level 35), also with 16 players; each of 9 levels with its objects in turn and with one object again and
# again up to the parser's limit; and every level with an unknown object. The level plays or stops as unplayable, on
# Linux and under Wine. The two outputs must be equal (needs the ROM in GLOVER_ROM).
SCENERY_SRC := tests/rom/scenery.c src/client/levcheck.c src/client/rombanks.c src/client/fla2.c \
    src/client/rombanks_game.c $(BANKRANGES_SRC) third_party/monocypher/monocypher.c weemitt/src/port/statehash.c
scenery-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/scenery $(SCENERY_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/scenery.exe $(SCENERY_SRC) $(ENGINE_WINDOWS) -lm

scenery: scenery-build
	build/tests/scenery "$$GLOVER_ROM" > build/tests/scenery.out || { cat build/tests/scenery.out; exit 1; }
	grep -E '^FAIL' build/tests/scenery.out || true
	tail -2 build/tests/scenery.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/scenery.exe "$$GLOVER_ROM" \
	    > build/tests/scenery-windows.raw || { tr -d '\r' < build/tests/scenery-windows.raw; exit 1; }
	tr -d '\r' < build/tests/scenery-windows.raw > build/tests/scenery-windows.out
	cmp build/tests/scenery.out build/tests/scenery-windows.out

# May a pack's own models be platforms (tests/rom/models.c)? Platforms, bridges, debris and water with the pack's
# models, on Linux and under Wine. The two outputs must be equal (needs the ROM in GLOVER_ROM).
MODELTEST_SRC := tests/rom/models.c src/client/bankcheck.c src/client/rombanks.c src/client/fla2.c src/client/levcheck.c \
    third_party/monocypher/monocypher.c weemitt/src/port/statehash.c
models-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/models $(MODELTEST_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/models.exe $(MODELTEST_SRC) $(ENGINE_WINDOWS) -lm

models: models-build
	build/tests/models "$$GLOVER_ROM" > build/tests/models.out || { cat build/tests/models.out; exit 1; }
	grep -E '^(FAIL|ok   every case)' build/tests/models.out || true
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/models.exe "$$GLOVER_ROM" \
	    > build/tests/models-windows.raw || { tr -d '\r' < build/tests/models-windows.raw; exit 1; }
	tr -d '\r' < build/tests/models-windows.raw > build/tests/models-windows.out
	cmp build/tests/models.out build/tests/models-windows.out
	@echo "Linux and Windows give the same output"

SWAPS_SRC := tests/rom/swaps.c src/client/levcheck.c src/client/pack.c src/client/packzip.c $(MODELS_SRC) third_party/monocypher/monocypher.c \
    weemitt/src/port/statehash.c
swaps-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/swaps $(SWAPS_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread

# Every level with every other level's file in its place: the game plays it or stops it, and never crashes (Linux).
swaps: swaps-build
	build/tests/swaps "$$GLOVER_ROM" 1500 > build/tests/swaps.out || { grep FAIL build/tests/swaps.out; exit 1; }
	tail -1 build/tests/swaps.out

# Damaged copies of every level's file that pass the check before loading: the game plays them or stops them, and
# never crashes (tests/rom/levfuzz.c; Linux). LEVFUZZ_COPIES is the number of copies for each level.
LEVFUZZ_COPIES ?= 40
LEVFUZZ_SRC := tests/rom/levfuzz.c src/client/levcheck.c src/client/pack.c src/client/packzip.c $(MODELS_SRC) third_party/monocypher/monocypher.c \
    weemitt/src/port/statehash.c
# The custom option CHRISTMAS: the ice on the water and its thin sections (tests/rom/christmas.c), with the ROM. Linux
# and Windows must print the same.
CHRISTMAS_SRC := tests/rom/christmas.c weemitt/src/port/statehash.c
christmas-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/christmas $(CHRISTMAS_SRC) \
	    $(ENGINE_LINUX) -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/christmas.exe $(CHRISTMAS_SRC) $(ENGINE_WINDOWS) -lm

christmas: christmas-build
	build/tests/christmas "$$GLOVER_ROM" > build/tests/christmas.out || { cat build/tests/christmas.out; exit 1; }
	tail -1 build/tests/christmas.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/christmas.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/christmas-windows.out
	cmp build/tests/christmas.out build/tests/christmas-windows.out

# A platform that is freed under a spike or a vent, and a full debris table (tests/rom/platgone.c), with the ROM. Linux
# and Windows must print the same.
PLATGONE_SRC := tests/rom/platgone.c weemitt/src/port/statehash.c
platgone-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/platgone $(PLATGONE_SRC) \
	    $(ENGINE_LINUX) -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/platgone.exe $(PLATGONE_SRC) $(ENGINE_WINDOWS) -lm

platgone: platgone-build
	build/tests/platgone "$$GLOVER_ROM" > build/tests/platgone.out || { cat build/tests/platgone.out; exit 1; }
	tail -1 build/tests/platgone.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/platgone.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/platgone-windows.out
	cmp build/tests/platgone.out build/tests/platgone-windows.out

# A level that fills the game's memory while it runs stops as unplayable (tests/rom/memfull.c), with the ROM. Linux
# and Windows print the same.
memfull-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/memfull tests/rom/memfull.c \
	    $(ENGINE_LINUX) -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/memfull.exe tests/rom/memfull.c $(ENGINE_WINDOWS) -lm

memfull: memfull-build
	build/tests/memfull "$$GLOVER_ROM" > build/tests/memfull.out || { cat build/tests/memfull.out; exit 1; }
	tail -1 build/tests/memfull.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/memfull.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/memfull-windows.out
	cmp build/tests/memfull.out build/tests/memfull-windows.out

levfuzz-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/levfuzz $(LEVFUZZ_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread

levfuzz: levfuzz-build
	build/tests/levfuzz "$$GLOVER_ROM" $(LEVFUZZ_COPIES) 600 > build/tests/levfuzz.out || { grep FAIL build/tests/levfuzz.out; exit 1; }
	tail -1 build/tests/levfuzz.out

# Every level with 8 and with 16 players who press buttons and push sticks at random, and with 8 under the host's
# "any ball" rule (tests/rom/bots.c), on Linux and under Wine; the outputs must be equal (needs the ROM in GLOVER_ROM).
BOTS_SRC := tests/rom/bots.c weemitt/src/port/statehash.c
# Level 14 from frame 0 with seeds that once crashed the game: two players' frog tongues shared one bullet. Each run
# is PLAYERS,FRAMES and its words, split at the commas.
BOTS_TONGUES := 8,1000,level=14,seed=1,quiet=0 8,1000,level=14,seed=3,quiet=0 16,600,level=14,seed=777,quiet=0
bots-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/bots $(BOTS_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/bots.exe $(BOTS_SRC) $(ENGINE_WINDOWS) -lm

bots: bots-build
	build/tests/bots "$$GLOVER_ROM" 8 1500 > build/tests/bots.out
	build/tests/bots "$$GLOVER_ROM" 16 1500 >> build/tests/bots.out
	build/tests/bots "$$GLOVER_ROM" 8 1500 any >> build/tests/bots.out
	for run in $(BOTS_TONGUES); do build/tests/bots "$$GLOVER_ROM" $$(echo $$run | tr , ' ') >> build/tests/bots.out \
	    || exit 1; done
	grep "every level\|level 14 runs" build/tests/bots.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/bots.exe "$$GLOVER_ROM" 8 1500 | tr -d '\r' \
	    > build/tests/bots-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/bots.exe "$$GLOVER_ROM" 16 1500 | tr -d '\r' \
	    >> build/tests/bots-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/bots.exe "$$GLOVER_ROM" 8 1500 any | tr -d '\r' \
	    >> build/tests/bots-windows.out
	for run in $(BOTS_TONGUES); do WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/bots.exe \
	    "$$GLOVER_ROM" $$(echo $$run | tr , ' ') | tr -d '\r' >> build/tests/bots-windows.out; done
	cmp build/tests/bots.out build/tests/bots-windows.out

# The Forge's edits with the real game (tests/rom/forge.c), on Linux and under Wine; the outputs must be equal (needs
# the ROM in GLOVER_ROM).
FORGE_ROM_SRC := tests/rom/forge.c src/client/instances.c src/client/imsg.c src/client/cheats.c src/client/scale.c src/client/podpick.c src/client/forge.c \
                 src/client/forgelev.c src/client/canvas.c src/client/levcheck.c src/client/pack.c src/client/packzip.c src/client/packrom.c $(MODELS_SRC) \
                 $(BANKRANGES_SRC) src/client/rombanks_game.c third_party/monocypher/monocypher.c \
                 src/rollback/engine_game.c src/rollback/rollback.c weemitt/src/port/statehash.c
forge-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/forge $(FORGE_ROM_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/forge.exe $(FORGE_ROM_SRC) $(ENGINE_WINDOWS) -lm

forge: forge-build
	build/tests/forge "$$GLOVER_ROM" > build/tests/forge.out || { cat build/tests/forge.out; exit 1; }
	tail -1 build/tests/forge.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/forge.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/forge-windows.out
	cmp build/tests/forge.out build/tests/forge-windows.out

# The host's start level and the cheats of the online game with the real game (tests/rom/cheats.c), on Linux and under
# Wine; the outputs must be equal (needs the ROM in GLOVER_ROM).
CHEATS_ROM_SRC := tests/rom/cheats.c src/client/instances.c src/client/imsg.c src/client/cheats.c src/client/scale.c src/client/podpick.c src/client/forge.c \
                  src/rollback/engine_game.c src/rollback/rollback.c weemitt/src/port/statehash.c
cheats-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/cheats $(CHEATS_ROM_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/cheats.exe $(CHEATS_ROM_SRC) $(ENGINE_WINDOWS) -lm

cheats: cheats-build
	build/tests/cheats "$$GLOVER_ROM" > build/tests/cheats.out || { cat build/tests/cheats.out; exit 1; }
	tail -1 build/tests/cheats.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/cheats.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/cheats-windows.out
	cmp build/tests/cheats.out build/tests/cheats-windows.out

# Practice's tools with the real game (tests/rom/practice.c): the quick actions, save and load, the warp, the reset,
# frame advance and slow motion; on Linux and under Wine; the outputs must be equal (needs the ROM in GLOVER_ROM).
PRACTICE_ROM_SRC := tests/rom/practice.c src/client/practice.c src/client/practicefile.c src/client/instances.c src/client/imsg.c \
                    src/client/cheats.c src/client/scale.c src/client/podpick.c src/client/forge.c src/rollback/engine_game.c \
                    src/rollback/rollback.c weemitt/src/port/statehash.c
practice-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/practice $(PRACTICE_ROM_SRC) \
	    $(ENGINE_LINUX) -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/practice.exe $(PRACTICE_ROM_SRC) $(ENGINE_WINDOWS) -lm

practice: practice-build
	build/tests/practice "$$GLOVER_ROM" > build/tests/practice.out || { cat build/tests/practice.out; exit 1; }
	tail -1 build/tests/practice.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/practice.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/practice-windows.out
	cmp build/tests/practice.out build/tests/practice-windows.out

# The map scaler with the real game (tests/rom/scale.c), on Linux and under Wine; the outputs must be equal (needs
# the ROM in GLOVER_ROM).
SCALE_ROM_SRC := tests/rom/scale.c src/client/instances.c src/client/imsg.c src/client/cheats.c src/client/scale.c src/client/podpick.c \
                 src/client/forge.c src/rollback/engine_game.c src/rollback/rollback.c weemitt/src/port/statehash.c
scale-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/scale $(SCALE_ROM_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/scale.exe $(SCALE_ROM_SRC) $(ENGINE_WINDOWS) -lm

scale: scale-build
	build/tests/scale "$$GLOVER_ROM" > build/tests/scale.out || { cat build/tests/scale.out; exit 1; }
	tail -1 build/tests/scale.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/scale.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/scale-windows.out
	cmp build/tests/scale.out build/tests/scale-windows.out

# The game-mode packs Flood and Clones (packs/), and a script's first-person mode, with the real game and two players
# (tests/rom/mods.c), on Linux and under Wine; the outputs must be equal (needs the ROM in GLOVER_ROM).
MODS_ROM_SRC := tests/rom/mods.c src/client/instances.c src/client/imsg.c src/client/cheats.c src/client/scale.c src/client/podpick.c src/client/forge.c \
                src/rollback/engine_game.c src/rollback/rollback.c weemitt/src/port/statehash.c
mods-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/mods $(MODS_ROM_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/mods.exe $(MODS_ROM_SRC) $(ENGINE_WINDOWS) -lm

mods: mods-build
	build/tests/mods "$$GLOVER_ROM" > build/tests/mods.out || { cat build/tests/mods.out; exit 1; }
	tail -1 build/tests/mods.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/mods.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/mods-windows.out
	cmp build/tests/mods.out build/tests/mods-windows.out

# The extra game-mode packs Tethered, Hot Potato and Garib Race (packs-extra/) with the real game
# and two or three players, and a place that a player left and another takes in seven of the packs (tests/rom/rules.c),
# on Linux and under Wine; the outputs must be equal (needs the ROM in GLOVER_ROM).
RULES_ROM_SRC := tests/rom/rules.c src/client/instances.c src/client/imsg.c src/client/cheats.c src/client/scale.c src/client/podpick.c \
                 src/client/forge.c src/rollback/engine_game.c src/rollback/rollback.c weemitt/src/port/statehash.c
rules-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/rules $(RULES_ROM_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/rules.exe $(RULES_ROM_SRC) $(ENGINE_WINDOWS) -lm

rules: rules-build
	build/tests/rules "$$GLOVER_ROM" > build/tests/rules.out || { cat build/tests/rules.out; exit 1; }
	tail -1 build/tests/rules.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/rules.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/rules-windows.out
	cmp build/tests/rules.out build/tests/rules-windows.out

# The players that the computer plays, steered by a script, with the real game and four players (tests/rom/botplay.c),
# on Linux and under Wine; the outputs must be equal (needs the ROM in GLOVER_ROM).
BOTPLAY_ROM_SRC := $(subst tests/rom/rules.c,tests/rom/botplay.c,$(RULES_ROM_SRC))
botplay-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/botplay $(BOTPLAY_ROM_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/botplay.exe $(BOTPLAY_ROM_SRC) $(ENGINE_WINDOWS) -lm

botplay: botplay-build
	build/tests/botplay "$$GLOVER_ROM" > build/tests/botplay.out || { cat build/tests/botplay.out; exit 1; }
	tail -1 build/tests/botplay.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/botplay.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/botplay-windows.out
	cmp build/tests/botplay.out build/tests/botplay-windows.out

# The script calls of version 4 with the real game and three players, their sounds through rollbacks, and each kind of
# effect in every level (tests/rom/calls.c), on Linux and under Wine; the outputs must be equal (needs the ROM in
# GLOVER_ROM).
CALLS_ROM_SRC := $(subst tests/rom/rules.c,tests/rom/calls.c,$(RULES_ROM_SRC)) src/client/sound.c
calls-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/calls $(CALLS_ROM_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/calls.exe $(CALLS_ROM_SRC) $(ENGINE_WINDOWS) -lm

calls: calls-build
	build/tests/calls "$$GLOVER_ROM" > build/tests/calls.out || { cat build/tests/calls.out; exit 1; }
	tail -1 build/tests/calls.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/calls.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/calls-windows.out
	cmp build/tests/calls.out build/tests/calls-windows.out

# The custom options with the real game, two players and a late joiner (tests/rom/custom.c), on Linux and under Wine;
# the outputs must be equal (needs the ROM in GLOVER_ROM).
CUSTOM_ROM_SRC := tests/rom/custom.c src/client/instances.c src/client/imsg.c src/client/cheats.c src/client/scale.c \
                  src/client/podpick.c src/client/forge.c src/rollback/engine_game.c src/rollback/rollback.c \
                  weemitt/src/port/statehash.c src/session/session.c src/session/seal.c \
                  third_party/monocypher/monocypher.c src/net/udp.c src/client/pack.c src/client/packzip.c src/client/packrom.c \
                  src/client/levcheck.c src/client/bankcheck.c src/client/rombanks.c src/client/fla2.c \
                  src/client/bankranges.c src/client/bankranges_table.c
custom-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/custom $(CUSTOM_ROM_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/custom.exe $(CUSTOM_ROM_SRC) $(ENGINE_WINDOWS) -lm -lws2_32 -lbcrypt

custom: custom-build
	build/tests/custom "$$GLOVER_ROM" > build/tests/custom.out || { cat build/tests/custom.out; exit 1; }
	tail -1 build/tests/custom.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/custom.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/custom-windows.out
	cmp build/tests/custom.out build/tests/custom-windows.out
# The extra game-mode packs Hide and Seek, Prop Hunt and Tag (packs-extra/) with the real game, three players and a late
# joiner (tests/rom/hide.c). On Linux; under Wine its output must be the same (needs the ROM in GLOVER_ROM).
HIDE_ROM_SRC := tests/rom/hide.c src/client/instances.c src/client/imsg.c src/client/cheats.c src/client/scale.c src/client/podpick.c src/client/forge.c \
                src/client/bossfree.c src/client/canvas.c src/client/levcheck.c src/client/pack.c src/client/packzip.c src/client/packrom.c \
                $(MODELS_SRC) $(BANKRANGES_SRC) src/client/rombanks_game.c third_party/monocypher/monocypher.c \
                src/rollback/engine_game.c src/rollback/rollback.c weemitt/src/port/statehash.c
hide-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/hide $(HIDE_ROM_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/hide.exe $(HIDE_ROM_SRC) $(ENGINE_WINDOWS) -lm

hide: hide-build
	build/tests/hide "$$GLOVER_ROM" > build/tests/hide.out || { cat build/tests/hide.out; exit 1; }
	tail -1 build/tests/hide.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/hide.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/hide-windows.out
	cmp build/tests/hide.out build/tests/hide-windows.out

# The Non-stop packs (packs-extra/non-stop, packs-extra/non-stop-straight) with the real game and two players
# (tests/rom/nonstop.c), on Linux and under Wine; the outputs must be equal (needs the ROM in GLOVER_ROM).
.PHONY: nonstop-build nonstop
NONSTOP_ROM_SRC := tests/rom/nonstop.c src/client/instances.c src/client/imsg.c src/client/cheats.c src/client/scale.c src/client/podpick.c \
                   src/client/forge.c src/client/nonstop.c src/client/flyover.c src/client/levcheck.c src/client/pack.c src/client/packzip.c src/client/packrom.c \
                   $(MODELS_SRC) $(BANKRANGES_SRC) src/client/rombanks_game.c third_party/monocypher/monocypher.c \
                   src/rollback/engine_game.c src/rollback/rollback.c weemitt/src/port/statehash.c
nonstop-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/nonstop $(NONSTOP_ROM_SRC) \
	    $(ENGINE_LINUX) -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/nonstop.exe $(NONSTOP_ROM_SRC) $(ENGINE_WINDOWS) -lm

nonstop: nonstop-build
	build/tests/nonstop "$$GLOVER_ROM" > build/tests/nonstop.out || { cat build/tests/nonstop.out; exit 1; }
	tail -1 build/tests/nonstop.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/nonstop.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/nonstop-windows.out
	cmp build/tests/nonstop.out build/tests/nonstop-windows.out

# Non-stop's portraits' flyovers in the window (tests/rom/nonstop_window.py): the middle portrait's flyover plays, the
# plaque is the game's without it, and the hash is the same; Linux, under Xvfb (needs the ROM in GLOVER_ROM).
.PHONY: nonstopwindow
nonstopwindow: client
	python3 tests/rom/nonstop_window.py --exe weemitt/build/studio64/weemitt-studio

# The extra game-mode packs Lava Waves, Hot Floor, Shrinking World and Chaos (packs-extra/) with the real game and two
# players (tests/rom/chaos.c), on Linux and under Wine; the outputs must be equal (needs the ROM in GLOVER_ROM).
.PHONY: chaos-build chaos
CHAOS_ROM_SRC := tests/rom/chaos.c src/client/instances.c src/client/imsg.c src/client/cheats.c src/client/scale.c src/client/podpick.c \
                 src/client/forge.c src/rollback/engine_game.c src/rollback/rollback.c weemitt/src/port/statehash.c
chaos-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/chaos $(CHAOS_ROM_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/chaos.exe $(CHAOS_ROM_SRC) $(ENGINE_WINDOWS) -lm

chaos: chaos-build
	build/tests/chaos "$$GLOVER_ROM" > build/tests/chaos.out || { cat build/tests/chaos.out; exit 1; }
	tail -1 build/tests/chaos.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/chaos.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/chaos-windows.out
	cmp build/tests/chaos.out build/tests/chaos-windows.out

# The extra game modes in the window, under Xvfb: a host and a joiner through a lobby of the test's own
# (tests/rom/chaos_window.py; needs the ROM and xdotool).
.PHONY: chaoswindow
chaoswindow: client server
	python3 tests/rom/chaos_window.py --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby

# The extra game-mode packs Hunter 1 to 6 and Horror (packs-extra/) with the real game and two players
# (tests/rom/hunter.c), on Linux and under Wine; the outputs must be equal (needs the ROM in GLOVER_ROM). First the
# hunter's steering without the game (tests/net/hunter_test.c).
.PHONY: hunter-build hunter hunter-unit
HUNTER_ROM_SRC := tests/rom/hunter.c src/client/instances.c src/client/imsg.c src/client/cheats.c src/client/scale.c src/client/podpick.c \
                  src/client/forge.c src/rollback/engine_game.c src/rollback/rollback.c weemitt/src/port/statehash.c
build/tests/hunter_test: tests/net/hunter_test.c weemitt/src/game/g64huntersteer.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/hunter_test.c -lm

hunter-unit: build/tests/hunter_test
	build/tests/hunter_test > build/tests/hunter_test.out || { cat build/tests/hunter_test.out; exit 1; }
	tail -1 build/tests/hunter_test.out

test: hunter-unit

# The basketball mode's physics and geometry without the game (tests/net/hoops_test.c), and the header compiled as
# C++ (the game's files are C++).
.PHONY: hoops-unit
build/tests/hoops_test: tests/net/hoops_test.c weemitt/src/game/g64hoopsphys.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) -ffp-contract=off $(SANITIZE) -o $@ tests/net/hoops_test.c -lm
	$(CXX) -x c++ -std=gnu++14 -Wall -Wextra -Werror -fsyntax-only -include weemitt/src/game/g64hoopsphys.h /dev/null

hoops-unit: build/tests/hoops_test
	build/tests/hoops_test > build/tests/hoops_test.out || { cat build/tests/hoops_test.out; exit 1; }
	tail -1 build/tests/hoops_test.out

test: hoops-unit

# Swap packs' files without the game (src/client/swappack.h, src/client/swapload.h), on Linux and under Wine: the
# PNG reader against the files of tests/net/swappng.py, swap.txt, swaps.txt and a swaps folder. Both must print the
# same.
.PHONY: swappack-unit swappack-unit-windows
SWAPPACK_SRC := src/client/swappack.c src/client/swapload.c src/client/soundswap.c src/client/modelswap.c
SWAPPACK_DEPS := src/client/swappack.h src/client/swapload.h src/client/soundswap.h src/client/modelswap.h weemitt/src/port/u8file.h
build/tests/swappack_test: tests/net/swappack_test.c $(SWAPPACK_SRC) $(SWAPPACK_DEPS) | ap-deps
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -I $(AP_LINUX)/include -o $@ tests/net/swappack_test.c $(SWAPPACK_SRC) \
	    -L $(AP_LINUX)/lib -lz -lm
build/tests/swappack_test.exe: tests/net/swappack_test.c $(SWAPPACK_SRC) $(SWAPPACK_DEPS) | ap-deps-windows
	@mkdir -p build/tests
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -I $(AP_MINGW)/include -o $@ tests/net/swappack_test.c \
	    $(SWAPPACK_SRC) -L $(AP_MINGW)/lib -lz -lm
build/tests/swappng/cases.txt: tests/net/swappng.py
	python3 tests/net/swappng.py build/tests/swappng

swappack-unit: build/tests/swappack_test build/tests/swappng/cases.txt
	build/tests/swappack_test build/tests/swappng build/tests/swappack-linux > build/tests/swappack_test.out \
	    || { cat build/tests/swappack_test.out; exit 1; }
	tail -1 build/tests/swappack_test.out

swappack-unit-windows: build/tests/swappack_test.exe build/tests/swappng/cases.txt swappack-unit
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/swappack_test.exe build/tests/swappng \
	    build/tests/swappack-windows | tr -d '\r' > build/tests/swappack_test-windows.out
	tail -1 build/tests/swappack_test-windows.out
	cmp build/tests/swappack_test.out build/tests/swappack_test-windows.out

test: swappack-unit
test-windows: swappack-unit-windows

# Swap packs' sounds without the game (src/client/soundswap.h): the WAV reader, the names, the table, the mixer and
# a swaps folder's sounds, on Linux and under Wine. Both must print the same.
.PHONY: soundswap-unit soundswap-unit-windows
SOUNDSWAP_SRC := $(SWAPPACK_SRC)
SOUNDSWAP_DEPS := $(SWAPPACK_DEPS)
build/tests/soundswap_test: tests/net/soundswap_test.c $(SOUNDSWAP_SRC) $(SOUNDSWAP_DEPS) | ap-deps
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -I $(AP_LINUX)/include -o $@ tests/net/soundswap_test.c $(SOUNDSWAP_SRC) \
	    -L $(AP_LINUX)/lib -lz -lm
build/tests/soundswap_test.exe: tests/net/soundswap_test.c $(SOUNDSWAP_SRC) $(SOUNDSWAP_DEPS) | ap-deps-windows
	@mkdir -p build/tests
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -I $(AP_MINGW)/include -o $@ tests/net/soundswap_test.c \
	    $(SOUNDSWAP_SRC) -L $(AP_MINGW)/lib -lz -lm

soundswap-unit: build/tests/soundswap_test
	build/tests/soundswap_test build/tests/soundswap-linux > build/tests/soundswap_test.out \
	    || { cat build/tests/soundswap_test.out; exit 1; }
	tail -1 build/tests/soundswap_test.out

soundswap-unit-windows: build/tests/soundswap_test.exe soundswap-unit
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/soundswap_test.exe build/tests/soundswap-windows \
	    | tr -d '\r' > build/tests/soundswap_test-windows.out
	tail -1 build/tests/soundswap_test-windows.out
	cmp build/tests/soundswap_test.out build/tests/soundswap_test-windows.out

test: soundswap-unit
test-windows: soundswap-unit-windows

# Glod's pod physics without the game (weemitt/src/game/g64podphys.h).
.PHONY: pod-unit
build/tests/podphys_test: tests/net/podphys_test.c weemitt/src/game/g64podphys.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) -ffp-contract=off $(SANITIZE) -o $@ tests/net/podphys_test.c -lm
	$(CXX) -x c++ -std=gnu++14 -Wall -Wextra -Werror -fsyntax-only -include weemitt/src/game/g64podphys.h /dev/null

build/tests/podroad_test: tests/net/podroad_test.c weemitt/src/game/g64podroad.h weemitt/src/game/g64podsteer.h weemitt/src/game/g64podphys.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) -ffp-contract=off $(SANITIZE) -o $@ tests/net/podroad_test.c -lm
	$(CXX) -x c++ -std=gnu++14 -Wall -Wextra -Werror -fsyntax-only -include weemitt/src/game/g64podroad.h /dev/null

build/tests/podsteer_test: tests/net/podsteer_test.c weemitt/src/game/g64podsteer.h weemitt/src/game/g64podphys.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) -ffp-contract=off $(SANITIZE) -o $@ tests/net/podsteer_test.c -lm
	$(CXX) -x c++ -std=gnu++14 -Wall -Wextra -Werror -fsyntax-only -include weemitt/src/game/g64podsteer.h /dev/null

build/tests/podroster_test: tests/net/podroster_test.c weemitt/src/game/g64podroster.h weemitt/src/game/g64podmodels.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/podroster_test.c
	$(CXX) -x c++ -std=gnu++14 -Wall -Wextra -Werror -fsyntax-only -include weemitt/src/game/g64podroster.h /dev/null

build/tests/podecon_test: tests/net/podecon_test.c src/client/podecon.h weemitt/src/game/g64podroster.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/podecon_test.c

build/tests/podsave_test: tests/net/podsave_test.c src/client/podsave.c src/client/podsave.h src/client/podecon.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/podsave_test.c src/client/podsave.c

build/tests/podsave_fuzz: tests/fuzz/podsave_fuzz.c src/client/podsave.c src/client/podsave.h src/client/podecon.h
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/podsave_fuzz.c src/client/podsave.c

build/tests/podghost_test: tests/net/podghost_test.c src/client/podghost.c src/client/podghost.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/podghost_test.c src/client/podghost.c -lm

build/tests/podghost_fuzz: tests/fuzz/podghost_fuzz.c src/client/podghost.c src/client/podghost.h
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/podghost_fuzz.c src/client/podghost.c -lm

build/tests/podpick_test: tests/net/podpick_test.c src/client/podpick.c src/client/podpick.h \
    weemitt/src/game/g64podroster.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/podpick_test.c src/client/podpick.c

build/tests/podpick_fuzz: tests/fuzz/podpick_fuzz.c src/client/podpick.c src/client/podpick.h
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/podpick_fuzz.c src/client/podpick.c

build/tests/podtour_test: tests/net/podtour_test.c src/client/podtour.c src/client/podtour.h src/client/podsave.c \
    src/client/podsave.h src/client/podecon.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/podtour_test.c src/client/podtour.c src/client/podsave.c

pod-unit: build/tests/podphys_test build/tests/podsteer_test build/tests/podroad_test build/tests/podroster_test build/tests/podecon_test \
    build/tests/podsave_test build/tests/podtour_test build/tests/podghost_test build/tests/podpick_test
	build/tests/podphys_test > build/tests/podphys_test.out || { cat build/tests/podphys_test.out; exit 1; }
	tail -1 build/tests/podphys_test.out
	build/tests/podsteer_test > build/tests/podsteer_test.out || { cat build/tests/podsteer_test.out; exit 1; }
	tail -1 build/tests/podsteer_test.out
	build/tests/podroad_test > build/tests/podroad_test.out || { cat build/tests/podroad_test.out; exit 1; }
	python3 packs-extra/glod/make_roads.py --check > build/tests/podroads.out || { cat build/tests/podroads.out; exit 1; }
	tail -1 build/tests/podroad_test.out
	build/tests/podroster_test > build/tests/podroster_test.out || { cat build/tests/podroster_test.out; exit 1; }
	tail -1 build/tests/podroster_test.out
	build/tests/podecon_test > build/tests/podecon_test.out || { cat build/tests/podecon_test.out; exit 1; }
	tail -1 build/tests/podecon_test.out
	build/tests/podsave_test > build/tests/podsave_test.out || { cat build/tests/podsave_test.out; exit 1; }
	tail -1 build/tests/podsave_test.out
	build/tests/podtour_test > build/tests/podtour_test.out || { cat build/tests/podtour_test.out; exit 1; }
	tail -1 build/tests/podtour_test.out
	build/tests/podghost_test > build/tests/podghost_test.out || { cat build/tests/podghost_test.out; exit 1; }
	tail -1 build/tests/podghost_test.out
	build/tests/podpick_test > build/tests/podpick_test.out || { cat build/tests/podpick_test.out; exit 1; }
	tail -1 build/tests/podpick_test.out

test: pod-unit

# Every script call in weemitt/src/port/g64lua.c has its comment and its version in tools/script-api.txt.
.PHONY: scriptref-check
scriptref-check:
	python3 tools/scriptref.py
test: scriptref-check

# The starter templates (templates/): the level pack and the mode read as the game reads them.
.PHONY: templates-check
templates-check: build/g64pack
	build/g64pack check templates/game-mode > /dev/null
	build/g64pack check templates/level > /dev/null
	test -f templates/texture-pack/swap.txt
test: templates-check

hunter-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/hunter $(HUNTER_ROM_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/hunter.exe $(HUNTER_ROM_SRC) $(ENGINE_WINDOWS) -lm

hunter: hunter-unit hunter-build
	build/tests/hunter "$$GLOVER_ROM" > build/tests/hunter.out || { cat build/tests/hunter.out; exit 1; }
	tail -1 build/tests/hunter.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/hunter.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/hunter-windows.out
	cmp build/tests/hunter.out build/tests/hunter-windows.out

# The extra game-mode packs Basketball and Basketball Sim (packs-extra/basketball, packs-extra/basketball-sim) with the
# real game, two or three players and bots (tests/rom/hoops.c), on Linux and under Wine; the outputs must be equal
# (needs the ROM in GLOVER_ROM). First the physics without the game (make hoops-unit).
.PHONY: hoops-build hoops
HOOPS_ROM_SRC := tests/rom/hoops.c $(filter-out tests/rom/hide.c,$(HIDE_ROM_SRC))

hoops-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/hoops $(HOOPS_ROM_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/hoops.exe $(HOOPS_ROM_SRC) $(ENGINE_WINDOWS) -lm

hoops: hoops-unit hoops-build
	build/tests/hoops "$$GLOVER_ROM" > build/tests/hoops.out || { cat build/tests/hoops.out; exit 1; }
	tail -1 build/tests/hoops.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/hoops.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/hoops-windows.out
	cmp build/tests/hoops.out build/tests/hoops-windows.out

# Glod (packs-extra/glod) with the real game: races with 2 and 16 players over a lossy network, and the mode off.
# Linux and Wine must print the same (needs the ROM in GLOVER_ROM). First the physics without the game.
PODRACE_ROM_SRC := tests/rom/podrace.c $(filter-out tests/rom/hide.c,$(HIDE_ROM_SRC)) src/client/podwatch.c
.PHONY: podrace-build podrace
podrace-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -g -Wall -Wextra -Werror -no-pie -o build/tests/podrace $(PODRACE_ROM_SRC) \
	    $(ENGINE_LINUX) -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/podrace.exe $(PODRACE_ROM_SRC) $(ENGINE_WINDOWS) -lm

podrace: pod-unit podrace-build
	build/tests/podrace "$$GLOVER_ROM" > build/tests/podrace.out || { cat build/tests/podrace.out; exit 1; }
	tail -1 build/tests/podrace.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/podrace.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/podrace-windows.out
	cmp build/tests/podrace.out build/tests/podrace-windows.out

# Glod's tournament pages in the window (tests/rom/glod_window.py): a new slot, a part, a helper, a race to its end and
# its results, and glod.sav; Linux, under Xvfb (needs the ROM and xdotool).
.PHONY: glodwindow
glodwindow: client server
	python3 tests/rom/glod_window.py --rom "$$GLOVER_ROM" --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby

# Every row of the Forge's palette in every level: added, played on, saved and played from the saved file (the sweep
# of tests/rom/forge.c). Four runs at a time, on Linux (needs the ROM in GLOVER_ROM).
forgesweep: forge-build
	@for r in "0 11" "12 23" "24 35" "36 47"; do set -- $$r; \
	    build/tests/forge "$$GLOVER_ROM" sweep $$1 $$2 > build/tests/forgesweep-$$1.out 2>&1 & done; wait
	@cat build/tests/forgesweep-0.out build/tests/forgesweep-12.out build/tests/forgesweep-24.out \
	    build/tests/forgesweep-36.out > build/tests/forgesweep.out
	@grep -v "^ok  " build/tests/forgesweep.out || true
	@test "$$(grep -c '^ok   the Forge.s palette' build/tests/forgesweep.out)" = 4
	@echo "ok   the Forge's palette in every level: $$(grep -c '^ok  ' build/tests/forgesweep.out) checks"

# Players moving between instances of the real game (tests/rom/instances.c), on Linux and under Wine; the outputs must
# be equal (needs the ROM in GLOVER_ROM).
INSTANCES_SRC := tests/rom/instances.c src/client/instances.c src/client/imsg.c src/client/cheats.c src/client/scale.c src/client/podpick.c src/client/forge.c src/client/freecam.c src/rollback/engine_game.c \
                 src/rollback/rollback.c src/client/levcheck.c src/client/canvas.c src/client/pack.c src/client/packzip.c src/client/packrom.c $(MODELS_SRC) \
                 $(BANKRANGES_SRC) src/client/rombanks_game.c third_party/monocypher/monocypher.c \
                 weemitt/src/port/statehash.c
instances-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/instances $(INSTANCES_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/instances.exe $(INSTANCES_SRC) $(ENGINE_WINDOWS) -lm

instances: instances-build
	build/tests/instances "$$GLOVER_ROM" > build/tests/instances.out
	tail -1 build/tests/instances.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/instances.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/instances-windows.out
	cmp build/tests/instances.out build/tests/instances-windows.out

# The D-pad's speed under the free camera with the real game (tests/rom/dpad.c), on Linux and under Wine; the outputs must
# be equal (needs the ROM in GLOVER_ROM).
DPAD_ROM_SRC := $(subst tests/rom/instances.c,tests/rom/dpad.c,$(INSTANCES_SRC))
dpad-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/dpad $(DPAD_ROM_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/dpad.exe $(DPAD_ROM_SRC) $(ENGINE_WINDOWS) -lm

dpad: dpad-build
	build/tests/dpad "$$GLOVER_ROM" > build/tests/dpad.out || { cat build/tests/dpad.out; exit 1; }
	tail -1 build/tests/dpad.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/dpad.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/dpad-windows.out
	cmp build/tests/dpad.out build/tests/dpad-windows.out

# What tests/rom/crossbuild.py runs: the Linux headless build, and the Windows library with its test host.
crossbuild-build: headless
	$(WEEMITT) lib-windows64-stub
	$(WEEMITT) libhost-windows64

# The Linux and Windows builds give the same state and memory hash every frame (needs the ROM and Wine).
crossbuild: crossbuild-build
	python3 tests/rom/crossbuild.py

# Solo keeps its save: the online program plays alone, saves, quits and starts again, on Linux and under Wine. Also
# LEVEL SELECT and CHEATS, which write a file's progress back, Singleplayer's CONTINUE and NEW GAME, the way back to the
# start screen, solo's sound, the CHOSIS option and solo's own settings. It runs in a window under Xvfb (needs the ROM
# and xvfb-run). The Windows program plays its sound with g64coopdx-sound.dll beside it, as in a release.
solosave: client
	$(WEEMITT) studio-windows64
	$(WEEMITT) lib-windows64-sound
	cp weemitt/deps/SDL2-mingw/x86_64-w64-mingw32/bin/SDL2.dll weemitt/build/studio-windows64/
	cp weemitt/build/lib-windows64-sound/glover.dll weemitt/build/studio-windows64/g64coopdx-sound.dll
	python3 tests/rom/solosave.py --exe weemitt/build/studio64/weemitt-studio
	WINEPREFIX=$(WINEPREFIX64) python3 tests/rom/solosave.py --exe weemitt/build/studio-windows64/weemitt-studio.exe \
	    --wine $(WINE64)

# Solo's console input and sound (docs/console-faithful.md, milestone 2): a stick press moves the glove one frame
# later, with the console defaults and with the old behaviors; then CONSOLE_MINUTES (10) minutes of solo without a
# sound underrun. It runs in a window under Xvfb (needs the ROM and xvfb-run). Linux only.
CONSOLE_MINUTES ?= 10
console: client headless
	python3 tests/rom/console.py --exe weemitt/build/studio64/weemitt-studio --headless weemitt/build/headless64/weemitt \
	    --minutes $(CONSOLE_MINUTES)

# The online program from its start screen, under Xvfb, through a lobby on this machine: the wait pages' lines, chat
# typed in a game that the start screen started, a removed player, a host who leaves, a pack alone, the questions
# before a player leaves, full screen, and the start screen's glove and music (needs the ROM, Xvfb and xdotool). Linux
# only.
startscreen: client server
	python3 tests/rom/startscreen.py --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby

# The start screen's menu under Xvfb, through a lobby on this machine: every page, EXIT, ten rounds of host, NEW GAME
# and join with equal hashes and no growth in memory, the level editor, SINGLEPLAYER's tools, MODS and the mouse
# (needs the ROM and xdotool). Linux only. MENU_SHOTS=DIR takes a picture of each page and keeps them in DIR; it also
# adds a listed game's host and joiner.
menu: client server
	python3 tests/rom/menu.py --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby $(if $(MENU_SHOTS),--shots $(MENU_SHOTS))

# The Forge's edit mode in the window: a player alone with the keyboard and mouse and with a two-stick pad, then a
# host and a joiner through a local lobby; Linux, under Xvfb (needs the ROM and xdotool).
forgewindow: client server
	python3 tests/rom/forge_window.py --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby

# The start level and the Cheats window in the window: a host and a joiner through a local lobby, with the start
# screen's keys and the mouse; Linux, under Xvfb (needs the ROM and xdotool).
cheatswindow: client server
	python3 tests/rom/cheats_window.py --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby

# Swap packs online (tests/rom/swaps_window.py, docs/swap-packs.md): a host and a joiner with different swaps finish
# a level with no desync and no hash mismatch, and each window shows its own swaps; Linux, under Xvfb (needs the ROM,
# xdotool and ImageMagick).
.PHONY: swapswindow
swapswindow: client server
	python3 tests/rom/swaps_window.py --rom "$$GLOVER_ROM" --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby

.PHONY: packlistwindow
# A level pack and two add-ons in one session, with a player who joins late and lacks all three
# (tests/rom/packlist_window.py; needs the ROM in GLOVER_ROM, Xvfb and xdotool).
packlistwindow: client server
	python3 tests/rom/packlist_window.py --rom "$$GLOVER_ROM" --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby

.PHONY: reloadwindow
# /reload in the chat when playing alone: a mode's script read again, and its error named with the pack, the file
# and the line (tests/rom/reload_window.py; needs the ROM in GLOVER_ROM, Xvfb and xdotool).
reloadwindow: client server
	python3 tests/rom/reload_window.py --rom "$$GLOVER_ROM" --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby

.PHONY: modplaywindow
# A pack's PLAY has no practice tools, and PRACTICE's LOAD PACK has them (tests/rom/modplay_window.py; needs the ROM
# in GLOVER_ROM, Xvfb and xdotool).
modplaywindow: client server
	python3 tests/rom/modplay_window.py --rom "$$GLOVER_ROM" --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby

# The CUSTOM page in the window (tests/rom/custom_window.py): SINGLEPLAYER's and HOST GAME's, the keys and the mouse,
# custom.txt, a level played alone with the options, a host and a joiner with the same options, and NON-STOP; Linux,
# under Xvfb (needs the ROM and xdotool).
customwindow: client server
	python3 tests/rom/custom_window.py --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby

# Back to the lobby in the window (tests/rom/lobby_window.py): the host's pause menu takes a host and a joiner back to
# their waiting pages, and the host starts a new game in another level; Linux, under Xvfb (needs the ROM and xdotool).
lobbywindow: client server
	python3 tests/rom/lobby_window.py --exe weemitt/build/studio64/weemitt-studio --lobby build/lobby

# The pause menu in the window (tests/rom/pause_window.py): its fade in and out against the game's own, the game's
# memory and hash unchanged by it, A ignored while it fades in, and Settings in it: its sections and rows with the
# keys and the mouse, each change in options.txt or settings.ini at once, the Controls window and the controller's B
# that closes it, and no Settings in the Esc bar during a game; Linux, under Xvfb (needs the ROM and xdotool).
pausewindow: client
	python3 tests/rom/pause_window.py --exe weemitt/build/studio64/weemitt-studio

# The VR view without a headset (--vr-test, docs/vr.md): two eyes side by side, their small shift, the picture that
# follows the test head and stays when only the built view turns, and the same hash as without VR; Linux, under Xvfb
# (needs the ROM).
vrtest: client
	python3 tests/rom/vr_window.py --exe weemitt/build/studio64/weemitt-studio

# The VR mode's OpenXR layer (--vr, docs/vr.md) under Monado's simulated headset: the log's lines, the session and its
# frames, the mirror's two eyes, the same hash as without VR; without a runtime, and with a runtime that goes away, the
# game is drawn flat. Without monado-service it tests only the fallback. Linux, under Xvfb (needs the ROM).
vrxr: client
	python3 tests/rom/vr_xr.py --exe weemitt/build/studio64/weemitt-studio

# The game's logic against g64coopdx's baseline (needs the ROM). It records the baseline from the commit that
# BASELINE_REF in weemitt/tools/regress.py names, when none was recorded from that commit.
regress:
	cd weemitt && python3 tools/regress.py baseline --if-stale && python3 tools/regress.py check

# The lobby server: build/lobby
server:
	cd server && CGO_ENABLED=0 go build -trimpath -ldflags "-X main.version=$(VERSION)" -o ../build/lobby .

# g64coopdx's own C: the rollback core with the toy game. The Linux test build uses the sanitizers.
CC ?= cc
CFLAGS_TEST := -std=c99 -O1 -g -Wall -Wextra -Werror
SANITIZE := -fsanitize=address,undefined -fno-sanitize-recover=all
ROLLBACK_SRC := src/rollback/rollback.c tests/toy/toy.c
ROLLBACK_DEPS := $(ROLLBACK_SRC) src/rollback/rollback.h tests/toy/toy.h
MINGW64 ?= x86_64-w64-mingw32-gcc
# Wine, through tools/wine.sh, which unsets TMPDIR: Debian's and Ubuntu's Wine 9 abort at their start with TMPDIR set
# and no /run/user/UID. It is exported for the scripts that start Wine themselves (tests/rom/crossbuild.py,
# weemitt/tools/libcheck.py). Empty without Wine.
WINE64 ?= $(if $(shell command -v wine64 || command -v wine),$(CURDIR)/tools/wine.sh)
export WINE64
# A 64-bit Wine prefix, as weemitt/docs/building.md uses.
WINEPREFIX64 ?= $(HOME)/.wine64
FUZZ_TIME ?= 30

build/tests/loopback: tests/net/loopback.c $(ROLLBACK_DEPS)
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/loopback.c $(ROLLBACK_SRC)

# The mouse and the direction keys as a controller, without the game (tests/net/mouselook_test.c).
MOUSELOOK_SRC := weemitt/src/port/mouselook.c
build/tests/mouselook_test: tests/net/mouselook_test.c $(MOUSELOOK_SRC) weemitt/src/port/mouselook.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/mouselook_test.c $(MOUSELOOK_SRC)

build/tests/mouselook_test.exe: tests/net/mouselook_test.c $(MOUSELOOK_SRC) weemitt/src/port/mouselook.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/mouselook_test.c $(MOUSELOOK_SRC)

# The window's clock under VSync, without the game (tests/net/framepace_test.c).
build/tests/framepace_test: tests/net/framepace_test.c weemitt/src/port/framepace.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/framepace_test.c -lm

# The stick's mapping to the N64's gate, without the game (tests/net/stickgate_test.c).
STICKGATE_SRC := weemitt/src/port/stickgate.c
build/tests/stickgate_test: tests/net/stickgate_test.c $(STICKGATE_SRC) weemitt/src/port/stickgate.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/stickgate_test.c $(STICKGATE_SRC) -lm

build/tests/stickgate_test.exe: tests/net/stickgate_test.c $(STICKGATE_SRC) weemitt/src/port/stickgate.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/stickgate_test.c $(STICKGATE_SRC) -lm

# The free camera, without the game (tests/net/freecam_test.c).
build/tests/freecam_test: tests/net/freecam_test.c src/client/freecam.c src/client/freecam.h src/rollback/push.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/freecam_test.c src/client/freecam.c -lm

build/tests/freecam_test.exe: tests/net/freecam_test.c src/client/freecam.c src/client/freecam.h src/rollback/push.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/freecam_test.c src/client/freecam.c -lm

# The pause menu's table and the keys of its lists, without the game (tests/net/pausemenu_test.c).
build/tests/pausemenu_test: tests/net/pausemenu_test.c src/client/pausemenu.c src/client/pausemenu.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/pausemenu_test.c src/client/pausemenu.c

build/tests/pausemenu_test.exe: tests/net/pausemenu_test.c src/client/pausemenu.c src/client/pausemenu.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/pausemenu_test.c src/client/pausemenu.c

# The on-screen keyboard, without the game (tests/net/osk_test.c).
build/tests/osk_test: tests/net/osk_test.c src/client/osk.c src/client/osk.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/osk_test.c src/client/osk.c

build/tests/osk_test.exe: tests/net/osk_test.c src/client/osk.c src/client/osk.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/osk_test.c src/client/osk.c

# The basketball mode's arena sound, without the game or a sound device (tests/net/crowdsound_test.c). Its output
# has the measured levels; the samples are integers, so Linux and Windows print the same.
build/tests/crowdsound_test: tests/net/crowdsound_test.c src/client/crowdsound.c src/client/crowdsound.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/crowdsound_test.c src/client/crowdsound.c -lm

build/tests/crowdsound_test.exe: tests/net/crowdsound_test.c src/client/crowdsound.c src/client/crowdsound.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/crowdsound_test.c src/client/crowdsound.c -lm

# The Deluxe pause menu's slot machine and its sounds, without the game or a sound device (tests/net/slots_test.c).
# The samples are integers, so Linux and Windows print the same.
SLOTS_SRCS := tests/net/slots_test.c src/client/pauseslots.c src/client/slotsound.c
build/tests/slots_test: $(SLOTS_SRCS) src/client/pauseslots.h src/client/slotsound.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ $(SLOTS_SRCS)

build/tests/slots_test.exe: $(SLOTS_SRCS) src/client/pauseslots.h src/client/slotsound.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ $(SLOTS_SRCS)

# Glod's race sound, without the game or a sound device (tests/net/podsound_test.c). Its samples are integers, so
# Linux and Windows print the same.
build/tests/podsound_test: tests/net/podsound_test.c src/client/podsound.c src/client/podsound.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/podsound_test.c src/client/podsound.c -lm

# The camera director of Glod's watched races, without the game (tests/net/podwatch_test.c). It picks cameras on one
# machine and is outside the game's state, so only Linux runs it.
build/tests/podwatch_test: tests/net/podwatch_test.c src/client/podwatch.c src/client/podwatch.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/podwatch_test.c src/client/podwatch.c -lm

build/tests/podsound_test.exe: tests/net/podsound_test.c src/client/podsound.c src/client/podsound.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/podsound_test.c src/client/podsound.c -lm

# The first-person view, without the game (tests/net/firstperson_test.c).
build/tests/firstperson_test: tests/net/firstperson_test.c src/client/firstperson.c src/client/firstperson.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/firstperson_test.c src/client/firstperson.c -lm

build/tests/firstperson_test.exe: tests/net/firstperson_test.c src/client/firstperson.c src/client/firstperson.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/firstperson_test.c src/client/firstperson.c -lm

# The VR view's math, the first-person view's VR heading and the controllers' mapping, without the game
# (tests/net/vrview_test.c).
build/tests/vrview_test: tests/net/vrview_test.c src/client/vrview.c src/client/vrview.h src/client/firstperson.c \
                         src/client/firstperson.h src/client/vrinput.c src/client/vrinput.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/vrview_test.c src/client/vrview.c src/client/firstperson.c \
	    src/client/vrinput.c -lm

build/tests/vrview_test.exe: tests/net/vrview_test.c src/client/vrview.c src/client/vrview.h src/client/firstperson.c \
                             src/client/firstperson.h src/client/vrinput.c src/client/vrinput.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/vrview_test.c src/client/vrview.c src/client/firstperson.c \
	    src/client/vrinput.c -lm

# The renderer's blend of 3D sprites between two game frames, without the game (tests/net/interp_test.c).
INTERP_SRC := weemitt/src/gfx/gfx_interp.c weemitt/src/gfx/gfx_internal.h
build/tests/interp_test: tests/net/interp_test.c $(INTERP_SRC)
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -I weemitt/src/gfx -o $@ tests/net/interp_test.c weemitt/src/gfx/gfx_interp.c -lm

build/tests/interp_test.exe: tests/net/interp_test.c $(INTERP_SRC)
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -I weemitt/src/gfx -o $@ tests/net/interp_test.c weemitt/src/gfx/gfx_interp.c -lm

# The Forge's messages, host side and history, and its edit camera, without the game (tests/net/forge_test.c,
# tests/net/editcam_test.c).
build/tests/forge_test: tests/net/forge_test.c src/client/forge.c src/client/forge.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/forge_test.c src/client/forge.c -lm

build/tests/forge_test.exe: tests/net/forge_test.c src/client/forge.c src/client/forge.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/forge_test.c src/client/forge.c -lm

# The Forge's level writer, without the game (tests/net/forgelev_test.c).
FORGELEV_SRC := src/client/forgelev.c src/client/canvas.c src/client/levcheck.c
build/tests/forgelev_test: tests/net/forgelev_test.c $(FORGELEV_SRC) src/client/forgelev.h src/client/forgegame.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/forgelev_test.c $(FORGELEV_SRC) -lm

build/tests/forgelev_test.exe: tests/net/forgelev_test.c $(FORGELEV_SRC) src/client/forgelev.h src/client/forgegame.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/forgelev_test.c $(FORGELEV_SRC) -lm

build/tests/forgelev_fuzz: tests/fuzz/forgelev_fuzz.c $(FORGELEV_SRC) src/client/forgelev.h src/client/forgegame.h
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/forgelev_fuzz.c $(FORGELEV_SRC) -lm

build/tests/editcam_test: tests/net/editcam_test.c src/client/editcam.c src/client/editcam.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/editcam_test.c src/client/editcam.c -lm

build/tests/editcam_test.exe: tests/net/editcam_test.c src/client/editcam.c src/client/editcam.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/editcam_test.c src/client/editcam.c -lm

# Solo's save files read and written from outside the game (src/client/soloslots.c), without the game.
build/tests/soloslots_test: tests/net/soloslots_test.c src/client/soloslots.c src/client/soloslots.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/soloslots_test.c src/client/soloslots.c

build/tests/soloslots_test.exe: tests/net/soloslots_test.c src/client/soloslots.c src/client/soloslots.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/soloslots_test.c src/client/soloslots.c

# Practice's files, the best times and the ghosts (src/client/practicefile.c), without the game, and their fuzz target.
build/tests/practicefile_test: tests/net/practicefile_test.c src/client/practicefile.c src/client/practicefile.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/practicefile_test.c src/client/practicefile.c -lm

build/tests/practicefile_test.exe: tests/net/practicefile_test.c src/client/practicefile.c src/client/practicefile.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/practicefile_test.c src/client/practicefile.c -lm

# The practice menu (src/client/prmenu.c, prbind.c, prmenus.c) without the game, and its settings file's fuzz target.
PRMENU_SRC := src/client/prmenu.c src/client/prbind.c src/client/prmenus.c src/client/prmemview.c
PRMENU_H := src/client/prmenu.h src/client/prbind.h src/client/prtools.h
build/tests/prmenu_test: tests/net/prmenu_test.c $(PRMENU_SRC) $(PRMENU_H)
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/prmenu_test.c $(PRMENU_SRC)

build/tests/prmenu_test.exe: tests/net/prmenu_test.c $(PRMENU_SRC) $(PRMENU_H)
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/prmenu_test.c $(PRMENU_SRC)

build/tests/prsettings_fuzz: tests/fuzz/prsettings_fuzz.c src/client/prbind.c src/client/prmenu.c $(PRMENU_H)
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/prsettings_fuzz.c \
	    src/client/prbind.c src/client/prmenu.c

build/tests/practicefile_fuzz: tests/fuzz/practicefile_fuzz.c src/client/practicefile.c src/client/practicefile.h
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/practicefile_fuzz.c \
	    src/client/practicefile.c -lm

# The removal of a pack the player owns (src/client/packdir.c), without the game.
build/tests/packopts_test: tests/net/packopts_test.c src/client/packopts.c src/client/packopts.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/packopts_test.c src/client/packopts.c

build/tests/packopts_test.exe: tests/net/packopts_test.c src/client/packopts.c src/client/packopts.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/packopts_test.c src/client/packopts.c

build/tests/packopts_fuzz: tests/fuzz/packopts_fuzz.c src/client/packopts.c src/client/packopts.h
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/packopts_fuzz.c src/client/packopts.c

build/tests/packdir_test: tests/net/packdir_test.c src/client/packdir.c src/client/packdir.h weemitt/src/port/u8file.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) $(SANITIZE) -o $@ tests/net/packdir_test.c src/client/packdir.c

build/tests/packdir_test.exe: tests/net/packdir_test.c src/client/packdir.c src/client/packdir.h weemitt/src/port/u8file.h
	@mkdir -p build/tests
	$(MINGW64) $(CFLAGS_TEST) -static -o $@ tests/net/packdir_test.c src/client/packdir.c

# Solo's save file read and written from outside the game (src/client/soloslots.c): the fuzz target.
build/tests/soloslots_fuzz: tests/fuzz/soloslots_fuzz.c src/client/soloslots.c src/client/soloslots.h
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/soloslots_fuzz.c src/client/soloslots.c

# The cheats' messages and events (src/client/cheats.c): the fuzz target. It needs no game.
build/tests/cheats_fuzz: tests/fuzz/cheats_fuzz.c src/client/cheats.c src/client/cheats.h
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/cheats_fuzz.c src/client/cheats.c

# The map scaler's messages, event and chat command (src/client/scale.c): the fuzz target. It needs no game.
build/tests/scale_fuzz: tests/fuzz/scale_fuzz.c src/client/scale.c src/client/scale.h
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/scale_fuzz.c src/client/scale.c

build/tests/forge_fuzz: tests/fuzz/forge_fuzz.c src/client/forge.c src/client/forge.h
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/forge_fuzz.c src/client/forge.c

# The sound reader against the sound table, without the game (tests/net/sound_test.c).
build/tests/sound_test: tests/net/sound_test.c src/client/sound.c src/client/sound.h weemitt/src/port/soundtable.c \
                        weemitt/src/port/soundtable.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) -std=gnu99 $(SANITIZE) -o $@ tests/net/sound_test.c src/client/sound.c \
	    weemitt/src/port/soundtable.c -lm

NET_SRC := src/net/udp.c
# The session, its sealed messages, and the cryptography library they use (third_party/monocypher).
SEAL_SRC := src/session/seal.c third_party/monocypher/monocypher.c
SESSION_SRC := src/session/session.c $(SEAL_SRC)
# The session sizes the custom options by their table.
SESSION_HDRS := src/session/session.h weemitt/src/game/g64customdef.h
SEAL_DEPS := src/session/seal.h third_party/monocypher/monocypher.h
build/tests/seal_test: tests/net/seal_test.c $(SEAL_SRC) $(SEAL_DEPS)
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) -std=gnu99 $(SANITIZE) -o $@ tests/net/seal_test.c $(SEAL_SRC)

build/tests/seal_test.exe: tests/net/seal_test.c $(SEAL_SRC) $(SEAL_DEPS)
	@mkdir -p build/tests
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -o $@ tests/net/seal_test.c $(SEAL_SRC) -lbcrypt

# The level pack reader (src/client/pack.h), with the hash it takes from the cryptography library.
PACK_SRC := src/client/pack.c src/client/packzip.c src/client/packrom.c src/client/levcheck.c $(MODELS_SRC) $(BANKRANGES_SRC) third_party/monocypher/monocypher.c
PACK_DEPS := src/client/pack.h src/client/packzip.h src/client/packrom.h src/client/levcheck.h $(MODELS_DEPS) third_party/monocypher/monocypher.h
build/tests/nonstop_fuzz: tests/fuzz/nonstop_fuzz.c src/client/nonstop.c $(PACK_SRC) src/client/nonstop.h $(PACK_DEPS)
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/nonstop_fuzz.c src/client/nonstop.c $(PACK_SRC) -lm

build/tests/pack_test: tests/net/pack_test.c $(PACK_SRC) $(PACK_DEPS)
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) -std=gnu99 $(SANITIZE) -o $@ tests/net/pack_test.c $(PACK_SRC) -lm

build/tests/pack_test.exe: tests/net/pack_test.c $(PACK_SRC) $(PACK_DEPS)
	@mkdir -p build/tests
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -o $@ tests/net/pack_test.c $(PACK_SRC) -lm

# A pack with models from a host to a joiner through the session (tests/net/packsend_test.c). The pack reader's
# list holds monocypher already, so the session's part is listed without it.
PACKSEND_SRC := tests/net/packsend_test.c $(PACK_SRC) src/session/session.c src/session/seal.c $(NET_SRC)
PACKSEND_DEPS := $(PACK_DEPS) $(SESSION_HDRS) $(SEAL_DEPS) src/net/udp.h tests/net/bankbuild.h
build/tests/packsend_test: $(PACKSEND_SRC) $(PACKSEND_DEPS)
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) -std=gnu99 $(SANITIZE) -o $@ $(PACKSEND_SRC) -lm

build/tests/packsend_test.exe: $(PACKSEND_SRC) $(PACKSEND_DEPS)
	@mkdir -p build/tests
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -o $@ $(PACKSEND_SRC) -lm -lws2_32 -lbcrypt

# The scripts' sandbox without the game: Lua, the game's script file, and a test that stands in for the game. Lua's
# files are built with its options header, as in the game, and without -Werror. -fwrapv is one of the game's flags:
# Lua's reader of hexadecimal numbers lets a very long exponent overflow, and every build must wrap it the same way.
LUA_DIR := weemitt/third_party/lua
LUA_TEST_SRC := weemitt/src/port/g64lua.c $(wildcard $(LUA_DIR)/*.c)
LUA_TEST_DEPS := weemitt/src/port/g64lua_conf.h $(wildcard $(LUA_DIR)/*.h)
LUA_TEST_FLAGS := -std=gnu99 -O2 -Wall -fwrapv -ffp-contract=off -include weemitt/src/port/g64lua_conf.h

build/tests/lua_test: tests/net/lua_test.c $(LUA_TEST_SRC) $(LUA_TEST_DEPS)
	@mkdir -p build/tests
	$(CC) $(LUA_TEST_FLAGS) -g $(SANITIZE) -o $@ tests/net/lua_test.c $(LUA_TEST_SRC) -lm

build/tests/lua_test.exe: tests/net/lua_test.c $(LUA_TEST_SRC) $(LUA_TEST_DEPS)
	@mkdir -p build/tests
	$(MINGW64) $(LUA_TEST_FLAGS) -static -o $@ tests/net/lua_test.c $(LUA_TEST_SRC)

# The level file's structure check (src/client/levcheck.c): its test without the game, and its fuzz target.
build/tests/levcheck_test: tests/net/levcheck_test.c src/client/levcheck.c src/client/levcheck.h
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) -std=gnu99 $(SANITIZE) -o $@ tests/net/levcheck_test.c src/client/levcheck.c

build/tests/levcheck_test.exe: tests/net/levcheck_test.c src/client/levcheck.c src/client/levcheck.h
	@mkdir -p build/tests
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -o $@ tests/net/levcheck_test.c src/client/levcheck.c

build/tests/levcheck_fuzz: tests/fuzz/levcheck_fuzz.c src/client/levcheck.c src/client/levcheck.h
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/levcheck_fuzz.c src/client/levcheck.c

# The check of a pack's models.bin (src/client/bankcheck.c): its test without the game, and its fuzz target. Both
# run the shadow walk (tests/fuzz/bankwalk.c), a copy of the game's bank loaders.
BANKCHECK_SRC := src/client/bankcheck.c src/client/rombanks.c src/client/fla2.c third_party/monocypher/monocypher.c \
    tests/fuzz/bankwalk.c
BANKCHECK_DEPS := src/client/bankcheck.h src/client/rombanks.h src/client/fla2.h third_party/monocypher/monocypher.h \
    tests/fuzz/bankwalk.h tests/net/bankbuild.h
build/tests/bankcheck_test: tests/net/bankcheck_test.c $(BANKCHECK_SRC) $(BANKCHECK_DEPS)
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) -std=gnu99 $(SANITIZE) -o $@ tests/net/bankcheck_test.c $(BANKCHECK_SRC) -lm

build/tests/bankcheck_test.exe: tests/net/bankcheck_test.c $(BANKCHECK_SRC) $(BANKCHECK_DEPS)
	@mkdir -p build/tests
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -o $@ tests/net/bankcheck_test.c $(BANKCHECK_SRC) -lm

build/tests/bankcheck_fuzz: tests/fuzz/bankcheck_fuzz.c $(BANKCHECK_SRC) $(BANKCHECK_DEPS)
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/bankcheck_fuzz.c $(BANKCHECK_SRC) -lm

# The tool that makes and checks level packs (tools/g64pack.c).
packtool: build/g64pack
packtool-windows: build/g64pack.exe

# The bounded FLA2 reader and the index of the ROM's banks: the fuzz target. It needs no game.
FLA2_SRC := src/client/fla2.c src/client/rombanks.c third_party/monocypher/monocypher.c
FLA2_DEPS := src/client/fla2.h src/client/rombanks.h third_party/monocypher/monocypher.h
build/tests/fla2_fuzz: tests/fuzz/fla2_fuzz.c $(FLA2_SRC) $(FLA2_DEPS)
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/fla2_fuzz.c $(FLA2_SRC)

# g64pack compiles a pack's script with Lua's parser, built as the game builds it (tools/g64pack_lua.c).
PACK_LUA_DEPS := tools/g64pack_lua.c $(LUA_TEST_DEPS) $(wildcard $(LUA_DIR)/*.c)
build/g64pack: tools/g64pack.c $(PACK_SRC) $(PACK_DEPS) src/client/levcheck.c src/client/levcheck.h $(PACK_LUA_DEPS)
	@mkdir -p build
	$(CC) $(LUA_TEST_FLAGS) -c tools/g64pack_lua.c -o build/g64pack_lua.o
	$(CC) -std=gnu99 -O2 -Wall -Wextra -Werror -o $@ tools/g64pack.c $(PACK_SRC) build/g64pack_lua.o -lm

build/g64pack.exe: tools/g64pack.c $(PACK_SRC) $(PACK_DEPS) src/client/levcheck.c src/client/levcheck.h $(PACK_LUA_DEPS)
	@mkdir -p build
	$(MINGW64) $(LUA_TEST_FLAGS) -c tools/g64pack_lua.c -o build/g64pack_lua-windows.o
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -o $@ tools/g64pack.c $(PACK_SRC) build/g64pack_lua-windows.o \
	    -lm

# The readers need zlib alone: the system's (zlib1g-dev), as the updater's do.
build/tests/swappack_fuzz: tests/fuzz/swappack_fuzz.c src/client/swappack.c src/client/swappack.h
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/swappack_fuzz.c src/client/swappack.c -lz

build/tests/soundswap_fuzz: tests/fuzz/soundswap_fuzz.c src/client/soundswap.c src/client/soundswap.h
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/soundswap_fuzz.c src/client/soundswap.c -lm

build/tests/modelswap_fuzz: tests/fuzz/modelswap_fuzz.c src/client/modelswap.c src/client/modelswap.h
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/modelswap_fuzz.c src/client/modelswap.c -lm

build/tests/packzip_fuzz: tests/fuzz/packzip_fuzz.c src/client/packzip.c src/client/packzip.h
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/packzip_fuzz.c src/client/packzip.c

build/tests/pack_fuzz: tests/fuzz/pack_fuzz.c $(PACK_SRC) $(PACK_DEPS)
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/pack_fuzz.c $(PACK_SRC) -lm

build/tests/lua_fuzz: tests/fuzz/lua_fuzz.c $(LUA_TEST_SRC) $(LUA_TEST_DEPS)
	@mkdir -p build/tests
	clang $(LUA_TEST_FLAGS) -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/lua_fuzz.c $(LUA_TEST_SRC)

# Every script call with arguments at the edges (tests/fuzz/lua_api_fuzz.c). It also checks the casts of floats to
# whole numbers.
build/tests/lua_api_fuzz: tests/fuzz/lua_api_fuzz.c tests/fuzz/lua_fuzz.c $(LUA_TEST_SRC) $(LUA_TEST_DEPS)
	@mkdir -p build/tests
	clang $(LUA_TEST_FLAGS) -O1 -g -fsanitize=fuzzer,address,undefined,float-cast-overflow -fno-sanitize-recover=all \
	    -o $@ tests/fuzz/lua_api_fuzz.c $(LUA_TEST_SRC)

build/tests/session_test: tests/net/session_test.c $(SESSION_SRC) $(SESSION_HDRS) $(SEAL_DEPS) $(NET_SRC) $(ROLLBACK_DEPS)
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) -std=gnu99 $(SANITIZE) -o $@ tests/net/session_test.c $(SESSION_SRC) $(NET_SRC) $(ROLLBACK_SRC)

build/tests/session_test.exe: tests/net/session_test.c $(SESSION_SRC) $(SESSION_HDRS) $(SEAL_DEPS) $(NET_SRC) $(ROLLBACK_DEPS)
	@mkdir -p build/tests
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -o $@ tests/net/session_test.c $(SESSION_SRC) $(NET_SRC) \
	    $(ROLLBACK_SRC) -lws2_32 -lbcrypt

build/tests/relay_test: tests/net/relay_test.c $(SESSION_SRC) $(SESSION_HDRS) $(SEAL_DEPS) $(NET_SRC) src/net/udp.h $(ROLLBACK_DEPS)
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) -std=gnu99 $(SANITIZE) -o $@ tests/net/relay_test.c $(SESSION_SRC) $(NET_SRC) $(ROLLBACK_SRC)

build/tests/instances_fuzz: tests/fuzz/instances_fuzz.c src/client/imsg.c src/client/imsg.h src/client/cheats.h src/client/scale.h $(ROLLBACK_SRC)
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/instances_fuzz.c src/client/imsg.c \
	    $(ROLLBACK_SRC)

build/tests/relay_fuzz: tests/fuzz/relay_fuzz.c $(NET_SRC) src/net/udp.h
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/relay_fuzz.c $(NET_SRC)

# The session over the lobby's relay: starts build/lobby on spare ports, runs tests/net/relay_test against it.
test-relay: server build/tests/relay_test
	PORT=18099 LOBBY_RELAY_PORT=27165 build/lobby > build/tests/lobby.log 2>&1 & pid=$$!; sleep 1; \
	    build/tests/relay_test 127.0.0.1:27165 > build/tests/relay_test.out; status=$$?; kill $$pid; \
	    cat build/tests/relay_test.out | tail -1; exit $$status

build/tests/session_fuzz: tests/fuzz/session_fuzz.c $(SESSION_SRC) $(SESSION_HDRS) $(SEAL_DEPS) $(NET_SRC)
	@mkdir -p build/tests
	clang -std=gnu99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/session_fuzz.c $(SESSION_SRC) $(NET_SRC)

build/tests/udp_test: tests/net/udp_test.c $(NET_SRC) src/net/udp.h $(ROLLBACK_DEPS)
	@mkdir -p build/tests
	$(CC) $(CFLAGS_TEST) -std=gnu99 $(SANITIZE) -o $@ tests/net/udp_test.c $(NET_SRC) $(ROLLBACK_SRC)

build/tests/udp_test.exe: tests/net/udp_test.c $(NET_SRC) src/net/udp.h $(ROLLBACK_DEPS)
	@mkdir -p build/tests
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -o $@ tests/net/udp_test.c $(NET_SRC) $(ROLLBACK_SRC) -lws2_32

build/tests/loopback.exe: tests/net/loopback.c $(ROLLBACK_DEPS)
	@mkdir -p build/tests
	$(MINGW64) -std=c99 -O2 -Wall -Wextra -Werror -static -o $@ tests/net/loopback.c $(ROLLBACK_SRC)

build/tests/rollback_fuzz: tests/fuzz/rollback_fuzz.c $(ROLLBACK_DEPS)
	@mkdir -p build/tests
	clang -std=c99 -O1 -g -fsanitize=fuzzer,address,undefined -o $@ tests/fuzz/rollback_fuzz.c $(ROLLBACK_SRC)

# The loopback tests (2 to 16 clients over simulated networks), the UDP and session tests (real sockets on this
# machine), and the tests of the sealed messages, the sound reader, the pack reader, the pack tool, a pack sent from a
# host to a joiner, the level file check, the bank check and the scripts' sandbox.
test-c: build/tests/loopback build/tests/udp_test build/tests/session_test build/tests/sound_test build/tests/seal_test \
        build/tests/pack_test build/tests/lua_test build/g64pack build/tests/levcheck_test build/tests/bankcheck_test \
        build/tests/packsend_test build/tests/mouselook_test build/tests/stickgate_test build/tests/framepace_test build/tests/freecam_test \
        build/tests/forge_test build/tests/editcam_test build/tests/forgelev_test build/tests/soloslots_test build/tests/practicefile_test build/tests/prmenu_test build/tests/packdir_test \
        build/tests/firstperson_test build/tests/vrview_test build/tests/packopts_test build/tests/crowdsound_test build/tests/slots_test \
        build/tests/interp_test build/tests/osk_test build/tests/pausemenu_test build/tests/podsound_test \
        build/tests/podwatch_test
	@mkdir -p build/tests/pack-linux
	build/tests/packopts_test packs/*/script.lua packs-extra/*/script.lua > build/tests/packopts_test.out \
	    || { cat build/tests/packopts_test.out; exit 1; }
	tail -1 build/tests/packopts_test.out
	cmp packs-extra/non-stop/script.lua packs-extra/non-stop-straight/script.lua
	build/tests/pack_test build/tests/pack-linux tests/fixtures/cube.models.bin > build/tests/pack_test.out || { cat build/tests/pack_test.out; exit 1; }
	tail -1 build/tests/pack_test.out
	build/tests/seal_test > build/tests/seal_test.out || { cat build/tests/seal_test.out; exit 1; }
	tail -1 build/tests/seal_test.out
	build/tests/lua_test > build/tests/lua_test.out || { cat build/tests/lua_test.out; exit 1; }
	tail -1 build/tests/lua_test.out
	build/tests/levcheck_test > build/tests/levcheck_test.out || { cat build/tests/levcheck_test.out; exit 1; }
	tail -1 build/tests/levcheck_test.out
	build/tests/bankcheck_test tests/fixtures/cube.models.bin > build/tests/bankcheck_test.out \
	    || { cat build/tests/bankcheck_test.out; exit 1; }
	tail -1 build/tests/bankcheck_test.out
	sh tests/net/packtool_test.sh build/tests/packtool-linux build/g64pack > build/tests/packtool.out \
	    || { cat build/tests/packtool.out; exit 1; }
	tail -1 build/tests/packtool.out
	build/tests/sound_test > build/tests/sound_test.out || { cat build/tests/sound_test.out; exit 1; }
	tail -1 build/tests/sound_test.out
	build/tests/soloslots_test > build/tests/soloslots_test.out || { cat build/tests/soloslots_test.out; exit 1; }
	tail -1 build/tests/soloslots_test.out
	build/tests/practicefile_test > build/tests/practicefile_test.out || { cat build/tests/practicefile_test.out; exit 1; }
	tail -1 build/tests/practicefile_test.out
	build/tests/prmenu_test > build/tests/prmenu_test.out || { cat build/tests/prmenu_test.out; exit 1; }
	tail -1 build/tests/prmenu_test.out
	rm -rf build/tests/packdir-linux
	build/tests/packdir_test build/tests/packdir-linux > build/tests/packdir_test.out || { cat build/tests/packdir_test.out; exit 1; }
	tail -1 build/tests/packdir_test.out
	build/tests/loopback > build/tests/loopback.out || { cat build/tests/loopback.out; exit 1; }
	tail -2 build/tests/loopback.out
	build/tests/udp_test > build/tests/udp_test.out || { cat build/tests/udp_test.out; exit 1; }
	tail -1 build/tests/udp_test.out
	build/tests/session_test > build/tests/session_test.out || { cat build/tests/session_test.out; exit 1; }
	tail -1 build/tests/session_test.out
	build/tests/packsend_test tests/fixtures/cube.models.bin tests/fixtures/glovebox-pack.zip > build/tests/packsend_test.out \
	    || { cat build/tests/packsend_test.out; exit 1; }
	tail -1 build/tests/packsend_test.out
	build/tests/mouselook_test > build/tests/mouselook_test.out || { cat build/tests/mouselook_test.out; exit 1; }
	tail -1 build/tests/mouselook_test.out
	build/tests/stickgate_test > build/tests/stickgate_test.out || { cat build/tests/stickgate_test.out; exit 1; }
	tail -1 build/tests/stickgate_test.out
	build/tests/framepace_test > build/tests/framepace_test.out || { cat build/tests/framepace_test.out; exit 1; }
	tail -1 build/tests/framepace_test.out
	build/tests/freecam_test > build/tests/freecam_test.out || { cat build/tests/freecam_test.out; exit 1; }
	tail -1 build/tests/freecam_test.out
	build/tests/osk_test > build/tests/osk_test.out || { cat build/tests/osk_test.out; exit 1; }
	tail -1 build/tests/osk_test.out
	build/tests/pausemenu_test > build/tests/pausemenu_test.out || { cat build/tests/pausemenu_test.out; exit 1; }
	tail -1 build/tests/pausemenu_test.out
	build/tests/crowdsound_test > build/tests/crowdsound_test.out || { cat build/tests/crowdsound_test.out; exit 1; }
	tail -1 build/tests/crowdsound_test.out
	build/tests/slots_test > build/tests/slots_test.out || { cat build/tests/slots_test.out; exit 1; }
	tail -1 build/tests/slots_test.out
	build/tests/podsound_test > build/tests/podsound_test.out || { cat build/tests/podsound_test.out; exit 1; }
	tail -1 build/tests/podsound_test.out
	build/tests/podwatch_test > build/tests/podwatch_test.out || { cat build/tests/podwatch_test.out; exit 1; }
	tail -1 build/tests/podwatch_test.out
	build/tests/firstperson_test > build/tests/firstperson_test.out || { cat build/tests/firstperson_test.out; exit 1; }
	tail -1 build/tests/firstperson_test.out
	build/tests/vrview_test > build/tests/vrview_test.out || { cat build/tests/vrview_test.out; exit 1; }
	tail -1 build/tests/vrview_test.out
	build/tests/interp_test > build/tests/interp_test.out || { cat build/tests/interp_test.out; exit 1; }
	tail -1 build/tests/interp_test.out
	build/tests/forge_test > build/tests/forge_test.out || { cat build/tests/forge_test.out; exit 1; }
	tail -1 build/tests/forge_test.out
	build/tests/editcam_test > build/tests/editcam_test.out || { cat build/tests/editcam_test.out; exit 1; }
	tail -1 build/tests/editcam_test.out
	build/tests/forgelev_test > build/tests/forgelev_test.out || { cat build/tests/forgelev_test.out; exit 1; }
	tail -1 build/tests/forgelev_test.out

# The same tests, except the sound reader's, as a Windows program under Wine. Its offline hash must equal the Linux
# program's.
test-windows: build/tests/loopback.exe build/tests/udp_test.exe build/tests/session_test.exe \
              build/tests/seal_test.exe build/tests/pack_test.exe build/tests/lua_test.exe build/g64pack.exe \
              build/tests/levcheck_test.exe build/tests/bankcheck_test.exe build/tests/packsend_test.exe \
              build/tests/mouselook_test.exe build/tests/stickgate_test.exe build/tests/freecam_test.exe \
              build/tests/forge_test.exe \
              build/tests/editcam_test.exe build/tests/forgelev_test.exe build/tests/soloslots_test.exe build/tests/practicefile_test.exe build/tests/prmenu_test.exe build/tests/packdir_test.exe \
              build/tests/firstperson_test.exe build/tests/vrview_test.exe build/tests/packopts_test.exe \
              build/tests/interp_test.exe build/tests/osk_test.exe build/tests/pausemenu_test.exe \
              build/tests/crowdsound_test.exe build/tests/podsound_test.exe build/tests/slots_test.exe test-c
	@mkdir -p build/tests/pack-windows
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/mouselook_test.exe | tr -d '\r' \
	    > build/tests/mouselook_test-windows.out
	tail -1 build/tests/mouselook_test-windows.out
	cmp build/tests/mouselook_test.out build/tests/mouselook_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/stickgate_test.exe | tr -d '\r' \
	    > build/tests/stickgate_test-windows.out
	tail -1 build/tests/stickgate_test-windows.out
	cmp build/tests/stickgate_test.out build/tests/stickgate_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/freecam_test.exe | tr -d '\r' \
	    > build/tests/freecam_test-windows.out
	tail -1 build/tests/freecam_test-windows.out
	cmp build/tests/freecam_test.out build/tests/freecam_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/osk_test.exe | tr -d '\r' \
	    > build/tests/osk_test-windows.out
	tail -1 build/tests/osk_test-windows.out
	cmp build/tests/osk_test.out build/tests/osk_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/pausemenu_test.exe | tr -d '\r' \
	    > build/tests/pausemenu_test-windows.out
	tail -1 build/tests/pausemenu_test-windows.out
	cmp build/tests/pausemenu_test.out build/tests/pausemenu_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/crowdsound_test.exe | tr -d '\r' \
	    > build/tests/crowdsound_test-windows.out
	tail -1 build/tests/crowdsound_test-windows.out
	cmp build/tests/crowdsound_test.out build/tests/crowdsound_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/slots_test.exe | tr -d '\r' \
	    > build/tests/slots_test-windows.out
	tail -1 build/tests/slots_test-windows.out
	cmp build/tests/slots_test.out build/tests/slots_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/podsound_test.exe | tr -d '\r' \
	    > build/tests/podsound_test-windows.out
	tail -1 build/tests/podsound_test-windows.out
	cmp build/tests/podsound_test.out build/tests/podsound_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/firstperson_test.exe | tr -d '\r' \
	    > build/tests/firstperson_test-windows.out
	tail -1 build/tests/firstperson_test-windows.out
	cmp build/tests/firstperson_test.out build/tests/firstperson_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/vrview_test.exe | tr -d '\r' \
	    > build/tests/vrview_test-windows.out
	tail -1 build/tests/vrview_test-windows.out
	cmp build/tests/vrview_test.out build/tests/vrview_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/interp_test.exe | tr -d '\r' \
	    > build/tests/interp_test-windows.out
	tail -1 build/tests/interp_test-windows.out
	cmp build/tests/interp_test.out build/tests/interp_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/forge_test.exe | tr -d '\r' \
	    > build/tests/forge_test-windows.out
	tail -1 build/tests/forge_test-windows.out
	cmp build/tests/forge_test.out build/tests/forge_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/editcam_test.exe | tr -d '\r' \
	    > build/tests/editcam_test-windows.out
	tail -1 build/tests/editcam_test-windows.out
	cmp build/tests/editcam_test.out build/tests/editcam_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/soloslots_test.exe | tr -d '\r' \
	    > build/tests/soloslots_test-windows.out
	tail -1 build/tests/soloslots_test-windows.out
	cmp build/tests/soloslots_test.out build/tests/soloslots_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/practicefile_test.exe | tr -d '\r' \
	    > build/tests/practicefile_test-windows.out
	tail -1 build/tests/practicefile_test-windows.out
	cmp build/tests/practicefile_test.out build/tests/practicefile_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/prmenu_test.exe | tr -d '\r' \
	    > build/tests/prmenu_test-windows.out
	tail -1 build/tests/prmenu_test-windows.out
	cmp build/tests/prmenu_test.out build/tests/prmenu_test-windows.out
	rm -rf build/tests/packdir-windows
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/packdir_test.exe build/tests/packdir-windows | tr -d '\r' \
	    > build/tests/packdir_test-windows.out
	tail -1 build/tests/packdir_test-windows.out
	cmp build/tests/packdir_test.out build/tests/packdir_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/packopts_test.exe packs/*/script.lua \
	    packs-extra/*/script.lua | tr -d '\r' > build/tests/packopts_test-windows.out
	tail -1 build/tests/packopts_test-windows.out
	cmp build/tests/packopts_test.out build/tests/packopts_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/packsend_test.exe tests/fixtures/cube.models.bin tests/fixtures/glovebox-pack.zip \
	    | tr -d '\r' > build/tests/packsend_test-windows.out
	tail -1 build/tests/packsend_test-windows.out
	cmp build/tests/packsend_test.out build/tests/packsend_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/pack_test.exe build/tests/pack-windows tests/fixtures/cube.models.bin | tr -d '\r' \
	    > build/tests/pack_test-windows.out
	tail -1 build/tests/pack_test-windows.out
	cmp build/tests/pack_test.out build/tests/pack_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/seal_test.exe | tr -d '\r' \
	    > build/tests/seal_test-windows.out
	tail -1 build/tests/seal_test-windows.out
	cmp build/tests/seal_test.out build/tests/seal_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/lua_test.exe | tr -d '\r' \
	    > build/tests/lua_test-windows.out
	tail -1 build/tests/lua_test-windows.out
	cmp build/tests/lua_test.out build/tests/lua_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/levcheck_test.exe | tr -d '\r' \
	    > build/tests/levcheck_test-windows.out
	tail -1 build/tests/levcheck_test-windows.out
	cmp build/tests/levcheck_test.out build/tests/levcheck_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/bankcheck_test.exe tests/fixtures/cube.models.bin \
	    | tr -d '\r' > build/tests/bankcheck_test-windows.out
	tail -1 build/tests/bankcheck_test-windows.out
	cmp build/tests/bankcheck_test.out build/tests/bankcheck_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) sh tests/net/packtool_test.sh build/tests/packtool-windows \
	    $(WINE64) build/g64pack.exe > build/tests/packtool-windows.out || { cat build/tests/packtool-windows.out; exit 1; }
	tail -1 build/tests/packtool-windows.out
	cmp build/tests/packtool.out build/tests/packtool-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/session_test.exe | tr -d '\r' \
	    > build/tests/session_test-windows.out
	tail -1 build/tests/session_test-windows.out
	grep -q '^ok: 0 failures' build/tests/session_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/udp_test.exe | tr -d '\r' > build/tests/udp_test-windows.out
	tail -1 build/tests/udp_test-windows.out
	grep -q '^ok: 0 failures' build/tests/udp_test-windows.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/loopback.exe | tr -d '\r' > build/tests/loopback-windows.out
	tail -2 build/tests/loopback-windows.out
	grep -q '^ok: 0 failures' build/tests/loopback-windows.out
	grep 'offline run' build/tests/loopback.out > build/tests/hash-linux.txt
	grep 'offline run' build/tests/loopback-windows.out > build/tests/hash-windows.txt
	cmp build/tests/hash-linux.txt build/tests/hash-windows.txt

# The updater (src/update, docs/updates.md): its parts without a network, on Linux and under Wine, with archives made
# as the release workflow makes them and hostile ones (tests/net/update_archives.py); the whole path from the check to
# the restart against a local test server (tests/net/update_live.py); and the bar on the start screen
# (tests/rom/update_window.py). It uses the Archipelago client's libraries, mbedTLS and zlib.
UPDATE_CORE := src/update/upver.c src/update/uphttp.c src/update/uparchive.c src/update/upfiles.c \
    src/archipelago/apjson.c third_party/monocypher/monocypher.c
UPDATE_SRC := $(UPDATE_CORE) src/update/upnet.c src/update/update.c src/archipelago/apnet.c src/archipelago/apws.c
UPDATE_DEPS := $(wildcard src/update/*.h) src/archipelago/apjson.h src/archipelago/apnet.h weemitt/src/port/u8file.h
.PHONY: update-unit update-unit-windows update-live updatewindow fuzz-update-json fuzz-update-sums fuzz-update-http \
    fuzz-update-zip fuzz-update-targz
build/g64sign: tools/g64sign.c third_party/monocypher/monocypher.c src/update/upkey.h
	@mkdir -p build
	$(CC) -std=gnu99 -O2 -Wall -Wextra -Werror -o $@ tools/g64sign.c third_party/monocypher/monocypher.c
build/tests/update_test: tests/net/update_test.c $(UPDATE_CORE) $(UPDATE_DEPS) | ap-deps
	@mkdir -p build/tests
	$(CC) -std=gnu99 -O2 -g -Wall -Wextra -Werror $(SANITIZE) -I $(AP_LINUX)/include -o $@ tests/net/update_test.c \
	    $(UPDATE_CORE) -L $(AP_LINUX)/lib -lz
build/tests/update_test.exe: tests/net/update_test.c $(UPDATE_CORE) $(UPDATE_DEPS) | ap-deps-windows
	@mkdir -p build/tests
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -I $(AP_MINGW)/include -o $@ tests/net/update_test.c \
	    $(UPDATE_CORE) -L $(AP_MINGW)/lib -lz
build/tests/update_live: tests/net/update_live.c $(UPDATE_SRC) $(UPDATE_DEPS) | ap-deps
	@mkdir -p build/tests
	$(CC) -std=gnu99 -O2 -g -Wall -Wextra -Werror -I $(AP_LINUX)/include -o $@ tests/net/update_live.c $(UPDATE_SRC) \
	    -L $(AP_LINUX)/lib $(AP_LIBS) -lpthread
build/tests/update_live.exe: tests/net/update_live.c $(UPDATE_SRC) $(UPDATE_DEPS) | ap-deps-windows
	@mkdir -p build/tests
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -I $(AP_MINGW)/include -o $@ tests/net/update_live.c \
	    $(UPDATE_SRC) -L $(AP_MINGW)/lib $(AP_LIBS) -lws2_32 -lbcrypt -lcrypt32
update-unit: build/tests/update_test
	rm -rf build/tests/update-archives build/tests/update-linux && mkdir -p build/tests/update-linux
	python3 tests/net/update_archives.py build/tests/update-archives
	build/tests/update_test build/tests/update-archives build/tests/update-linux > build/tests/update_test.out \
	    || { cat build/tests/update_test.out; exit 1; }
	tail -1 build/tests/update_test.out
update-unit-windows: build/tests/update_test.exe update-unit
	rm -rf build/tests/update-windows && mkdir -p build/tests/update-windows
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/update_test.exe build/tests/update-archives \
	    build/tests/update-windows | tr -d '\r' > build/tests/update_test-windows.out
	tail -1 build/tests/update_test-windows.out
	grep -q ' 0 failed' build/tests/update_test-windows.out
test-c: update-unit
test-windows: update-unit-windows
# The whole path, on Linux and under Wine, over HTTP and HTTPS: check, download, verify, unpack, install and restart.
update-live: build/tests/update_live build/tests/update_live.exe build/g64sign
	python3 tests/net/update_live.py --exe build/tests/update_live --sign build/g64sign
	python3 tests/net/update_live.py --exe build/tests/update_live --sign build/g64sign --tls
	python3 tests/net/update_live.py --exe build/tests/update_live.exe --sign build/g64sign --wine "$(WINE64)" \
	    --wineprefix "$(WINEPREFIX64)"
	python3 tests/net/update_live.py --exe build/tests/update_live.exe --sign build/g64sign --wine "$(WINE64)" \
	    --wineprefix "$(WINEPREFIX64)" --tls
# The bar on the start screen's first page with a newer release, and none without one or with the setting off;
# Linux, under Xvfb (needs the ROM).
updatewindow: client build/g64sign
	python3 tests/rom/update_window.py --exe weemitt/build/studio64/weemitt-studio --sign build/g64sign
# The readers need zlib alone: the system's (zlib1g-dev), not the Archipelago libraries.
build/tests/update_fuzz_%: tests/fuzz/update_fuzz.c $(UPDATE_CORE) $(UPDATE_DEPS)
	@mkdir -p build/tests
	clang -g -O1 -fsanitize=fuzzer,address,undefined -DUPDATE_FUZZ=$(UPDATE_FUZZ_$*) -o $@ \
	    tests/fuzz/update_fuzz.c $(UPDATE_CORE) -lz
UPDATE_FUZZ_json := 1
UPDATE_FUZZ_sums := 2
UPDATE_FUZZ_http := 3
UPDATE_FUZZ_zip := 4
UPDATE_FUZZ_targz := 5
fuzz-update-json: build/tests/update_fuzz_json
	@mkdir -p build/fuzz-corpus-update-json
	printf '[{"tag_name":"v0.18.2","draft":false,"prerelease":true,"assets":[{"name":"a.zip","size":1}]}]' \
	    > build/fuzz-corpus-update-json/seed
	build/tests/update_fuzz_json -max_total_time=$(FUZZ_TIME) -max_len=4096 build/fuzz-corpus-update-json
fuzz-update-sums: build/tests/update_fuzz_sums
	@mkdir -p build/fuzz-corpus-update-sums
	{ printf 'version v0.18.2\n'; printf '%064d  glover-forge-windows.zip\n' 0; } > build/fuzz-corpus-update-sums/seed
	build/tests/update_fuzz_sums -max_total_time=$(FUZZ_TIME) -max_len=4096 build/fuzz-corpus-update-sums
fuzz-update-http: build/tests/update_fuzz_http
	@mkdir -p build/fuzz-corpus-update-http
	printf 'HTTP/1.1 302 Found\r\nLocation: https://x.example/a\r\nTransfer-Encoding: chunked\r\n\r\n4\r\nWiki\r\n0\r\n\r\n' \
	    > build/fuzz-corpus-update-http/seed
	build/tests/update_fuzz_http -max_total_time=$(FUZZ_TIME) -max_len=4096 build/fuzz-corpus-update-http
fuzz-update-zip: build/tests/update_fuzz_zip
	@mkdir -p build/fuzz-corpus-update-zip
	python3 tests/net/update_archives.py build/tests/update-fuzz-zip
	cp build/tests/update-fuzz-zip/*.zip build/fuzz-corpus-update-zip/
	build/tests/update_fuzz_zip -max_total_time=$(FUZZ_TIME) -max_len=8192 -rss_limit_mb=4096 build/fuzz-corpus-update-zip
fuzz-update-targz: build/tests/update_fuzz_targz
	@mkdir -p build/fuzz-corpus-update-targz
	python3 tests/net/update_archives.py build/tests/update-fuzz-targz
	cp build/tests/update-fuzz-targz/*.tar.gz build/fuzz-corpus-update-targz/
	build/tests/update_fuzz_targz -max_total_time=$(FUZZ_TIME) -max_len=8192 -rss_limit_mb=4096 build/fuzz-corpus-update-targz

# The message parsers under libFuzzer for FUZZ_TIME seconds each (needs clang). Each parser is its own target, and
# make -j runs several at once. CI uses -j4.
FUZZ_TARGETS := fuzz-approto fuzz-apws fuzz-apsave fuzz-bankcheck fuzz-cheats fuzz-fla2 fuzz-forge fuzz-forgelev fuzz-levcheck fuzz-lua fuzz-lua-api fuzz-pack fuzz-packzip fuzz-instances fuzz-relay fuzz-relay-go fuzz-rollback \
    fuzz-nonstop fuzz-scale fuzz-session fuzz-soloslots fuzz-packopts fuzz-practicefile fuzz-prsettings fuzz-podsave fuzz-podghost \
    fuzz-podpick fuzz-update-json fuzz-update-sums fuzz-update-http fuzz-update-zip fuzz-update-targz fuzz-swappack fuzz-soundswap fuzz-modelswap
fuzz: $(FUZZ_TARGETS)

# The corpus starts with the cube, Glovebox's real output (tests/fixtures/README.md). It holds no game data.
fuzz-bankcheck: build/tests/bankcheck_fuzz
	@mkdir -p build/fuzz-corpus-bankcheck
	cp tests/fixtures/cube.models.bin build/fuzz-corpus-bankcheck/cube
	build/tests/bankcheck_fuzz -max_total_time=$(FUZZ_TIME) -max_len=4000 build/fuzz-corpus-bankcheck
fuzz-cheats: build/tests/cheats_fuzz
	@mkdir -p build/fuzz-corpus-cheats
	build/tests/cheats_fuzz -max_total_time=$(FUZZ_TIME) -max_len=64 build/fuzz-corpus-cheats
fuzz-packopts: build/tests/packopts_fuzz
	@mkdir -p build/fuzz-corpus-packopts
	build/tests/packopts_fuzz -max_total_time=$(FUZZ_TIME) -max_len=512 -dict=tests/fuzz/packopts.dict build/fuzz-corpus-packopts
fuzz-scale: build/tests/scale_fuzz
	@mkdir -p build/fuzz-corpus-scale
	printf '/scale 2/1/2' > build/fuzz-corpus-scale/command
	build/tests/scale_fuzz -max_total_time=$(FUZZ_TIME) -max_len=64 build/fuzz-corpus-scale
fuzz-fla2: build/tests/fla2_fuzz
	@mkdir -p build/fuzz-corpus-fla2
	build/tests/fla2_fuzz -max_total_time=$(FUZZ_TIME) -max_len=4000 build/fuzz-corpus-fla2
fuzz-forge: build/tests/forge_fuzz
	@mkdir -p build/fuzz-corpus-forge
	build/tests/forge_fuzz -max_total_time=$(FUZZ_TIME) -max_len=600 build/fuzz-corpus-forge
# The corpus starts with the test's made-up level, without objects and with one moved garib. It holds no game data.
fuzz-forgelev: build/tests/forgelev_fuzz build/tests/forgelev_test
	@mkdir -p build/fuzz-corpus-forgelev
	build/tests/forgelev_test build/fuzz-corpus-forgelev/seed
	build/tests/forgelev_fuzz -max_total_time=$(FUZZ_TIME) -max_len=3000 build/fuzz-corpus-forgelev
# The corpus starts with the Forge test's made-up level as both the cave and the wayroom. It holds no game data.
fuzz-nonstop: build/tests/nonstop_fuzz build/tests/forgelev_test
	@mkdir -p build/fuzz-corpus-nonstop
	build/tests/forgelev_test build/fuzz-corpus-nonstop/level
	{ head -c 40 /dev/zero; tail -c +2 build/fuzz-corpus-nonstop/level-0; } > build/fuzz-corpus-nonstop/seed
	rm -f build/fuzz-corpus-nonstop/level-*
	build/tests/nonstop_fuzz -max_total_time=$(FUZZ_TIME) -max_len=4000 build/fuzz-corpus-nonstop
fuzz-levcheck: build/tests/levcheck_fuzz
	@mkdir -p build/fuzz-corpus-levcheck
	build/tests/levcheck_fuzz -max_total_time=$(FUZZ_TIME) -max_len=2000 build/fuzz-corpus-levcheck
fuzz-lua: build/tests/lua_fuzz
	@mkdir -p build/fuzz-corpus-lua
	build/tests/lua_fuzz -max_total_time=$(FUZZ_TIME) -max_len=2000 -timeout=20 -dict=tests/fuzz/lua.dict \
	    build/fuzz-corpus-lua
# The pack archive's corpus starts with an archive that make packtool's zip writes of the sample pack.
fuzz-packzip: build/tests/packzip_fuzz build/g64pack
	@mkdir -p build/fuzz-corpus-packzip
	build/g64pack zip packs/garib-island build/fuzz-corpus-packzip/garib-island.zip > /dev/null
	build/tests/packzip_fuzz -max_total_time=$(FUZZ_TIME) -max_len=65536 build/fuzz-corpus-packzip
fuzz-swappack: build/tests/swappack_fuzz
	@mkdir -p build/fuzz-corpus-swappack build/tests/swappng-seeds
	python3 tests/net/swappng.py build/tests/swappng-seeds
	for f in build/tests/swappng-seeds/*.png; do { printf '\000'; cat "$$f"; } > build/fuzz-corpus-swappack/$$(basename "$$f"); done
	printf '\001name=Shiny\nauthor=Ana\nversion=1\ndescription=A brighter glove.\n' > build/fuzz-corpus-swappack/info
	printf '\002on blue\noff red\non green\n' > build/fuzz-corpus-swappack/list
	printf '\0030123456789abcdef-glove.png' > build/fuzz-corpus-swappack/name
	build/tests/swappack_fuzz -max_total_time=$(FUZZ_TIME) -max_len=65536 -rss_limit_mb=4096 build/fuzz-corpus-swappack
fuzz-soundswap: build/tests/soundswap_fuzz
	@mkdir -p build/fuzz-corpus-soundswap
	python3 tests/net/soundwav.py build/fuzz-corpus-soundswap
	build/tests/soundswap_fuzz -max_total_time=$(FUZZ_TIME) -max_len=65536 build/fuzz-corpus-soundswap
fuzz-modelswap: build/tests/modelswap_fuzz
	@mkdir -p build/fuzz-corpus-modelswap
	printf 'v -1 -1 -1\nv 1 -1 -1\nv 1 1 -1\nv -1 1 -1\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nvn 0 0 -1\nf 1/1/1 2/2/1 3/3/1 4/4/1\n' \
	    > build/fuzz-corpus-modelswap/quad
	printf 'v 0 0 0\r\nv 2.5e1 0 0\r\nv 0 2 0\r\nf -3//1 -2 -1\r\n' > build/fuzz-corpus-modelswap/ends
	build/tests/modelswap_fuzz -max_total_time=$(FUZZ_TIME) -max_len=8192 build/fuzz-corpus-modelswap
fuzz-lua-api: build/tests/lua_api_fuzz
	@mkdir -p build/fuzz-corpus-lua-api
	build/tests/lua_api_fuzz -max_total_time=$(FUZZ_TIME) -max_len=512 -timeout=20 build/fuzz-corpus-lua-api
# The pack's corpus starts with a whole pack with the cube's models: the six bytes that cut the input (24, 11 and 0
# bytes), a manifest, a level file of 11 bytes, and the cube.
fuzz-pack: build/tests/pack_fuzz
	@mkdir -p build/fuzz-corpus-pack
	{ printf '\030\000\013\000\000\000format=1\nname=A\nlevel=1\n\000\000\000\013t.ln\000}\000'; \
	    cat tests/fixtures/cube.models.bin; } > build/fuzz-corpus-pack/cube
	build/tests/pack_fuzz -max_total_time=$(FUZZ_TIME) -max_len=4000 build/fuzz-corpus-pack
fuzz-instances: build/tests/instances_fuzz
	@mkdir -p build/fuzz-corpus-instances
	build/tests/instances_fuzz -max_total_time=$(FUZZ_TIME) -max_len=1200 build/fuzz-corpus-instances
fuzz-relay: build/tests/relay_fuzz
	@mkdir -p build/fuzz-corpus-relay
	build/tests/relay_fuzz -max_total_time=$(FUZZ_TIME) -max_len=1220 build/fuzz-corpus-relay
# Go's fuzzer uses one worker here, as each libFuzzer target does.
fuzz-relay-go:
	cd server && go test -run=^$$ -fuzz=FuzzRelayHandle -fuzztime=$(FUZZ_TIME)s -parallel=1 .
fuzz-rollback: build/tests/rollback_fuzz
	@mkdir -p build/fuzz-corpus
	build/tests/rollback_fuzz -max_total_time=$(FUZZ_TIME) -max_len=600 build/fuzz-corpus
fuzz-soloslots: build/tests/soloslots_fuzz
	@mkdir -p build/fuzz-corpus-soloslots
	build/tests/soloslots_fuzz -max_total_time=$(FUZZ_TIME) -max_len=600 build/fuzz-corpus-soloslots
fuzz-podsave: build/tests/podsave_fuzz
	@mkdir -p build/fuzz-corpus-podsave
	build/tests/podsave_fuzz -max_total_time=$(FUZZ_TIME) -max_len=2048 build/fuzz-corpus-podsave
fuzz-podghost: build/tests/podghost_fuzz
	@mkdir -p build/fuzz-corpus-podghost
	build/tests/podghost_fuzz -max_total_time=$(FUZZ_TIME) -max_len=4096 build/fuzz-corpus-podghost
fuzz-podpick: build/tests/podpick_fuzz
	@mkdir -p build/fuzz-corpus-podpick
	build/tests/podpick_fuzz -max_total_time=$(FUZZ_TIME) -max_len=64 build/fuzz-corpus-podpick
fuzz-prsettings: build/tests/prsettings_fuzz
	@mkdir -p build/fuzz-corpus-prsettings
	build/tests/prsettings_fuzz -max_total_time=$(FUZZ_TIME) -max_len=4096 build/fuzz-corpus-prsettings
fuzz-practicefile: build/tests/practicefile_fuzz
	@mkdir -p build/fuzz-corpus-practicefile
	build/tests/practicefile_fuzz -max_total_time=$(FUZZ_TIME) -max_len=4096 build/fuzz-corpus-practicefile
fuzz-session: build/tests/session_fuzz
	@mkdir -p build/fuzz-corpus-session
	build/tests/session_fuzz -max_total_time=$(FUZZ_TIME) -max_len=1201 build/fuzz-corpus-session

# Every test that needs no ROM.
test: test-c test-relay
	cd server && test -z "$$(gofmt -l .)" && go vet ./... && go test -race ./...

# The lobby server's container image.
image:
	docker build --build-arg VERSION=$(VERSION) -t g64coopdx-lobby server

# The Archipelago world's tests and a seed (needs Python 3.12 or 3.13, and git).
apworld:
	./archipelago/test.sh

# The Archipelago mode's game side with the ROM (tests/rom/ap.c), on Linux and under Wine; the two outputs must be
# equal (needs the ROM in GLOVER_ROM).
AP_ROM_SRC := tests/rom/ap.c src/client/flyover.c weemitt/src/port/statehash.c
ap-build: savestates
	@mkdir -p build/tests
	$(CC) -m64 -std=gnu99 -O2 -Wall -Wextra -Werror -no-pie -o build/tests/ap $(AP_ROM_SRC) $(ENGINE_LINUX) \
	    -lm -lrt -lpthread
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -Wl,--disable-dynamicbase -Wl,--disable-reloc-section \
	    -o build/tests/ap.exe $(AP_ROM_SRC) $(ENGINE_WINDOWS) -lm

ap: ap-build
	build/tests/ap "$$GLOVER_ROM" > build/tests/ap.out; status=$$?; cat build/tests/ap.out; test $$status = 0
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/ap.exe "$$GLOVER_ROM" | tr -d '\r' \
	    > build/tests/ap-windows.out
	cmp build/tests/ap.out build/tests/ap-windows.out

# An Archipelago run's wayroom portraits in the window (tests/rom/ap_window.py): with moved entrances the portraits
# play the levels behind their doors, the plaque is the game's without them, and the hash is the same; Linux, under
# Xvfb (needs the ROM in GLOVER_ROM).
.PHONY: apwindow
apwindow: client
	python3 tests/rom/ap_window.py --exe weemitt/build/studio64/weemitt-studio

# The Archipelago client (src/archipelago) and its libraries, mbedTLS and zlib, which tools/build_ap_deps.sh builds
# into weemitt/deps/ap-linux64 and weemitt/deps/ap-mingw64.
AP_SRC := src/archipelago/apjson.c src/archipelago/apws.c src/archipelago/approto.c src/archipelago/apsave.c \
    src/archipelago/apnet.c
AP_DEPS := $(wildcard src/archipelago/*.h)
AP_LINUX := weemitt/deps/ap-linux64
AP_MINGW := weemitt/deps/ap-mingw64
AP_LIBS := -lmbedtls -lmbedx509 -lmbedcrypto -lz
ap-deps:
	test -f $(AP_LINUX)/lib/libmbedtls.a || sh tools/build_ap_deps.sh linux64
ap-deps-windows:
	test -f $(AP_MINGW)/lib/libmbedtls.a || sh tools/build_ap_deps.sh mingw64

build/tests/ap_test: tests/net/ap_test.c $(AP_SRC) $(AP_DEPS) | ap-deps
	@mkdir -p build/tests
	$(CC) -std=gnu99 -O2 -Wall -Wextra -Werror -I $(AP_LINUX)/include -o $@ tests/net/ap_test.c $(AP_SRC) \
	    -L $(AP_LINUX)/lib $(AP_LIBS) -lpthread
build/tests/ap_test.exe: tests/net/ap_test.c $(AP_SRC) $(AP_DEPS) | ap-deps-windows
	@mkdir -p build/tests
	$(MINGW64) -std=gnu99 -O2 -Wall -Wextra -Werror -static -I $(AP_MINGW)/include -o $@ tests/net/ap_test.c \
	    $(AP_SRC) -L $(AP_MINGW)/lib $(AP_LIBS) -lws2_32 -lbcrypt -lcrypt32

# The Archipelago client's parts without a server, on Linux and under Wine; the two outputs must be equal.
ap-test: build/tests/ap_test build/tests/ap_test.exe
	build/tests/ap_test > build/tests/ap_test.out || { cat build/tests/ap_test.out; exit 1; }
	tail -1 build/tests/ap_test.out
	WINEDEBUG=-all WINEPREFIX=$(WINEPREFIX64) $(WINE64) build/tests/ap_test.exe | tr -d '\r' > build/tests/ap_test-windows.out
	cmp build/tests/ap_test.out build/tests/ap_test-windows.out

# The Archipelago client's parsers under libFuzzer: the protocol with its JSON reader, the WebSocket's frames and
# upgrade answer, and the save file.
build/tests/approto_fuzz: tests/fuzz/approto_fuzz.c $(AP_SRC) $(AP_DEPS) | ap-deps
	@mkdir -p build/tests
	clang -g -O1 -fsanitize=fuzzer,address,undefined -I $(AP_LINUX)/include -o $@ tests/fuzz/approto_fuzz.c \
	    $(AP_SRC) -L $(AP_LINUX)/lib $(AP_LIBS) -lpthread
build/tests/apws_fuzz: tests/fuzz/apws_fuzz.c $(AP_SRC) $(AP_DEPS) | ap-deps
	@mkdir -p build/tests
	clang -g -O1 -fsanitize=fuzzer,address,undefined -I $(AP_LINUX)/include -o $@ tests/fuzz/apws_fuzz.c \
	    $(AP_SRC) -L $(AP_LINUX)/lib $(AP_LIBS) -lpthread
build/tests/apsave_fuzz: tests/fuzz/apsave_fuzz.c $(AP_SRC) $(AP_DEPS) | ap-deps
	@mkdir -p build/tests
	clang -g -O1 -fsanitize=fuzzer,address,undefined -I $(AP_LINUX)/include -o $@ tests/fuzz/apsave_fuzz.c \
	    $(AP_SRC) -L $(AP_LINUX)/lib $(AP_LIBS) -lpthread
fuzz-approto: build/tests/approto_fuzz
	@mkdir -p build/fuzz-corpus-approto
	build/tests/approto_fuzz -max_total_time=$(FUZZ_TIME) -max_len=4096 build/fuzz-corpus-approto tests/fuzz/approto-seeds
fuzz-apws: build/tests/apws_fuzz
	@mkdir -p build/fuzz-corpus-apws
	build/tests/apws_fuzz -max_total_time=$(FUZZ_TIME) -max_len=4096 build/fuzz-corpus-apws
fuzz-apsave: build/tests/apsave_fuzz
	@mkdir -p build/fuzz-corpus-apsave
	build/tests/apsave_fuzz -max_total_time=$(FUZZ_TIME) -max_len=4096 build/fuzz-corpus-apsave

# The client against a local Archipelago server, plain and with TLS (tests/net/ap_live.sh; needs make apworld's
# Archipelago and openssl).
build/tests/ap_live: tests/net/ap_live.c $(AP_SRC) $(AP_DEPS) | ap-deps
	@mkdir -p build/tests
	$(CC) -std=gnu99 -O2 -Wall -Wextra -Werror -I $(AP_LINUX)/include -o $@ tests/net/ap_live.c $(AP_SRC) \
	    -L $(AP_LINUX)/lib $(AP_LIBS) -lpthread
ap-live: build/tests/ap_live
	sh tests/net/ap_live.sh
