# The level pack

A level pack is a folder with a custom level for a session. This file is the format, as g64coopdx reads it today
(`src/client/pack.h`), and what's still to come. [mods.md](mods.md) has the design around it.

## What works today

- A pack's level takes the place of one of the game's levels for the whole session. Entering that level loads the
  pack's level.
- The host gives the pack's folder to the online program (`--pack FOLDER`). A joiner who lacks the pack downloads
  it from the host, after the player says yes ("Packs that came from a host" below). A joiner may also have the
  folder already.
- The level places objects that its banks hold: the borrowed level's own banks, the pack's own models, and the
  retail banks that the pack names ([model-banks.md](model-banks.md)). The borrowed level is the game's level whose
  place the pack's level takes. A bank is one block of the ROM: a texture bank holds pictures, and an object bank
  holds objects. A retail bank is one of the ROM's own banks. A level file that names an object that none of these
  banks hold makes the level unplayable. `g64pack check DIR --rom ROM` checks for it. The online program checks on
  the host before its offer, on a joiner after a download, and when the game starts ([model-banks.md](model-banks.md),
  "The level's object ids").
- A pack with models travels as the other files do. The host checks its models on its own ROM before it offers
  the pack, and a joiner checks them again on theirs.

## The folder

| File | What it holds |
| --- | --- |
| `pack.txt` | the manifest |
| `level.lev` | the level, in the game's own format, as Glovebox writes it |
| `script.lua` | a script, as Lua source text. A pack may have none ([scripts.md](../scripts.md)) |
| `models.bin` | the pack's own models and the numbers of retail banks, the ROM's own banks. A pack may have none ([model-banks.md](model-banks.md)) |
| `about.txt` | what the menu shows of the pack. A pack may have none. Its lines of `group=`, `pick=`, `variant=`, `levels=` and `players=` are below. Its other lines are a few sentences that say what the pack is, joined with spaces; 239 bytes are read |

`about.txt` stays on the machine. The reader doesn't read it, it isn't part of the pack's id, and a host doesn't send it.
A downloaded pack has none.

Packs with the same `group=` are one bar on MODS, named by the group. The group's page has a bar named by `pick=`
(`MODE` without one), whose value steps through the group's packs, each shown by its `variant=` (its name without
one). The Hunter packs are one group:

    group=HUNTER
    pick=DIFFICULTY
    variant=3
    It hunts the nearest player. Its touch is deadly. Difficulty 3 of 6: a fair fight.

Two more lines change the menu only:

- `levels=start`: a pack of a script alone that plays only at its `start=` level. PLAY and LOAD PACK start it there at
  once, without the level list. The Basketball packs have it.
- `players=N`: the fewest players the mode needs. The panel shows `PLAYERS N+` when N is 2 or more. Tag, Hot Potato,
  Hide and Seek and Prop Hunt say 2.

A pack's options are in its script ([scripts.md](../scripts.md#options)).

A pack holds no game data. The level file names models and textures by their ids, and each player's own ROM
supplies them. The models in `models.bin` are the author's own. They must hold none of the ROM's ids or data.

### `pack.txt`

Lines of `key=value`. Each line ends with a line feed alone: a carriage return is refused. The pack's id is a hash of
the bytes of all the pack's files, this one too ("The pack's id" below). The same pack must not have two ids, and a
carriage return would give it a second one. Each key comes once, in any order. Nothing else is allowed:
no empty line, no comment, no other key.

| Key | Value |
| --- | --- |
| `format` | `1` |
| `name` | 1 to 32 printable ASCII characters |
| `level` | the level whose place the pack's level takes: 0 to 47 (weemitt's `enum Level`), with no leading zero. Left out in a pack of a script alone (below) |
| `start` | in a pack of a script alone only, and may be left out: the level it starts in, numbered as `level` is |
| `bosses` | `off`, and may be left out: the boss arenas play without their bosses ("Boss arenas without their bosses" below). Any other value is refused |

| `author` | who made the pack: 1 to 32 printable ASCII characters. May be left out |
| `version` | the pack's own version: 1 to 16 of the digits, the letters, `.`, `+` and `-`. May be left out |
| `description` | what the pack is: 1 to 120 printable ASCII characters. May be left out |
| `type` | `shared` (the default) or `local`. A host never sends a pack of `type=local`, and a joiner refuses one. Phase 4 of the modding plan uses it for packs that change only one player's own game |
| `api` | the version of the scripts' calls that the pack was made for: `2` today (`1` is v0.19.0's calls). A game refuses a pack with a higher number than its own. [The script reference](../script-reference.md) lists each version's calls. May be left out |

A game before these keys refuses a `pack.txt` that has one, as it refuses any key it doesn't know.

`g64pack make` writes them with `--author`, `--version`, `--description`, `--type` and `--api`, and Glovebox's pack
export has a box for each. Both write the lines in the table's order, after `level`, and only the ones asked for.
A pack made without them has the bytes and the id it had before the keys came.

The file is 1,024 bytes at most.

    format=1
    name=My first level
    level=10

### A pack of a script alone

A pack whose `pack.txt` has no `level` line is a script alone. It has `script.lua`, and no `level.lev` or
`models.bin`. Its script plays in the game's own levels: it makes a game mode, such as `packs/flood` and
`packs/clones`. The reader refuses such a pack with a `level.lev`, with a `models.bin`, or without a script. A
pack that names a level must have its `level.lev`. In the code its level is -1 and its `lev` is NULL. The host's
offer has a level file of size 0 (protocol 22). `g64pack make DIR --name NAME --script FILE` makes one.

Such a pack may have a `start` line. When the host chooses the pack, the **LEVEL** bar moves to that level. The host
can still change it. **PLAY** and **LOAD PACK** open a page of the game's levels first, with that level chosen (or
else the level of HOST GAME's **LEVEL** bar), and start in the level the player picks. A pack that names a level is
refused with a `start` line.

    format=1
    name=Flood
    start=10

The manifest is a list of keys and not JSON. A list of keys needs a parser of some twenty lines, which is easier to
make safe for bytes from the network.

### Boss arenas without their bosses

A pack with `bosses=off` plays the boss arenas without their bosses and their opening scenes. The extra game modes
where a playthrough doesn't matter have it: Hide and Seek, Prop Hunt, Tag, Hot Potato, Garib Race, Shrinking World
and Basketball. Ordinary levels keep their scenes.

Every machine makes the arenas from its own ROM at the session's start, as it makes the level editor's canvas. No
machine sends them. `g64_boss_free_make` (`src/client/bossfree.h`) makes them, and the client puts them after the
pack's parts in its ROM buffer, each from an offset that is a multiple of 8. The game loads each in place of the
arena's own file (`G64SetBossFree` in `weemitt/src/game/g64players.c`, `LoadLandscapeFile`). A pack's own level wins
over an arena.

- The arenas: Atlantis (13), Carnival (18), Pirates (23), Prehistoric (28) and Fortress (33). `g64_boss_strip`
  (`src/client/canvas.h`) leaves out every enemy, every cameo, and every puzzle that names an enemy or starts a cameo.
  The other puzzles stay: the camera's settings, and Prehistoric's platform that a glove sets off.
- Space boss 1 (38) is the canvas (`g64_canvas_strip`).
- The control room (39) and the last space boss (40) keep their own files. The control room is a scene that plays
  for one player. In the last boss's level the game holds every glove in place.
- In an arena without its boss the game skips its code for the boss and the boss's health bar (`G64BossFree`). The
  Pirates arena keeps its wall, and the Carnival arena its turntable and its camera.
- In Atlantis's arena a puzzle on the boss's death moves the exit in. Without the boss, that exit never comes. Players
  leave an arena with the level select or the cheats.

### `level.lev`

The game's level file: a length (4 bytes, big-endian), the name of the level's landscape file, then the level's
commands. The length is the file's whole size, and the reader checks it. The file is 1 MB at most. The game's largest
level file is about 15 KB.

### Making a pack

`g64pack` (`tools/g64pack.c`, `make packtool`, and in each release) writes a pack's files and reads the pack back
with the game's own reader. [playing-online.md](../playing-online.md#making-a-pack) has the steps and the command
lines. `--script FILE` adds a script, and `--models FILE` adds a `models.bin`. The tool refuses
to write into a folder that already holds a `script.lua` or a `models.bin` it wasn't given. The level file comes
from Glovebox: the `.lev` file its `.lev` button saves, or one level of a ROM it built. For a ROM, the tool finds
the level files through the two code pointers of the game's loader, which Glovebox changes when it moves the files
(`g64_pack_level_from_rom` in `src/client/pack.c`). For the same level, the tool's pack has the same bytes and the
same id as a pack made by Glovebox's own pack export (its `Export level pack` button).

`g64pack` also prints whether the level file's structure is as the game reads it
([level-file-safety.md](level-file-safety.md), "What is checked today"). For `models.bin` it prints the banks'
sizes, the counts of textures and objects, and the retail bank numbers. `g64pack check DIR --rom ROM` also runs the
rules that need the player's ROM: the level file is not one of the ROM's, the models hold none of the ROM's ids,
textures or vertices, and every object the level names is in a bank the level will have
([model-banks.md](model-banks.md), "The level's object ids"). The online program runs the same rules on the host
before its offer, on a joiner after a download, and again when the game starts. The tool doesn't link the game.
It finds the ROM's banks with a table of the game's bank switch (`src/client/bankranges.h`, written by
`tools/gen_bankranges.py`; `make rombanks` compares it with the game's own), and each level's banks with a table of
their numbers (`make levcheck` compares it with the game's). The bank switch is the game's code that gives each
bank's range in the ROM.

### `script.lua`

Lua source text: 1 byte to 256 KB, with no zero byte. Lua's compiled form is refused. The script runs in every game
of the session, not only in the pack's level. There is one game for each level that has players in it: an instance
([scripts.md](../scripts.md)).

### `models.bin`

A header, then the pack's own texture bank and object bank, at most 4 MiB together. The header may also name up to
four retail texture banks and four retail object banks by number. [model-banks.md](model-banks.md), "The file", has
the layout. The file is 4 MiB and 24 bytes at most.

Every `models.bin` passes the bank check (`src/client/bankcheck.h`), even one from a folder the player chose. The
game's loaders trust every field of a bank. A bad one would make them write outside it. Once the program has the
ROM, the models also pass the rules that need it (`g64_models_check_rom`). Each player's game loads the retail banks
that the file names from the player's own ROM ([model-banks.md](model-banks.md), "Retail banks"). A retail object
bank needs the texture banks of all its sprites: the font's (bank 10), GENERIC (bank 2), the level's own, or retail
texture banks that the file names. The client refuses a pack that lacks one.

## Packs that the Forge saves

The Forge ([playing-online.md](../playing-online.md#forge)) saves the level a player edits as a pack: `g64_pack_make`
and `g64_pack_save` in `src/client/pack.c`, with the level file from `src/client/forgelev.c`. The level file is the
level's own file with the edits' changes.

- A turned platform is written with a LANDROT token after its PLATFORM token. g64coopdx's parser gives a LANDROT
  that follows a platform's token to that platform (`ParseTokenPlatformTurn` in `weemitt/src/game/parse.c`). The
  original game gave every LANDROT to the last landscape piece. None of the ROM's 48 levels has a LANDROT after a
  platform. The structure check allows the token there.
- **A level file made from one of the ROM's levels is game data and never travels.** `g64_pack_rom_derived` counts
  the level file's tokens that place something: tokens with 12 bytes of fields or more, without PLATFORM tokens and
  enemy instructions, which two levels may share. The file is made from a ROM level when at least 16 of them are
  tokens of that level, byte for byte, and they are half of the file's own such tokens or more.
  `g64_pack_may_send` refuses such a pack, as it refuses a pack whose level file is a ROM level's. The pack plays on
  the machine that has it.
- **A save of the canvas has `canvas.txt` in its folder.** The file holds one line of text and no game data. With it, a
  pack of level 38 plays a song chosen by the session's seed, as the canvas does (`canvas_pack` in
  `src/client/netplay.c`). The pack's id, the pack tool and a host's offer don't read it. Only the host reads it. The
  host's session flag `G64_FLAG_CANVAS_SONG` then gives the song to every machine, also to a joiner whose copy of the
  pack has no `canvas.txt`.

## A pack as one file

A pack may also be one file: a ZIP archive whose name ends with `.zip` (`src/client/packzip.h`). It holds the
folder's files at its top: `pack.txt`, and `level.lev`, `script.lua`, `models.bin` and `about.txt` where the pack has
them. Each file is stored, not compressed. The reader refuses anything else: a compressed or encrypted file, a folder,
another name, a name twice, an archive split over several files, ZIP64's form, and an archive over 8 MiB. Every size
and offset in the archive is checked before use, and each file's CRC-32 must match.

The game reads an archive as it reads a folder, in every packs folder it looks in. Its id is the id of the same files in a folder:
the archive's own records are not part of it. A host sends its files as it sends a folder's, and a joiner keeps a
download as a folder. The menu's EDIT works on folders. DELETE also removes an archive that lies in the packs
folder of the program's folder for settings.

- `g64pack zip DIR FILE.zip` writes a pack's folder as an archive, and reads it back as the game does.
- Glovebox's pack export writes an archive when the name chosen ends with `.zip`.
- `zip -0` writes such an archive too.

The fuzz target `packzip_fuzz` reads random archives. A run starts from the sample pack's archive.

## The pack's id

The id is the first 16 bytes of the BLAKE2b hash (32 bytes of output, no key) of the pack's canonical form:

1. the text `g64pack 1` and a zero byte;
2. for `pack.txt`, then `level.lev`, `script.lua` and `models.bin` if the pack has them: the file's name and a
   zero byte, the file's length (4 bytes, little-endian), and the file's bytes.

A pack without `models.bin` has the same id as before the file was part of the format.

BLAKE2b comes with the cryptography library that g64coopdx already holds (`third_party/monocypher`).

A joiner's first message to the host, its hello, carries the id of its list of packs (`src/session/session.h`). A
pack changes the game, so the host and every joiner must have the same list.

A session plays an ordered list of up to 4 packs: the pack with a level first, if one has a level, then packs of a
script alone, the add-ons (docs/playing-online.md, "Several packs at once"). The list's id is the pack's own id for a
list of one. For more, it is the first 16 bytes of the BLAKE2b hash of the text `g64packs 1`, a zero byte, and the
packs' ids in the list's order (`g64_pack_list_id`). `g64_pack_list_conflict` says which lists can't play: more than 4
packs, the same pack twice, a pack with a level after the first, a Non-stop pack after the first, and two packs whose
`start=` names other levels. The first pack's level, models, `bosses=` and `nonstop=` are the session's. Each pack's
script runs in the list's order ([scripts.md](../scripts.md#several-scripts-at-once)).

## Packs that came from a host

A joiner's hello names its pack. When the host's pack is another one, the host still gives the joiner a place among
the session's players. It offers its pack over the sealed link: the encrypted messages that follow the hello and the
host's welcome (`src/session/session.h`: offer, want, piece, ready).

- The offer has the list's id, and each pack's id, name and the sizes of its four files. The joiner checks that the
  list's id is the one the packs' ids give. It looks for each pack among its kept downloads and its own packs, and
  wants the others. Its program shows the names, the size of the wanted packs and the size of their models, and
  asks the player once.
  Nothing is stored before the answer. On the command line, `--accept-pack` is the answer; without it the session
  ends.
- The joiner asks for the bytes of the packs it wants by offset: the wanted packs' bytes one after another, in the
  list's order. The host answers each request with up to 8 pieces of 1,024 bytes.
  The host keeps no state for a download. It serves one player at most every 20 ms and sends at most 256 pieces a
  second in all. A download must not crowd out a running game's messages.
- One joiner gets at most three times the list's size, and then loses the place. Players without the packs hold at
  most four places at once.
- Each piece names the list's id and the packs wanted. The joiner takes pieces of its open offer and its own want,
  in order only, up to the offer's sizes.
- While the session waits, the host may change its list (docs/playing-online.md, "The next game's setup"). A new
  offer takes the open one's place: the joiner drops the bytes it has, and is asked again. A joiner who has the new
  list says ready at once.
- The bytes are `pack.txt`, `level.lev`, `script.lua` and `models.bin`, one after another, with no bytes for a
  file the pack lacks (`g64_pack_blob`). The joiner splits them by the offer's sizes (`g64_pack_from_blob`).
- The joiner reads the bytes as a pack in the strict form, with the bank check. Its models must also pass the rules
  that need the joiner's own ROM. It compares the pack's id and name with the offer's (`g64_pack_from_download`).
  Every object the level file names must be in a bank the level will have, on the joiner's own ROM
  (`g64_pack_check_ids_rom`). Only then does it tell the
  host that it is ready. Until then the host doesn't count the player: they aren't in the
  game, get no start and no chat, and their place is free again after five minutes. For a pack larger than about
  1.9 MB the place is held for longer: one minute more than the download takes when each round trip takes one
  second ([model-banks.md](model-banks.md), "The network").
- A host without a pack offers "none", and a joiner who came with a pack plays without it.
- The host's pack is the joiner's for that session only. The joiner's next session starts with its own pack.
- The host does not offer a pack whose models fail the bank check or the rules that need the host's ROM
  (`g64_pack_may_send`). Its log says why.
- The host does not offer a pack whose level file is a level of the ROM, or one whose level file fails the check of
  its structure. In that case the host refuses a joiner who lacks the pack. A pack from the host may take the place
  of any level: a hub, a boss level, a bonus level or a scene too ([level-file-safety.md](level-file-safety.md)).
- A pack whose level file names an object that no bank of its level has stops the host's session before the offer
  ([model-banks.md](model-banks.md), "The level's object ids").

The host's test for a level of the ROM compares whole files (`g64_pack_rom_level`, below). It catches exact copies
only. A pack whose level file is a vanilla level with small changes does travel.

- `g64_pack_from_bytes` reads a pack from its files' bytes. Its strict form also holds the level file to the
  check of its structure ([level-file-safety.md](level-file-safety.md), "What is checked today"). A pack from
  another player is read this way. A pack from a folder the player chose is read with the plain form, and the online
  program then holds its level file to the same check: it doesn't start with a pack that fails it
  (`netplay_set_pack`). `g64pack check` ends with an error for such a pack.
- A downloaded pack is kept in `packs/ID` in the program's folder for its own files, where `ID` is the pack's id as
  32 hexadecimal digits. No text from the network is part of a path. A kept pack is read with the strict form
  and the bank check again, and its files must give the id its folder names. Keeping a pack removes a `script.lua`
  or `models.bin` in its folder that the pack doesn't have.
- `g64_pack_rom_level` says whether a pack's level file has the same bytes as one of the ROM's levels. Such a pack
  holds game data, and a host must not send it.

## How the game reads it

The client puts the level file, the script and the models' two banks after the ROM's bytes in a buffer of its own,
and the game reads its ROM from that buffer (`engine_set_rom`). The banks start at an offset that is a multiple of 8
(`g64_pack_layout_of` in `src/client/pack.h`). The level's loader then reads the pack's file as it reads the ROM's
(`LoadLandscapeFile` in `weemitt/src/port/loaders.c`). The game's state holds only the borrowed level's number and
the file's offset and size, and the banks' offsets and sizes, which are the same on every machine. It holds no
pointer to the pack. The game loads the pack's banks when the pack's level starts
(`weemitt/src/game/g64packbanks.c`).

## Still to come

- **The rest of the level file's check.** A downloaded pack must pass the check of its structure, and the game
  guards many of the values it reads. [level-file-safety.md](level-file-safety.md) lists what's still open. The
  prompt before a download tells the joiner to take a pack only from a host they trust.
- **A list of packs in the lobby.** A room's entry on the relay's list doesn't name its pack yet. A room is a
  host's session on the relay ([server/README.md](../../server/README.md)).
- **More in a pack.** More than one level, and more for a script to call.
