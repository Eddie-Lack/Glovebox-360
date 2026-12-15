"""The names and ids of Glover PC's items and locations.

The ids follow a formula. The game's client in g64coopdx uses the same formula
(src/archipelago/ap_ids.h), so the two never need a shared table.
"""

BASE_ID = 7_270_000

WORLDS = ("Atlantis", "Carnival", "Pirates", "Prehistoric", "Fear", "Space")

# A level's place in its world. The game's save keeps one bit for each:
# bit = world_index * 5 + slot.
SLOT_NAMES = ("1", "2", "3", "Boss", "Bonus")
LEVEL_SLOTS = (0, 1, 2)
BOSS_SLOT = 3
BONUS_SLOT = 4

# Location kinds. A location's id is BASE_ID + bit * 1000 + kind.
KIND_END = 0
KIND_ALL_GARIBS = 1
KIND_GARIB = 100  # plus the garib's index, from 0

# The number of garibs in each level and bonus level, by bit: the game's numGaribs once the level has loaded. It counts
# the level file's garibs and one for each enemy that drops a garib. tests/rom/ap.c checks these numbers against the
# game with the player's own ROM.
GARIB_COUNTS: dict[int, int] = {
    0: 50, 1: 60, 2: 80, 4: 25,    # Atlantis
    5: 65, 6: 80, 7: 80, 9: 20,    # Carnival
    10: 70, 11: 60, 12: 80, 14: 50,  # Pirates
    15: 80, 16: 80, 17: 80, 19: 60,  # Prehistoric
    20: 60, 21: 60, 22: 70, 24: 56,  # Fear
    25: 50, 26: 50, 27: 80, 29: 50,  # Space
}


def level_bit(world: int, slot: int) -> int:
    return world * 5 + slot


def level_name(world: int, slot: int) -> str:
    return f"{WORLDS[world]} {SLOT_NAMES[slot]}"


def end_name(world: int, slot: int) -> str:
    if slot == BOSS_SLOT:
        return f"{WORLDS[world]} Boss Beaten"
    return f"{level_name(world, slot)}: End"


def all_garibs_name(world: int, slot: int) -> str:
    return f"{level_name(world, slot)}: All Garibs"


def garib_name(world: int, slot: int, index: int) -> str:
    return f"{level_name(world, slot)}: Garib {index + 1}"


def location_id(bit: int, kind: int) -> int:
    return BASE_ID + bit * 1000 + kind


def _all_locations() -> dict[str, int]:
    table: dict[str, int] = {}
    for w in range(len(WORLDS)):
        for slot in (*LEVEL_SLOTS, BOSS_SLOT, BONUS_SLOT):
            bit = level_bit(w, slot)
            table[end_name(w, slot)] = location_id(bit, KIND_END)
            if slot != BOSS_SLOT:
                table[all_garibs_name(w, slot)] = location_id(bit, KIND_ALL_GARIBS)
                for i in range(GARIB_COUNTS.get(bit, 0)):
                    table[garib_name(w, slot, i)] = location_id(bit, KIND_GARIB + i)
    return table


LOCATION_NAME_TO_ID = _all_locations()


# Items. An item's id is BASE_ID + its number below. The numbers never change.
def key_name(world: int) -> str:
    return f"{WORLDS[world]} Key"


def door_name(world: int, slot: int) -> str:
    """A door key's name: the level it opens, such as "Carnival 3" or "Fear Boss"."""
    return level_name(world, slot)


# In-level items (the option Level Gates): each holds back a puzzle near a level's end until it arrives. The order is
# the game's gate table (weemitt/src/game/g64ap.c) and the item numbers 60 to 76. The names are the owner's.
GATES = (
    (0, 0, "Atlantis 1 Door"),
    (0, 1, "Atlantis 2 Door"),
    (0, 2, "Atlantis 3 Whale"),
    (1, 0, "Carnival 1 Rocket"),
    (1, 1, "Carnival 2 Fan"),
    (1, 2, "Carnival 3 Door"),
    (2, 0, "Pirates 1 Plank"),
    (2, 1, "Pirates 2 Door"),
    (2, 2, "Pirates 3 Platform"),
    (3, 1, "Prehistoric 2 Platforms"),
    (3, 2, "Prehistoric 3 Lift"),
    (4, 0, "Fear 1 Drawbridge"),
    (4, 1, "Fear 2 Door"),
    (4, 2, "Fear 3 Spikes"),
    (5, 0, "Space 1 Door"),
    (5, 1, "Space 2 Door"),
    (5, 2, "Space 3 Gate"),
)

# The garibs past each gate, by level bit: the numbers that tests/rom/ap.c finds within the gate's distance of the
# level's end exit. This is a test of distance, not of the level's paths. A level that isn't listed has none.
GATE_GARIBS: dict[int, tuple[int, ...]] = {
    5: (0, 1, 2, 3, 14, 15, 16, 17, 56, 57, 58, 59, 60, 61, 62, 63),
    6: (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 33, 42, 45, 48, 62, 63, 64, 65, 66, 67, 76, 77),
    12: (12, 13, 14, 15, 16, 17, 18, 19, 28, 29, 75, 76, 77, 79),
    16: (0, 1, 2, 3, 4, 5, 6, 7, 12, 13, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35,
         36, 37, 38, 39, 40, 45, 77, 79),
    17: (23, 24, 25, 26, 27, 29, 42),
    21: (29, 30),
    22: (4, 5, 6, 7, 8, 9, 10, 11, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43,
         44, 45, 46, 47, 48, 49, 50, 51, 52, 57, 58, 59, 60, 67, 68, 69),
    25: (1, 2, 3, 4, 5, 6, 10, 11, 19, 20, 21, 22, 23, 24, 25, 26, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41,
         42, 43, 44, 45, 46, 47, 48, 49),
    27: (0, 1, 2, 3, 4, 5, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47,
         48),
}


def gate_of(world: int, slot: int) -> str | None:
    """The name of the in-level item of a level, or None."""
    for w, s, name in GATES:
        if w == world and s == slot:
            return name
    return None


CRYSTAL = "Crystal"
LOCATE_SPELL = "Garib Locate Spell"
EXTRA_LIFE = "Extra Life"
FULL_HEALTH = "Full Health"
FROG_TRAP = "Frog Trap"
STUN_TRAP = "Stun Trap"

FILLER = (EXTRA_LIFE, FULL_HEALTH)
TRAPS = (FROG_TRAP, STUN_TRAP)
DOOR_SLOTS = (1, 2, BOSS_SLOT)

ITEM_NAME_TO_ID: dict[str, int] = {}
for _w in range(len(WORLDS)):
    ITEM_NAME_TO_ID[key_name(_w)] = BASE_ID + 1 + _w            # 1 to 6
for _w in range(len(WORLDS)):
    for _n, _slot in enumerate(DOOR_SLOTS):
        ITEM_NAME_TO_ID[door_name(_w, _slot)] = BASE_ID + 10 + _w * 3 + _n  # 10 to 27
ITEM_NAME_TO_ID[CRYSTAL] = BASE_ID + 30
ITEM_NAME_TO_ID[LOCATE_SPELL] = BASE_ID + 31
ITEM_NAME_TO_ID[EXTRA_LIFE] = BASE_ID + 40
ITEM_NAME_TO_ID[FULL_HEALTH] = BASE_ID + 41
ITEM_NAME_TO_ID[FROG_TRAP] = BASE_ID + 50
ITEM_NAME_TO_ID[STUN_TRAP] = BASE_ID + 51
for _g, (_w, _slot, _name) in enumerate(GATES):
    ITEM_NAME_TO_ID[_name] = BASE_ID + 60 + _g  # 60 to 76

# The moves and ball forms that may be items, in the game's order (weemitt/src/game/g64ap.h, G64AP_MOVE_).
MOVES = ("Jump", "Double Jump", "Cartwheel", "Crawl", "Fist Slam", "Climb", "Push", "Throw", "Bounce", "Slap", "Roll",
         "Catch")
BALLS = ("Bowling Ball", "Ball Bearing", "Crystal Ball", "Power Ball")
MOVE_OPTIONS = tuple("shuffle_" + m.lower().replace(" ", "_") for m in MOVES)
# Items no level needs (the per-level study, docs/archipelago.md): useful, never progression.
UNNEEDED = ("Double Jump", "Cartwheel", "Crawl", "Climb", "Catch", "Roll", "Crystal Ball", "Power Ball")
for _m, _name in enumerate(MOVES):
    ITEM_NAME_TO_ID[_name] = BASE_ID + 80 + _m  # 80 to 91
for _b, _name in enumerate(BALLS):
    ITEM_NAME_TO_ID[_name] = BASE_ID + 100 + _b  # 100 to 103

CRYSTAL_COUNT = 7


# What each level's end and its garibs need from the moves and ball forms, by level bit. Each entry is a list of
# groups; every group must be met. A group lists choices; a choice is an item, or a tuple of items needed together.
# Fist Slam always needs Jump as well: the game allows a slam only from a jump. Only the study's certain and likely
# needs are here (docs/archipelago.md, "Moves and ball forms"). A need on an item that isn't shuffled always holds.
# A Bowling-only wall breaks reliably only for a slapped or thrown Bowling ball, so those need Throw or Slap too.
JUMP, FIST_SLAM = "Jump", "Fist Slam"
J, S, T, B, SL, P = JUMP, FIST_SLAM, "Throw", "Bounce", "Slap", "Push"
BOWL, BEAR = "Bowling Ball", "Ball Bearing"
NEEDS: dict[int, tuple[list, list]] = {
    # bit: (the end's needs, the every-garib needs)
    0: ([J, S], [J, S]),                                   # Atlantis 1: glove button 153 opens the doors
    1: ([J, (S, BOWL)], [J, S, BOWL, (T, SL)]),                     # Atlantis 2: slam the drain button, or sink a Bowling ball
    2: ([J], [J, (S, T)]),                                 # Atlantis 3
    3: ([J, S, (T, SL, B)], []),                           # Atlantis Boss: crab, fish, the whale hit
    4: ([J], [J]),                                         # Atlantis Bonus
    5: ([J, S, BEAR], [J, S, BEAR]),                       # Carnival 1: three stages, the crane's magnet
    6: ([J, S], [J, S, BOWL, (T, SL)]),                             # Carnival 2: button 181; the teeth break for Bowling
    7: ([J, S], [J, S]),                                   # Carnival 3: button 13
    8: ([(T, (B, SL))], []),                               # Carnival Boss: the nose about 125 up
    9: ([], []),                                           # Carnival Bonus: the cannon fires on A itself
    10: ([J, S, T, (BOWL, BEAR)], [J, S, T, (BOWL, BEAR)]),  # Pirates 1: sea buttons, target 31, button 101
    11: ([J], [J]),                                        # Pirates 2
    12: ([J], [J, S, BOWL, (T, SL)]),                               # Pirates 3: Bowling doors, button 142
    13: ([T], []),                                         # Pirates Boss: a fast loose ball
    14: ([S], [S]),                                        # Pirates Bonus: 8 barrels
    15: ([J, S, BOWL, (T, SL)], [J, S, BOWL, (T, SL)]),                      # Prehistoric 1: ice, teeth and walls
    16: ([J], [J, S]),                                     # Prehistoric 2
    17: ([J, S], [J, S]),                                  # Prehistoric 3: button 168
    18: ([], []),                                          # Prehistoric Boss: a big ball, Rubber works
    19: ([B], [B]),                                        # Prehistoric Bonus: the hop over the lava
    20: ([J, S, P], [J, S, P]),                            # Fear 1: button 23, push blocks
    21: ([J, (T, SL)], [J, P, (T, SL)]),                   # Fear 2: Fumble needs a ball attack; the bookcase
    22: ([J], [J]),                                        # Fear 3
    23: ([J, S], []),                                      # Fear Boss: raised platforms
    24: ([], []),                                          # Fear Bonus
    25: ([J, S], [J, S]),                                  # Space 1: glove button 137
    26: ([J], [J]),                                        # Space 2
    27: ([J], [J, S, (BEAR, T)]),                          # Space 3: glove button 71, slide blocks
    28: ([], []),                                          # Space Boss
    29: ([], []),                                          # Space Bonus
}


# The game's 12 warps, in the game's order (weemitt/src/game/g64ap.c, warpLevel). Each has the level bit, the area its
# pad is in and the area it arrives in. Area 0 is the level's main part, which its door leads to. The other areas
# can't be walked into from it. docs/archipelago.md, "Warps", says how sure each entry is.
WARPS = (
    (2, 0, 1),    # 0 Atlantis 3: into the secret room
    (2, 1, 0),    # 1 Atlantis 3: out of the secret room
    (6, 0, 0),    # 2 Carnival 2: the pad under the water
    (7, 1, 0),    # 3 Carnival 3: up from the pit
    (12, 0, 0),   # 4 Pirates 3: the short hop behind the Bowling door
    (12, 1, 0),   # 5 Pirates 3: up from the lower room, with the ball
    (12, 0, 1),   # 6 Pirates 3: down to the lower room
    (12, 1, 0),   # 7 Pirates 3: up from the lower room
    (22, 0, 1),   # 8 Fear 3: the teleport door past the spikes
    (25, 1, 0),   # 9 Space 1: back from the far side
    (25, 0, 1),   # 10 Space 1: out to the far side
    (27, 0, 1),   # 11 Space 3: up to the upper part, which holds the end
)
# A level's areas beyond its main part, from 1: the name, its garibs (from 0) and whether it holds the level's end.
WARP_AREAS: dict[int, tuple[tuple[str, frozenset[int], bool], ...]] = {
    2: (("Secret Room", frozenset(range(0, 8)), False),),
    7: (("Pit", frozenset((*range(8, 12), *range(17, 30))), False),),
    12: (("Secret Room", frozenset(range(4, 12)), False),),
    22: (("End Side", frozenset((*range(4, 10), *range(30, 41), *range(45, 53))), True),),
    25: (("Far Side", frozenset(range(0, 10)), False),),
    # Space 3: the large fan that also leads up starts from a button up there (puzzle 4, glove button 145), so on a
    # fresh visit only the warp reaches it. Its garibs are the ones at a height of 300 and up.
    27: (("Upper Part", frozenset((*range(0, 26), *range(36, 58))), True),),
}
# Areas a player can get into from another without a warp: the level bit, from, to. Carnival 3's pit is a drop.
WARP_WALKS = ((7, 0, 1),)
# With L-cancelling (the speedrun community's name for mashing L while rolling on the ball, which goes very fast),
# the main part reaches the secret rooms of Atlantis 3 and Pirates 3 without their warps. It needs the Roll move.
TRICK_WALKS = ((2, 0, 1), (12, 0, 1))
ROLL = "Roll"
# Warps whose pad stands behind its level's in-level item. The areas they lead to need no item of their own.
WARP_PAD_GATED = frozenset((8,))


def area_of_garib(bit: int, index: int) -> int:
    for n, (_name, garibs, _end) in enumerate(WARP_AREAS.get(bit, ()), 1):
        if index in garibs:
            return n
    return 0


def end_area(bit: int) -> int:
    for n, (_name, _garibs, end) in enumerate(WARP_AREAS.get(bit, ()), 1):
        if end:
            return n
    return 0


def area_name(bit: int, area: int) -> str:
    return f"{level_name(bit // 5, bit % 5)}: {WARP_AREAS[bit][area - 1][0]}"


def door_reach(links, entrances, walks=WARP_WALKS, worlds=None, pads=None):
    """With every item held, the areas and the level ends in reach. Only the wayrooms of these worlds (all when None)
    count. A wayroom's door opens once the levels behind the doors before it are done, and the bonus door once their
    garibs are all taken. A level's end may wait on a warp whose pad is in another level, so the doors' order
    matters."""
    areas_reached: set = set()
    done: set = set()
    grew = True
    while grew:
        grew = False
        for w in range(len(WORLDS)) if worlds is None else worlds:
            for slot in (*LEVEL_SLOTS, BOSS_SLOT, BONUS_SLOT):
                before = (0, 1, 2) if slot in (BOSS_SLOT, BONUS_SLOT) else tuple(range(slot))
                targets = [entrances[level_bit(w, n)] for n in before]
                if not all(t in done for t in targets):
                    continue
                if slot == BONUS_SLOT and not all((t, n) in areas_reached for t in targets
                                                  for n in range(1, len(WARP_AREAS.get(t, ())) + 1)
                                                  if WARP_AREAS[t][n - 1][1]):
                    continue
                main = (entrances[level_bit(w, slot)], 0)
                if main not in areas_reached:
                    areas_reached.add(main)
                    grew = True
        edges = [((bit, a), (bit, b)) for bit, a, b in walks]
        edges += [((WARPS[x][0], WARPS[x][1]), (WARPS[to][0], WARPS[to][2])) for x, to in enumerate(links)
                  if pads is None or WARPS[x][0] in pads]
        for source, target in edges:
            if source in areas_reached and target not in areas_reached:
                areas_reached.add(target)
                grew = True
        for bit in range(len(WORLDS) * 5):
            if bit not in done and (bit, end_area(bit)) in areas_reached:
                done.add(bit)
                grew = True
    return areas_reached, done


def warps_fit_doors(links, entrances, walks=WARP_WALKS) -> bool:
    """With every item held, can every level end and area be reached?"""
    areas_reached, done = door_reach(links, entrances, walks)
    return len(done) == len(WORLDS) * 5 and all(
        (bit, n) in areas_reached for bit, areas in WARP_AREAS.items() for n in range(1, len(areas) + 1))


def warps_fit_start(links, entrances, walks, world, doors=1) -> bool:
    """From the starting wayroom alone, are the ends of the levels behind its first doors (1 to 3) in reach? Only
    warps whose pads are in the levels behind its first three doors count: the start gives the moves those levels
    need, and no others. With the first door's end, the run's first checks are open and the next door opens."""
    bits = {entrances[level_bit(world, n)] for n in LEVEL_SLOTS}
    _areas, done = door_reach(links, entrances, walks, (world,), bits)
    return all(entrances[level_bit(world, n)] in done for n in range(doors))


def warps_reach_every_area(links, walks=WARP_WALKS) -> bool:
    """With warp w leading to the arrival point of warp links[w], can every area be reached from the main parts?"""
    reached = {(bit, 0) for bit, _pad, _arrival in WARPS}
    grew = True
    while grew:
        grew = False
        edges = [((bit, a), (bit, b)) for bit, a, b in walks]
        edges += [((WARPS[w][0], WARPS[w][1]), (WARPS[to][0], WARPS[to][2])) for w, to in enumerate(links)]
        for source, target in edges:
            if source in reached and target not in reached:
                reached.add(target)
                grew = True
    return all((bit, n) in reached for bit, areas in WARP_AREAS.items() for n in range(1, len(areas) + 1))
