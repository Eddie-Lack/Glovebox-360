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

# The number of garibs in each level, by bit. The numbers are facts about the
# game, counted from the player's own ROM by tools/ap_garibs. A level that is
# not listed has no garib locations yet, and Garibsanity cannot be used.
GARIB_COUNTS: dict[int, int] = {}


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
    return f"{level_name(world, slot)} Door"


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

CRYSTAL_COUNT = 7
