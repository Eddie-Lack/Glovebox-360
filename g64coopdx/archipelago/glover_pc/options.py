from dataclasses import dataclass

from Options import Choice, DeathLink, DefaultOnToggle, PerGameCommonOptions, Range, Toggle


class CrystalsNeeded(Range):
    """The number of crystals to place in the cave. Placing them finishes the run."""
    display_name = "Crystals Needed"
    range_start = 1
    range_end = 7
    default = 7


class StartingWorld(Choice):
    """The world whose key the player starts with. Archipelago's "random" picks one of the six."""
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
    """Every garib is a location: 1,496 more. A garib you take then stays taken when you come back to its level."""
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


class ShuffleJump(Toggle):
    """Jump is an item. The glove can't jump until it arrives."""
    display_name = "Shuffle Jump"


class ShuffleDoubleJump(Toggle):
    """Double Jump is an item. The glove can't double jump until it arrives."""
    display_name = "Shuffle Double Jump"


class ShuffleCartwheel(Toggle):
    """Cartwheel is an item. The glove can't cartwheel until it arrives."""
    display_name = "Shuffle Cartwheel"


class ShuffleCrawl(Toggle):
    """Crawl is an item. The glove can't crawl until it arrives."""
    display_name = "Shuffle Crawl"


class ShuffleFistSlam(Toggle):
    """Fist Slam is an item. The glove can't fist slam until it arrives."""
    display_name = "Shuffle Fist Slam"


class ShuffleClimb(Toggle):
    """Climb is an item. The glove can't climb until it arrives."""
    display_name = "Shuffle Climb"


class ShufflePush(Toggle):
    """Push is an item. The glove can't push until it arrives."""
    display_name = "Shuffle Push"


class ShuffleThrow(Toggle):
    """Throw is an item. The glove can't throw until it arrives."""
    display_name = "Shuffle Throw"


class ShuffleBounce(Toggle):
    """Bounce is an item. The glove can't bounce until it arrives."""
    display_name = "Shuffle Bounce"


class ShuffleSlap(Toggle):
    """Slap is an item. The glove can't slap until it arrives."""
    display_name = "Shuffle Slap"


class ShuffleRoll(Toggle):
    """Roll is an item. The glove can't roll until it arrives."""
    display_name = "Shuffle Roll"


class ShuffleCatch(Toggle):
    """Catch is an item. The glove can't catch until it arrives."""
    display_name = "Shuffle Catch"


class BallForms(DefaultOnToggle):
    """The Bowling Ball, Ball Bearing and Crystal Ball are items. R skips a form until its item arrives."""
    display_name = "Ball Forms"


class PowerBall(DefaultOnToggle):
    """With Ball Forms, the Power Ball is an item too. Once it arrives, R gives it after the Crystal Ball."""
    display_name = "Power Ball"


class WarpRandomizer(Choice):
    """The 12 warps inside levels lead to other warps' arrival points, in the same level or another. "decoupled": each
    warp's target is drawn on its own. "coupled": warps are linked in twos, each leading to where the other arrived.
    A garib you take then stays taken when you come back to its level."""
    display_name = "Warp Randomizer"
    option_off = 0
    option_decoupled = 1
    option_coupled = 2
    default = 0


class LCancelling(Toggle):
    """The logic may expect L-cancelling: mashing L while rolling on the ball, which goes very fast. With the Warp
    Randomizer, it then counts on reaching the secret rooms of Atlantis 3 and Pirates 3 without their warps."""
    display_name = "L-Cancelling"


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
    warp_randomizer: WarpRandomizer
    l_cancelling: LCancelling
    shuffle_jump: ShuffleJump
    shuffle_double_jump: ShuffleDoubleJump
    shuffle_cartwheel: ShuffleCartwheel
    shuffle_crawl: ShuffleCrawl
    shuffle_fist_slam: ShuffleFistSlam
    shuffle_climb: ShuffleClimb
    shuffle_push: ShufflePush
    shuffle_throw: ShuffleThrow
    shuffle_bounce: ShuffleBounce
    shuffle_slap: ShuffleSlap
    shuffle_roll: ShuffleRoll
    shuffle_catch: ShuffleCatch
    ball_forms: BallForms
    power_ball: PowerBall
    trap_percentage: TrapPercentage
    death_link: DeathLink
