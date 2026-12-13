"""Glover PC: Glover (N64, USA) played in g64coopdx, the PC program."""

from typing import Any

from BaseClasses import Item, ItemClassification, Location, Region, Tutorial
from Options import OptionError
from worlds.AutoWorld import WebWorld, World

from . import data
from .options import GloverPCOptions


class GloverPCItem(Item):
    game = "Glover PC"


class GloverPCLocation(Location):
    game = "Glover PC"


class GloverPCWeb(WebWorld):
    theme = "grass"
    tutorials = [Tutorial(
        "Setup Guide",
        "How to set up Glover PC for Archipelago.",
        "English",
        "setup_en.md",
        "setup/en",
        ["g64coopdx"],
    )]


class GloverPCWorld(World):
    """Glover is a 3D platform game. A magic glove rolls, bounces and throws a ball through six worlds to bring back
    the crystals of a castle. Glover PC is the game played in g64coopdx, the PC program."""

    game = "Glover PC"
    web = GloverPCWeb()
    options_dataclass = GloverPCOptions
    options: GloverPCOptions
    item_name_to_id = data.ITEM_NAME_TO_ID
    location_name_to_id = data.LOCATION_NAME_TO_ID
    origin_region_name = "Hub"
    required_client_version = (0, 6, 7)

    starting_world: int
    portals: list[int]    # the world behind each hub portal
    entrances: list[int]  # the level bit behind each level bit's entrance
    moves: list[str]      # the moves that are items
    balls: list[str]      # the ball forms that are items

    def generate_early(self) -> None:
        if self.options.door_keys and self.options.level_gates and not self.options.garibsanity:
            # 47 of the 54 items would open the way, with 2 checks behind each: no fill fits them.
            raise OptionError(f"{self.player_name}: Door Keys and Level Gates together need Garibsanity.")
        self.starting_world = self.options.starting_world.value
        # The moves' and forms' logic waits for the per-level study's checks in the game.
        if any(getattr(self.options, key) for key in data.MOVE_OPTIONS) or self.options.ball_forms:
            raise OptionError(f"{self.player_name}: the move and ball form options have no logic yet.")
        self.moves = [m for m, key in zip(data.MOVES, data.MOVE_OPTIONS) if getattr(self.options, key)]
        self.balls = list(data.BALLS[:3]) if self.options.ball_forms else []
        if self.options.ball_forms and self.options.power_ball:
            self.balls.append(data.BALLS[3])
        if data.MOVES[0] in self.moves:
            # Almost every level needs Jump: it goes within the first checks.
            self.multiworld.early_items[self.player][data.MOVES[0]] = 1
        self.portals = list(range(len(data.WORLDS)))
        self.entrances = list(range(len(data.WORLDS) * 5))
        er = self.options.entrance_randomizer
        slots = (*data.LEVEL_SLOTS, data.BOSS_SLOT, data.BONUS_SLOT) if self.options.shuffle_bosses_and_bonus \
            else data.LEVEL_SLOTS
        if er == er.option_world_portals:
            self.random.shuffle(self.portals)
        elif er == er.option_levels_within_worlds:
            for w in range(len(data.WORLDS)):
                bits = [data.level_bit(w, s) for s in slots]
                moved = bits[:]
                self.random.shuffle(moved)
                for b, t in zip(bits, moved):
                    self.entrances[b] = t
        elif er == er.option_levels_across_worlds:
            bits = [data.level_bit(w, s) for w in range(len(data.WORLDS)) for s in slots]
            moved = bits[:]
            self.random.shuffle(moved)
            for b, t in zip(bits, moved):
                self.entrances[b] = t

    def create_regions(self) -> None:
        hub = Region("Hub", self.player, self.multiworld)
        self.multiworld.regions.append(hub)
        door_keys = bool(self.options.door_keys)
        garibs = bool(self.options.garibsanity)

        levels: dict[int, Region] = {}
        for w in range(len(data.WORLDS)):
            for slot in (*data.LEVEL_SLOTS, data.BOSS_SLOT, data.BONUS_SLOT):
                region = Region(data.level_name(w, slot), self.player, self.multiworld)
                self.multiworld.regions.append(region)
                bit = data.level_bit(w, slot)
                levels[bit] = region
                gate = self._gate_of_bit(bit)
                past = set(data.GATE_GARIBS.get(bit, ())) if gate else set()
                # A level's end, and its every-garib record (which the game sets on the end screen), need the gate.
                self._add_location(region, data.end_name(w, slot), bit, data.KIND_END, gate)
                if slot != data.BOSS_SLOT:
                    self._add_location(region, data.all_garibs_name(w, slot), bit, data.KIND_ALL_GARIBS, gate)
                    if garibs:
                        for i in range(data.GARIB_COUNTS.get(bit, 0)):
                            self._add_location(region, data.garib_name(w, slot, i), bit, data.KIND_GARIB + i,
                                               gate if i in past else None)

        # Each wayroom is named for the world it belongs to. Hub portal p, opened by key p, leads to the wayroom of
        # world portals[p]. Door n of world w's wayroom leads to the level at entrances[w * 5 + n].
        wayrooms = []
        for w, world_name in enumerate(data.WORLDS):
            wayroom = Region(f"{world_name} Wayroom", self.player, self.multiworld)
            self.multiworld.regions.append(wayroom)
            wayrooms.append(wayroom)
        for p, world_name in enumerate(data.WORLDS):
            key = data.key_name(p)
            hub.connect(wayrooms[self.portals[p]], f"{world_name} Portal", lambda state, k=key: state.has(k, self.player))
        for w in range(len(data.WORLDS)):
            for slot in (*data.LEVEL_SLOTS, data.BOSS_SLOT, data.BONUS_SLOT):
                wayrooms[w].connect(levels[self.entrances[data.level_bit(w, slot)]],
                                    f"{data.level_name(w, slot)} Door", self._door_rule(w, slot, door_keys))

        # The goal: the crystals placed in the cave.
        cave = Region("Cave", self.player, self.multiworld)
        self.multiworld.regions.append(cave)
        hub.connect(cave, "Cave Entrance")
        goal = GloverPCLocation(self.player, "Crystals Placed", None, cave)
        goal.place_locked_item(GloverPCItem("Victory", ItemClassification.progression, None, self.player))
        cave.locations.append(goal)

    def _gate(self, w: int, slot: int) -> str | None:
        """The in-level item that the end of the level behind door (w, slot) needs, or None."""
        return self._gate_of_bit(self.entrances[data.level_bit(w, slot)])

    def _gate_of_bit(self, bit: int) -> str | None:
        """The in-level item the end of the level at a bit needs, or None."""
        return data.gate_of(bit // 5, bit % 5) if self.options.level_gates else None

    def _add_location(self, region: Region, name: str, bit: int, kind: int, gate: str | None = None) -> None:
        location = GloverPCLocation(self.player, name, data.location_id(bit, kind), region)
        if gate:
            player = self.player
            location.access_rule = lambda state, g=gate: state.has(g, player)
        region.locations.append(location)

    def _door_rule(self, w: int, slot: int, door_keys: bool):
        """The rule for a door in a world's wayroom.

        Level 1's door is always open. Without door keys, the game opens each later door once the level before it is
        done, so a door needs the in-level items of the levels before it. The bonus door opens with every garib of
        the world's three levels, so it needs all three levels and their in-level items. With door keys, a door
        needs its key, and the bonus door needs the keys of levels 2 and 3 as well.
        """
        player = self.player
        if slot == 0:
            return None
        needs: list[str] = []
        before = (0, 1, 2) if slot in (data.BOSS_SLOT, data.BONUS_SLOT) else tuple(range(slot))
        if slot == data.BONUS_SLOT:
            before = (0, 1, 2)
        if door_keys:
            if slot == data.BONUS_SLOT:
                needs += [data.door_name(w, s) for s in (1, 2)]
                needs += [g for g in (self._gate(w, s) for s in before) if g]
            else:
                needs.append(data.door_name(w, slot))
        else:
            needs += [g for g in (self._gate(w, s) for s in before) if g]
        if not needs:
            return None
        return lambda state: state.has_all(needs, player)

    def create_item(self, name: str) -> GloverPCItem:
        return GloverPCItem(name, self._classification(name), data.ITEM_NAME_TO_ID[name], self.player)

    def _classification(self, name: str) -> ItemClassification:
        if name in data.FILLER:
            return ItemClassification.filler
        if name in data.TRAPS:
            return ItemClassification.trap
        if name == data.LOCATE_SPELL or name in data.UNNEEDED:
            return ItemClassification.useful
        return ItemClassification.progression

    def create_items(self) -> None:
        self.multiworld.push_precollected(self.create_item(data.key_name(self.starting_world)))
        pool = [self.create_item(data.key_name(w)) for w in range(len(data.WORLDS)) if w != self.starting_world]
        pool += [self.create_item(data.CRYSTAL) for _ in range(data.CRYSTAL_COUNT)]
        pool.append(self.create_item(data.LOCATE_SPELL))
        if self.options.door_keys:
            pool += [self.create_item(data.door_name(w, s))
                     for w in range(len(data.WORLDS)) for s in data.DOOR_SLOTS]
        if self.options.level_gates:
            # The starting world's level 1 gate comes with its key: the run then has checks open at its start.
            start_gate = self._gate(self.portals[self.starting_world], 0)
            if start_gate:
                self.multiworld.push_precollected(self.create_item(start_gate))
            pool += [self.create_item(name) for _w, _s, name in data.GATES if name != start_gate]
        pool += [self.create_item(name) for name in (*self.moves, *self.balls)]
        unfilled = len(self.multiworld.get_unfilled_locations(self.player))
        pool += [self.create_item(self.get_filler_item_name()) for _ in range(unfilled - len(pool))]
        self.multiworld.itempool += pool

    def get_filler_item_name(self) -> str:
        if self.random.randrange(100) < self.options.trap_percentage.value:
            return self.random.choice(data.TRAPS)
        return self.random.choice(data.FILLER)

    def set_rules(self) -> None:
        needed = self.options.crystals_needed.value
        player = self.player
        goal = self.get_location("Crystals Placed")
        goal.access_rule = lambda state: state.has(data.CRYSTAL, player, needed)
        self.multiworld.completion_condition[player] = lambda state: state.has("Victory", player)

    def fill_slot_data(self) -> dict[str, Any]:
        slot_data = self.options.as_dict("crystals_needed", "door_keys", "garibsanity", "death_link", "level_gates")
        slot_data["starting_world"] = self.starting_world
        slot_data["moves"] = sum(1 << data.MOVES.index(m) for m in self.moves)
        slot_data["ball_forms"] = int(bool(self.options.ball_forms))
        slot_data["power_ball"] = int(bool(self.options.ball_forms and self.options.power_ball))
        if self.options.entrance_randomizer:
            slot_data["portals"] = self.portals
            slot_data["entrances"] = self.entrances
        slot_data["slot_data_version"] = 1
        return slot_data
