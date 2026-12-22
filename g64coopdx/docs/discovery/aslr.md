# Loading the program at a random address (ASLR)

ASLR (address space layout randomization) loads a program at another address on each run. A hostile level file or
script that finds a way to write outside its memory then can't know where the program's code and data are. This
file says whether g64coopdx's releases can turn it on. It is the study that phase 2 of the modding plan asks for. It
comes from a read of the code on 22 December 2026. No ASLR build was made or played.

## Today

The releases load at one fixed address. The Linux program links with `-no-pie`, and the Windows program with
`--disable-dynamicbase`, `--disable-reloc-section` and the image base 0x140000000 (`weemitt/studio.mk`). The brute
forcer's builds do the same (`weemitt/bruteforce/Makefile`). Its comment gives the reason: a state saved in one
process loads in another only when both hold the program's code and data at the same addresses.

## What a state holds

A state is the game's memory (`port_ram`) and the game's globals. The build moves the globals into sections of their
own (`gstate_data`, `gstate_bss`), and a state saves them with the memory.

- **The game's pointers.** On the 64-bit builds, every pointer in the game's memory is a 32-bit word: an offset
  from `port_ram`'s start (`PORT_PTR_ENCODED`, `weemitt/src/port/ptr32.h`). `port_ptr_delta` is computed at the start
  from where `port_ram` is. These words don't depend on the load address.
- **The game's function pointers.** On the 64-bit builds they are handles: an index into `port_fn_table`. They don't
  depend on the load address either.
- **The scripts' memory.** Lua's state lives in a block in the game's memory (`weemitt/src/port/g64lua.c`). Lua's
  own structures hold native 64-bit pointers into that block. `luaState`, a global of `g64lua.c`, is a native
  pointer too, and it is in the state's globals.
- **Other globals.** The port's own files in the game's object (`weemitt/src/port/`, and the co-op files in
  `weemitt/src/game/g64*.c`) may hold native pointers in their globals. No one has listed them.

## What ASLR would change

- **Rollback** saves and loads states in one process. The addresses don't move during a run, so ASLR doesn't change
  it.
- **Practice's savestate files** (`g64_statefile_` in `src/client/practicefile.c`) carry a state from one run to a
  later one. The engine's header checks that the program is the same build. With ASLR, the native pointers in the
  scripts' memory and in the globals would point where the last run had them. A file loaded with a script running,
  or with any native pointer in the globals, would break.
- **The brute forcer** moves states between its worker processes. It is a tool for the developer, not part of a
  release, and can keep its fixed address.

## What it would take

1. List the native pointers in the state's globals, and keep them out of the state or store them as offsets.
2. Make practice's savestate files hold the address of `port_ram`, and refuse a file from a run with another
   address, or move the scripts' pointers on load. Lua has no way to move its own pointers, so refusing is simpler.
3. Link the Linux program as a position-independent executable (`-pie`) and the Windows program with
   `--dynamicbase` and its relocation table, then run `make crossbuild`, `make practice` and `make menu` on both.

Step 1 needs a read of every global in the game's object. ASLR is practical for the releases after these steps.
Until then, the checks before loading (`levcheck.c`, `bankcheck.c`, the scripts' sandbox) and the game's own guards
are the protection.
