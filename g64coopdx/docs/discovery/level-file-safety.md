# What a level file must not do

The game's level parser (`weemitt/src/game/parse.c`) is the original game's. It trusts the level file. This file
lists what a level file must satisfy for that parser, and the code that uses what it parsed, to stay inside its
memory. The sections from "How the parser reads" on come from a read of the code on 22 November 2026. Their line
numbers are of that day. The sections before them say what's checked and guarded now, and which tests play hostile
level files. `P:` means `weemitt/src/game/parse.c`. README.md's [terms](README.md#terms) define the words that this
file uses without explaining them, such as the host, the hub, a garib, a cameo and the baseline.

It exists for one decision: whether g64coopdx may load a level pack that comes from another player
([level-pack.md](level-pack.md)). A pack comes from a folder the player chose, or from the host after the player
said yes to the download. A pack from the host must pass the check below.

## The short answer

A check that makes a hostile level file safe must walk the file exactly as the parser does, hold about a hundred
rules on values and order, and know which objects, sub-objects, meshes and animations the borrowed level's banks
hold in the player's own ROM. The borrowed level is the game's level whose place the pack's level takes. Parts of
the game that use parsed values weren't read (the last section).

g64coopdx does this work in two places: before a level loads, and in the game itself. Before the level loads, a
check walks the file as the parser does and holds it to some of these rules ("What is checked today"). A second rule
checks the file's object ids against the level's banks ("The level's object ids"). The game itself tests many of
the other values where it uses them ("What the game itself guards"). "Not read" lists the cases that came from a later read of the code.

## What is checked today

`src/client/levcheck.c` checks a level file's structure. It walks the file as the parser does and holds it to these
rules:

- the file starts with its own size, and its name ends with a zero byte
- every token is one the parser handles, and the end token comes inside the file
- every token's fields lie inside the file
- a token that uses a platform, a puzzle, an enemy, a vent, a landscape piece, a group of garibs, a cameo or a
  buzzer comes after the token that makes one, in this file
- no token takes a short form (the tokens whose length depends on what came before, below)
- a ball start's place, read as tokens, holds no token
- the game's lists of a fixed size are not overrun: 30 enemies, the 30, 10 and 30 instructions of one enemy, 6
  patterns of a vent or a buzzer, 20 instructions of a cameo, 10 rope bridges of 1 to 100 planks
- an axis is 0, 1 or 2 (SPIN, PENDULUM, SEESAW, TOPPLE, ORBIT, a rope bridge)
- an enemy's type is 0 to 58, a garib's 0 to 3, a pick-up's 0 to 14, a sound's number 0 to 419
- a STARTPOINT names a point the platform's path has
- a puzzle condition (27 to 30) and a puzzle action (56 to 58) name only the level's 100 variables, in both of
  their operands
- a puzzle condition's number is 9 to 44 and an action's 45 to 87; a confine condition names limit 0 to 5
- a TIP's number is 0 to 32

The numbers of puzzle conditions and actions in this list are the file's. The game numbers them from 0: its number
is the file's number less 9 for a condition and less 45 for an action (the CONDITION and ACTION tokens in parse.c).
The rest of this file gives the game's numbers. Only point 6 below gives a file's number: a condition's id.

Every rule passes on all 48 levels of the ROM. Of "The most dangerous" below, these rules cover points 2 and 5,
point 1 but for puzzle action 6's axis, and point 3 but for a cameo's extra camera spheres. They also cover a
condition's id of point 6, the tip's number of point 8, the plank count of point 9 and STARTPOINT of point 10.

How it's proven: the game's parser records each token it reads (`G64ParseTrace`, for tests only), and
`tests/rom/levcheck.c` compares that record with the check's walk on all 48 levels of the ROM. The check accepts
every one and names the same tokens at the same offsets. 26 of the parser's tokens are in no level of the ROM; their
lengths come from the code alone. The check's fuzz target shows that it never reads outside the file.

What it doesn't check: the other parts of "The most dangerous" below, and the rest of the table of value ranges.
The numbered list below still holds for a file that passes. `g64pack` prints the check's result for a pack's maker.
The online program refuses a pack that fails it: a joiner refuses such a download, and the program doesn't start
with such a pack from a folder (`--pack`).

## The level's object ids

A second rule, with the player's ROM, checks that every object the file names is in a bank the level will have
(`g64_pack_check_ids` in `src/client/pack.c`; [model-banks.md](model-banks.md), "The level's object ids"). It runs on
a file that passes the structure check. The parser asks for an object by an id of the file in nine tokens:
PLATFORM, DESTRUCTIBLE (its debris; id 0 is none), ROPEBRIDGE, SINEBRIDGE, ORBITBRIDGE, BACKGROUND, LANDSCAPE,
CAMEO_OBJ and WATER. Every other object it finds has a name of the game's own: an enemy's, a bullet's, a pick-up's or
a garib's. The banks are the four that the level loads (three in the intro and the ending), the pack's own object
bank, and the retail banks that its models.bin names. A CAMEO_OBJ may not name a model of the pack's own bank.
`tests/rom/levcheck.c` proves the token list: on all 48 levels, the ids the rule reads are the ids the game's
FindObject is asked for while the parser reads those tokens. No level of the ROM has a bridge, so the test adds one
of each to a copy of a level. The rule covers point 4 below for objects. It doesn't cover a BACKDROP's texture,
CAMEO_CAM or puzzle action 40.

## What the game itself guards

The check above runs before a level loads. The game's parser also tests some values where it uses them, so a rule the
check lacks does less harm. These guards are g64coopdx's changes to its copy of the game. In this list, the past tense
says what the game did before them, and the present tense says what the copy does. A word in capitals in quotes, such as
"OBJECT", is the reason that the game's error screen shows: LEVEL UNPLAYABLE - OBJECT.

- An object's lookup that finds nothing, or an object without a mesh, stops the level as unplayable and no longer gives
  the parser a null pointer: PLATFORM, the three bridges, LANDSCAPE, BACKGROUND, CAMEO_OBJ and WATER. The same for a
  backdrop's texture and for a cameo camera's part, and a cameo has at most 10 extra spheres.
- The same tokens stop the level ("OBJECT") when the object has a sprite whose texture no loaded texture bank has
  (`G64_USABLE` in parse.c). An object bank can hold such objects: level 5's banks have one, whose sprite's texture
  is in another level's texture bank. The texture's lookup gives a null pointer, and `AddActor` read the texture's
  size from it (`AddObjectsSpritesToSpriteList`, actor.c). That read now tests the pointer too, for the objects the
  game finds by a name of its own, and stops the level ("SPRITE TEXTURE"). The check before loading doesn't refuse
  such an object of the level's own banks yet. For a retail bank that a pack names, `g64_pack_check_retail_sprites`
  refuses it (model-banks.md).
- Before each token the parser asks whether the thing the token's handler uses was made by this level's file
  (`TokenAllowed` in parse.c): a platform, its orbit, its spin, its path's points, its crumble or destructible part, a
  puzzle, an enemy, a vent, a landscape piece and its object, a group of garibs, a cameo, a buzzer. A vent and a
  buzzer keep to their 6 patterns. The parser's own pointers to those things stay as the game left them: they're in
  the game's memory, which `make regress` compares with the baseline.
- An ENEMY must be of one of the game's 59 kinds, the level holds 30 enemies, and an enemy whose object is not in
  the level's banks is not made. A pick-up must be one of the game's 15 and have its object, both from a PICKUP
  token and from a puzzle's action while the level runs.
- Before each token the parser also tests the token's first values (`ValuesAllowed`): an axis is 0, 1 or 2; a
  bridge has 1 to 100 planks and a level at most 10 rope bridges; a garib's type, a sound's number, an enemy
  instruction's and a cameo instruction's type are ones the game has; an enemy keeps to its 30, 10 and 30
  instructions and a cameo to its 20; a STARTPOINT names a point the path has.
- A platform cannot be its own parent. A TAKESPIN under a parent whose spin has no axis stops the level: the game
  wrote three numbers into a list of two. A vent whose patterns all have 0 frames on stays off; the game called
  itself for it without an end.
- A DESTRUCTIBLE platform's pieces must be of an object the level's banks hold (or of none, as in the game's own
  levels), and a platform breaks into at most 64.
- A level file may not fill the game's memory. The game stops the program when its heap or its list of 1,280 memory
  blocks is full. Before each token the parser asks for 4 MiB of free heap and for fewer than 1,100 blocks in use; the
  largest of the game's levels uses 957 blocks and about 1 MB of the heap's 22 MiB while it is read.
- The collision planes after the parse must fit too (`G64PlanesFit`, parse.c). Each LANDSCAPE, BACKGROUND or WATER
  actor takes one more block and 120 bytes for each face of its mesh. Before any plane is made, the parser adds them
  up. The level stops as unplayable ("TOO LARGE") when they would leave less than 4 MiB free, or would bring the
  blocks in use to 1,100. A level file that named one object some hundreds of times filled the list of blocks here,
  and the game stopped the program. With 16 players the game's own levels need at most 101 blocks and 288,048
  bytes, and reach at most 1,035 blocks in use.
- A level that stops while it is read has no collision planes: the parser makes them only after a whole file. Its
  landscape actors are on the list of collisions all the same. The restart gates' shadows read the planes at the
  level's start (`InitRestartGateShadows`, through `Altitude`), and aren't made in a stopped level now. Level 45
  stopped after its landscape and crashed there.
- A mesh without a display list is drawn from a buffer of 800 vertices for each frame (`objectsVtx`, which has two such
  buffers): 3 for each face, each time it is drawn (`WriteObjectDisplayListFlat` and `WriteObjectDisplayListGouraud` in
  banks.c). The lightning takes 2 for each point. The game wrote with no test, and the lists of actors, of collisions
  and of distances come after the second buffer. A level file with a hundred or so such objects near the start broke
  those lists, and `UpdateWater`, `CheckCollisions` or `CreateObjects` then crashed. Now a mesh that doesn't fit isn't
  drawn that frame (`G64VertexRoom` in object.c). The game's own levels don't reach the end: `make regress` sees the
  same memory. The object matrices already work this way (`NextObjectMtx`).
- A landscape actor with collision compares each face of its mesh with every later face (`CheckForInnerEdges`).
  The parser adds up the squares of those face counts, and the level stops ("COLLISION") above 40,000,000. The game's
  own levels reach 340,884 (level 43). Seventeen flat meshes of 1500 faces fit.
- A CAMEO_CAM of a type below 0 takes one of the 10 extra spheres, as every type but 0 and 1 does.
- An ORBITBRIDGE's axis is 0 to 2, or 0x58 to 0x5A, which are the axes that its handler knows. An orbit whose axis was
  never set moved a platform through a list of two numbers with three; the list has three now.
- A WATER whose object has no faces stops the level: the game freed the object and kept a pointer to it.
- A platform's TERRAIN comes before the tokens that free its faces (NOCOLLISION, SPIKE, an EXITDOOR that isn't
  shown).
- A FOG whose near end equals its far end stops the level, and a puzzle's action can't set it so: the game divides
  by the difference when it draws.
- A BACKDROP's two scales are above 0, and its parent is a backdrop the level has.
- A wind makes at most 1,000 particles a frame. A hub's exit asks the list of finished worlds only for the exit
  types 5 to 11. A puzzle's action that sets the level of a water no tag names does nothing. A conveyor on a
  DUMMY slides no texture.
- A TIP's number is 0 to 32. An animation's number below 0 plays the object's first.
- A cameo starts only when every one of its instructions names things that are there (`CameoUsable` in cameo.c): an
  enemy of the level by its number, another instruction of the cameo as its trigger, one of an actor's 8 spheres.
  A puzzle's action can start only a cameo the level has.
- A puzzle condition's and action's number must be one the game has, and their puzzle variables among the level's
  100: the parser tests them as it reads them.
- While the level runs, a condition or an action whose tag meets a platform without the part it needs (a path, a
  spin, an orbit, a confine) isn't met, or does nothing for that platform. The same for a spin or an orbit without
  a pause, whose count of pauses the game divided by. An action with a tag that no platform has does nothing.
- An enemy's list of instructions has an end (`NMEGetNewInstruction`): an enemy without instructions, a puzzle's
  action that names an instruction the enemy doesn't have, and a list whose last instruction's conditions aren't
  met leave the enemy with the instruction it has.
- A level that one of these guards stops is marked as one that cannot be played (`G64Unplayable`), which is the
  game's own state for a level without its file. The game shows its error screen and runs none of the level's logic.
- Online, the players of such a level go back to the hub, and each is told why. A hub level that cannot be played
  keeps its players.
- `pack_unplayable` in tests/rom/instances.c plays a level whose first platform names a missing object, and one whose
  garibs come before any group, one with an enemy of a kind the level's banks don't hold, one whose broken platform
  leaves pieces of a missing object, and one with 1,300 more platforms than Atlantis 1's own file: both players end in
  the hub each time, and no machine disagrees.

POS and the tokens that free a platform's faces are safe on a DUMMY (a platform without an object) with the game's
own code: the first returns before it uses the object, and the game's free does nothing for a list that isn't
there. A HEADSTART runs at most 32,767 updates.

The game's code for the hubs, the boss levels, the bonus levels and the scenes expects fixed things in those
levels: platforms by tag, enemies by order, a water by tag. `make swaps` (tests/rom/swaps.c) plays every level with
each other level's file in its place, with two players at random, and the game must play it or stop it as
unplayable. It found these, now guarded: the crystal cave's platforms by tag (InitMorePersonal), the third space
boss's platforms by tag (DoSpaceBoss3), a restart gate without motion (CheckRestartGate, RestartPlayer), and the
error screen's overlays, which wrote their vertices past their buffer (GraphicsStep). A pack that comes from a host
may therefore take the place of any level.

`make bankwalk` found one more. The intro and the ending read their first actor's animation (DoIntroEffects,
DoOutroEffects). A pack's file can put an actor without one first, such as a piece of scenery. Both scenes now stop
as unplayable then.

`make scenery` (tests/rom/scenery.c) found three of the faults above: a sprite whose texture no loaded bank has
("SPRITE TEXTURE"), the restart gates' shadows in a level that stopped, and the buffer of 800 vertices. It copies a
level's own file and adds scenery (BACKGROUND tokens) around the start:

- The case from model-banks.md ("Retail banks"): the objects of object bank 29 in the order of its directory, 64 to
  200 of them, in level 35, whose own bank it is. They stand in rows of 8 from x 0 and z 0, as in
  `make packbanks`. The check before loading accepts each of these files. The same level with 128 of them and 16
  players.
- In levels 0, 5, 8, 13, 20, 29, 36, 44 and 45, every object of the level's banks that plays alone, in turn, and the
  one that asks for the most vertices again and again. The count goes from 50 up, by 50 and then by 100, until the
  parser stops the level as too large. That's 100 to 500 objects.
- Every level with one object that no bank has. Each must stop as unplayable.

Every case plays or stops as unplayable, and two runs give the same memory hash. The output is the same on Linux and
under Wine. A frame asks for up to 966 vertices. In one run of 300 frames, up to 115,968 draws of a mesh find no room.
The graphics list holds at most 5,575 commands of its 20,000, so it has room at the parser's limit. Before the guards,
the case of bank 29 crashed in `CheckCollisions` from 104 objects, and 100 played. A first version of the test's other
cases crashed in 15 of its 30 cases. Level 5 crashed from 68 objects (the sprite), level 45 from 100 (the sprite, then
the shadows), and level 13 from 116 (the vertices). With 16 players and no added objects, the game's own levels ask for
at most 606 vertices (level 37), and no draw finds no room.

Not guarded in the game: the short forms, which the check before loading refuses.

### Damaged files in the game

`make levfuzz` (tests/rom/levfuzz.c) makes damaged copies of every level's own file. A copy has one to four changes:
a token's field set to a value at an edge (0, -1, the largest numbers, a float that isn't a number or is infinite), a
token copied to another place, a token removed, or two tokens swapped. The test keeps the copies that pass the check
before loading, and plays each one for 600 frames with two players who press buttons at random. The game must play
it or stop it as unplayable. A copy that crashes or runs more than 20 seconds fails, and is kept in build/tests.
`build/tests/levfuzz ROM 1 600 LEVEL COPY` plays one copy without a child process, and prints where it is after 20
seconds.

Its first runs, 200 and 60 copies of each level, found these. Each is guarded now:

- A cameo instruction's duration below -1 names an instruction of the cameo to wait for (`cameo.c`). A number past
  the cameo's list read outside it. `CameoUsable` refuses such a cameo, and it doesn't start.
- An enemy's random move (`NMEChooseRandomPoint`) looked for a point far enough from its target. A box with no such
  point never ended the loop. It takes the last point after 10,000 tries.
- `atan`, `acos` and `acosBetter` (`maths.c`) took a number that isn't a number, or one past the table's ends, as an
  index. `Crash` only writes a line. They take the table's nearer end now.
- The floor test (`collision.c`) walked the faces of an actor or a platform that had none. It skips them.
- The boss levels, Carnival's bonus level, the robots and the evil glove move platforms by tag, and use their
  motions and paths. `G64CheckLevelNeeds` (`g64players.c`) runs after the parser, and stops the level as unplayable
  when its file lacks one. The evil glove's level must also have the cutscene items it follows. A platform of tag 3
  in Atlantis's bonus level needs its path. The evil glove in another level needs no platform of tag 1.

A run of 200 copies of each level after these guards found five more: the control room's platforms, a spin without
a motion, the last boss's turret without its checkpoint, the glove's catch without a checkpoint, an enemy without an
instruction list, and the Fear boss without a platform near it. They are guarded too. A run of 300 copies then
crashed in three copies of Fear's boss level, in `DistanceBetweenPoints2D` (`build/tests/levfuzz ROM 1 600 33 240`,
`33 250` and `33 267`). The boss's nearest platform stays unset when no platform of tags 1 to 8 lies within 10,000
units of the glove. The boss's code now checks it.

`make regress` shows 0 differences with these guards: the game's own levels have what their code uses.

### Memory that fills

The game keeps its blocks of memory in tables (weemitt's jalloc.c). A level that asks for more blocks than the tables
hold, while it runs, used to stop the program. Now, inside a level's step, the allocator leaves the step
(`port_out_of_memory`, weemitt's frame.c), a player whose state was in the game's variables goes back to their slot
(`G64StepStopped`), and the level stops as unplayable with `LEVEL UNPLAYABLE - MEMORY`. Every machine does the same in
the same frame. Outside a level's step, room that runs out still stops the program, as before.

`make memfull` (tests/rom/memfull.c) plays Atlantis 1 with two players who press buttons at random, takes all but
0, 4 or 20 of the free blocks at frame 100, and checks that the level stops as unplayable, that the program runs on
to frame 1200, and that a second run stops in the same frame with the same state. Linux and Windows print the same.

### The scripts' calls

A pack's script comes from the host too. The fuzz target `lua_api_fuzz` (tests/fuzz/lua_api_fuzz.c) calls every
function of the table `game`, and `math.sin` and `math.cos`, with values at the edges: whole numbers at the ends of
each range and past them, floats that aren't numbers, infinities, strings, booleans and tables. It runs under the
address, undefined-behavior and float-cast sanitizers. A read of the calls' argument checks found that each number
is compared with its range before use, and a float that isn't a number fails every comparison. Ten minutes of the
target found nothing. The game's side in the target is the stand-in of `lua_fuzz.c`: the functions of the game that
the calls reach are checked by the tests with the ROM.

### Loading at a random address

[aslr.md](aslr.md) says what the releases need before they can load at a random address.

## How the parser reads

- The file is: a size (4 bytes), a name that ends with a zero byte, then 16-bit tokens with their fields, until
  token 0x7D00 (P:158-162).
- No read is bounded. A missing end token, a cut field or a name without its zero byte reads past the file's
  memory.
- A token the parser doesn't know is skipped two bytes at a time, with no message (P:174-288). A check must refuse
  it.
- The token values are Glovebox's opcodes (`Glovebox/crates/core/data/level_format.json`): all 110 agree. The byte
  counts differ in three places: ORBITFLIP reads 6 bytes (P:1607), SINEBRIDGE reads 60 (P:1147-1160), and an enemy
  instruction of an unknown type reads only its type and time (`nmeprocess.c:78-105`).
- The tokens SPIKE, CAMEO_CAM and ANIMATE_PLATFORM have handlers that don't report that they took the token. No
  other handler takes it after them, so their lengths hold.
- Some tokens read fewer bytes depending on what came before, and the rest is then read as tokens: BALL_START (by
  the save), the puzzle tokens without a puzzle, TELEPORT whose target tag isn't found, ORBIT after two path
  points, ORBITPAUSE and ORBITFLIP after each other, SPINFLIP after SPINPAUSE, SCALE after a POINT, and enemy and
  cameo instructions of unknown types.
- `platform` is a local that isn't set before the first PLATFORM or DUMMY (P:105). `lastVent`, `lastLandscape`,
  `lastCameo`, `parsePuzzle`, `parseCondition`, `parseAction`, `parseGaribGroup` and `buzzer` are never reset
  between levels: after the first level they point into the last level's freed memory. A token that uses one of
  them must come after the token that sets it, in the same file.

## The most dangerous

1. **An axis out of range.** SPIN and PENDULUM write four bytes of the file at an offset the file gives (P:1691,
   P:1793). SEESAW, TOPPLE, ORBIT, ROPEBRIDGE and puzzle action 6 index small arrays the same way. An axis must be
   0, 1 or 2.
2. **Puzzle variables.** Actions 11 to 13 write `puzzleVal[tag]` with a tag from the file (`puzzle.c:650-669`). The
   array has 100 entries.
3. **Counts with no limit.** Enemies (30), instructions of one enemy (30, 10 and 30), patterns of one vent or
   buzzer (6), instructions of one cameo (20), rope bridges (10), planks of a rope bridge (1 to 100), a cameo's
   extra camera spheres (10).
4. **Ids that the banks don't hold.** PLATFORM, the bridges, WATER, BACKDROP, ENEMY, CAMEO_CAM and puzzle action
   40 use what the lookup gives at once, and it gives nothing for an unknown id. A platform's object must also
   have a mesh.
5. **Tokens before their owner**, as in the last point of the section above.
6. **A condition's id outside 9 to 44** is cut to a byte and becomes a camera condition with no box
   (`puzzle.c:1169`). A condition or action whose tag meets a platform without the part it needs (a path, a
   motion, an orbit, a confine, a fan, a teleport, a catapult) uses a null pointer. Tag 0 meets every platform
   without a tag.
7. **Division by zero:** a pause type of 0 in conditions 1, 2, 4 and 5; a path with no points in action 3; enemy
   conditions 8, 9 and 10 with a zero value.
8. **Loops without end:** a platform that names itself as its parent (`platform.c:621`); a vent whose patterns all
   have 0 frames on; an enemy's script that runs off the end of its list (`nmeprocess.c:145-150`); a tip whose
   number is past the game's table (`tip.c`).
9. **Stack writes:** ORBIT with no axis set, and TAKESPIN under a parent whose motion has no axis, write three
   numbers into two (P:1585, P:1045). A rope bridge with more than 100 planks overflows a stack array
   (`platform.c:1459`).
10. **Indexes from the file:** a cameo instruction's target, trigger, duration and arguments index the enemies, the
    cameo's own items and an actor's 8 spheres (`cameo.c`); STARTPOINT indexes the path's points (P:1914); action
    22 indexes an enemy's instruction list; an animation number must be below the object's count (`anim.c:39`).
11. **Work without end:** SINEBRIDGE and ORBITBRIDGE run a platform's update count times step times (P:1178,
    P:1240); HEADSTART runs it a given number of times; a destructible platform's debris count; any number of
    objects until the heap is full.

## Value ranges

| Value | Range | Where it is used |
| --- | --- | --- |
| Sound number (AMBIENT_SOUND, SOUND, the platform sound tokens, action 39) | 0 to 419 | `mus-start.c:274` |
| Garib type | 0 to 3 | `collect.c:143, 195` |
| Pick-up type (PICKUP, action 14) | 0 to 14 | `collect.c:887` |
| Enemy type | 0 to 58, and one of Glovebox's 52 real types | `enemy.c:157-194` |
| Enemy instruction type | 0 to 24 | `nmeprocess.c:74-105` |
| Enemy condition | 0 to 22 | `nmeprocess.c:465` on |
| Cameo instruction type | 0 to 6 | P:444-478 |
| Power-up index (condition 35) | 0 to 14 | `puzzle.c:1090` |
| Puzzle variable (conditions 18 to 21, actions 11 to 13) | 0 to 99 | `puzzle.c:1133, 650` |
| Confine side (conditions 22 and 23) | 0 to 5 | `puzzle.c:180-204` |
| Exit type in the hub | 5 to 11, 12 or 21 | `game.c:2577` |
| A platform's own tag | below 10000: rope bridges give their planks tags from 10000 up | P:1131 |
| An object's name | a zero byte within its 8 bytes | `banks.c:800` |

## What depends on the level or the session

BALL_START's length (the save); the tip's number on the easy difficulty; a cameo object's loop by level; the
backdrop's color in the hub; a checkpoint's place by level, last world and difficulty (P:1429-1480); the exit door's
checks by world; and which ids the loaded banks hold. A check needs the borrowed level's number and that level's
bank contents from the player's own ROM.

## Not read

The code that this section listed was read in December 2026: wind, water and light after the parser, the bullets of a
vent of an unknown type, `RecalculatePlatformInfo`, `CheckForExit`, `nmeprocess2.c`, and the unplayable state (mode
13). Wind, water, light, unknown vents and mode 13 were safe. These were not, and the game now guards them:

| What a file could do | Where | The guard |
| --- | --- | --- |
| A wayroom (level 42) without a door platform (tags 1 to 4, 11 to 15, 21 to 25) | `StartNewLevel` (game.c), `DoWayRoom` (boss.c) | a missing door is left out |
| The Pirates bonus level (24) without the water of tag 159 | `DoPiratesBonus` (boss.c), the shadows (shadow.c) | its wind and shadows are left out |
| A Baby Spank that isn't 0th to 3rd in the enemy table: it wrote before the table | `NMEProcessBabySpank` (nmeprocess2.c) | a Baby Spank whose partner place holds no Baby Spank has none |
| The whale with fewer than 3 enemies | the whale (nmeprocess2.c) | enemies 1 and 2 are only touched when they exist |
| FOG whose near end reaches its far end under water: a division by 0 | overlay.c, object.c | a depth of 0 counts as 1 |
| A dummy platform with a sparkle: `RecalculatePlatformInfo` read its missing model | platform.c | a platform without a model is left out |
| An exit door of type 3 without a path | `CheckForExit` (game.c) | the path's start is skipped |
| An exit type that the game has no number for, alone: the level was freed and the game ran on in it | `CheckForExits` (game.c) | the exit quits to the menu |
| An enemy's hold on the glove with a sphere past its 8 | `NMEActionHoldPlayer` (enemy.c) | sphere 0 |
| A vent's sprite bullet in a world whose texture banks lack the sprite: it read a texture pointer past its frames | `InitBulletSpritesOrMesh` (bullet.c) | the bullet gets no sprite, and its first update drops it |

Two more read where they shouldn't and wrote nothing. They are guarded too:

| What a file could do | Where | The guard |
| --- | --- | --- |
| A spike or a vent on a platform that crumbles or breaks: each kept reading the freed platform | `UpdateSpikes` (spike.c), `UpdateVent` (vent.c) | `KillPlatform` (platform.c) frees the platform's spikes with it. A vent on it takes the platform's last place and turn as its own, and has no platform after that |
| More debris than the table's 120: the search for a free place read the word after the table | `AddDebris` (debris.c) | the search stops at the table's end |

The game's own levels free a platform with a spike or a vent only when a level ends. Then the spikes and vents are
freed first, and their lists are empty before the platforms go.

`make platgone` (tests/rom/platgone.c) frees the platform under a spike in levels 12 and 20, and the platform of
every vent that is on one, in each level that has such a vent. The spike is gone and hurts no glove at its place, the
vent has no platform, and each level plays on with the same hash in a second run. It also fills the debris table: the
game takes 120 and no more. Linux and Windows print the same.

No case in this document is open now.
