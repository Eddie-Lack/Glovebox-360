from dataclasses import dataclass

from Options import Choice, DeathLink, DefaultOnToggle, PerGameCommonOptions, Range, Toggle


class CrystalsNeeded(Range):
    """The number of crystals to place in the cave. Placing them finishes the run."""
    display_name = "Crystals Needed"
    range_start = 1
    range_end = 7
    default = 7


class StartingWorld(Choice):
    """The world whose key the player starts with. "random" picks one."""
    display_name = "Starting World"
    option_atlantis = 0
    option_carnival = 1
    option_pirates = 2
    option_prehistoric = 3
    option_fear = 4
    option_space = 5
    default = 0


class DoorKeys(Toggle):
    """Each world's level 2, level 3 and boss doors open with keys of their own. Without this option, the doors open
    in the game's order. With Level Gates as well, it needs Garibsanity."""
    display_name = "Door Keys"


class LevelGates(DefaultOnToggle):
    """Seventeen levels hold back a puzzle near their end until its item arrives, such as Fear 1 Drawbridge."""
    display_name = "Level Gates"


class Garibsanity(Toggle):
    """Every garib is a location."""
    display_name = "Garibsanity"


class EntranceRandomizer(Choice):
    """Moves where entrances lead. "world_portals": each hub portal leads to another world's wayroom.
    "levels_within_worlds": each wayroom door leads to another level of the same world. "levels_across_worlds": each
    wayroom door leads to any world's level. A level's end leads to the level behind the next door."""
    display_name = "Entrance Randomizer"
    option_off = 0
    option_world_portals = 1
    option_levels_within_worlds = 2
    option_levels_across_worlds = 3
    default = 0


class ShuffleBossesAndBonus(Toggle):
    """With the levels' entrances moved, the bosses and bonus levels move with them."""
    display_name = "Shuffle Bosses and Bonus Levels"


class TrapPercentage(Range):
    """The share of the filler items that are traps, in percent."""
    display_name = "Trap Percentage"
    range_start = 0
    range_end = 100
    default = 0


@dataclass
class GloverPCOptions(PerGameCommonOptions):
    crystals_needed: CrystalsNeeded
    starting_world: StartingWorld
    door_keys: DoorKeys
    level_gates: LevelGates
    garibsanity: Garibsanity
    entrance_randomizer: EntranceRandomizer
    shuffle_bosses_and_bonus: ShuffleBossesAndBonus
    trap_percentage: TrapPercentage
    death_link: DeathLink
