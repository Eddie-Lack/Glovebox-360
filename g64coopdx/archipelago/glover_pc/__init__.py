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
    warps: list[int]      # the warp whose arrival point each warp leads to
    walks: tuple          # the ways between a level's areas without a warp
    moves: list[str]      # the moves that are items
    balls: list[str]      # the ball forms that are items
    shuffled: set[str]    # both

    def generate_early(self) -> None:
        if self.options.door_keys and self.options.level_gates and not self.options.garibsanity:
            # 47 of the 54 items would open the way, with 2 checks behind each: no fill fits them.
            raise OptionError(f"{self.player_name}: Door Keys and Level Gates together need Garibsanity.")
        self.starting_world = self.options.starting_world.value
        needed = [m for m in data.MOVES if m not in data.UNNEEDED and m != data.JUMP
                  and getattr(self.options, data.MOVE_OPTIONS[data.MOVES.index(m)])]
        if self.options.door_keys and len(needed) >= 3 and not self.options.garibsanity:
            # Door keys and three of the moves the levels need leave too few checks for the items.
            raise OptionError(f"{self.player_name}: Door Keys and three or more of Fist Slam, Push, Throw, Bounce "
                              "and Slap need Garibsanity.")
        self.moves = [m for m, key in zip(data.MOVES, data.MOVE_OPTIONS) if getattr(self.options, key)]
        self.balls = list(data.BALLS[:3]) if self.options.ball_forms else []
        if self.options.ball_forms and self.options.power_ball:
            self.balls.append(data.BALLS[3])
        self.shuffled = set(self.moves) | set(self.balls)
        if data.JUMP in self.moves and not any(
                self.multiworld.game[p] != self.game or not self.multiworld.worlds[p].options.shuffle_jump
                for p in self.multiworld.player_ids):
            # Every level's first check needs Jump, so Glover PC games that all shuffle it have no place to put it.
            raise OptionError(f"{self.player_name}: Shuffle Jump needs a game in the multiworld that doesn't shuffle Jump.")
        if data.MOVES[0] in self.moves:
            # Almost every level needs Jump: it goes within the first checks.
            self.multiworld.early_items[self.player][data.MOVES[0]] = 1
        self.portals = list(range(len(data.WORLDS)))
        self.walks = data.WARP_WALKS + (data.TRICK_WALKS if self.options.l_cancelling else ())
        self.warps = list(range(len(data.WARPS)))
        # The entrances, then the warps. Some entrances leave no warp links that fit (a level whose end only a warp
        # reaches, behind the starting wayroom's first door): the entrances are then drawn again.
        for _ in range(100):
            self._draw_entrances()
            if self._draw_warps():
                break
        else:
            raise OptionError(f"{self.player_name}: no warp links found.")

    def _draw_entrances(self) -> None:
        self.entrances = list(range(len(data.WORLDS) * 5))
        er = self.options.entrance_randomizer
        slots = (*data.LEVEL_SLOTS, data.BOSS_SLOT, data.BONUS_SLOT) if self.options.shuffle_bosses_and_bonus \
            else data.LEVEL_SLOTS
        if er == er.option_world_portals:
            self.portals = list(range(len(data.WORLDS)))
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

    def _draw_warps(self) -> bool:
        wr = self.options.warp_randomizer
        if not wr:
            return True
        # Draw until every area has a way in, the doors' order leaves every level in reach, and the level behind the
        # starting wayroom's first door can be finished from there.
        for attempt in range(200):
            # The first half asks that all three of the starting wayroom's levels can be finished from there; the
            # second half, only the first door's.
            doors = 3 if attempt < 100 else 1
            order = list(range(len(data.WARPS)))
            self.random.shuffle(order)
            if wr == wr.option_coupled:
                links = list(range(len(order)))
                for a, b in zip(order[0::2], order[1::2]):
                    links[a], links[b] = b, a
            else:
                links = order
            if data.warps_fit_doors(links, self.entrances, self.walks) and \
                    data.warps_fit_start(links, self.entrances, self.walks, self.portals[self.starting_world], doors):
                self.warps = links
                return True
        return False

    def create_regions(self) -> None:
        hub = Region("Hub", self.player, self.multiworld)
        self.multiworld.regions.append(hub)
        door_keys = bool(self.options.door_keys)
        garibs = bool(self.options.garibsanity)

        levels: dict[int, Region] = {}
        areas: dict[tuple[int, int], Region] = {}
        warps_on = bool(self.options.warp_randomizer)
        for w in range(len(data.WORLDS)):
            for slot in (*data.LEVEL_SLOTS, data.BOSS_SLOT, data.BONUS_SLOT):
                region = Region(data.level_name(w, slot), self.player, self.multiworld)
                self.multiworld.regions.append(region)
                bit = data.level_bit(w, slot)
                levels[bit] = areas[bit, 0] = region
                if warps_on:
                    # A level's closed-off areas are regions of their own. Reaching one is an event, which the
                    # level's every-garib check and the doors after it ask for.
                    for n in range(1, len(data.WARP_AREAS.get(bit, ())) + 1):
                        name = data.area_name(bit, n)
                        area = Region(name, self.player, self.multiworld)
                        self.multiworld.regions.append(area)
                        areas[bit, n] = area
                        event = GloverPCLocation(self.player, f"{name} Reached", None, area)
                        event.place_locked_item(GloverPCItem(f"{name} Reached", ItemClassification.progression, None,
                                                             self.player))
                        area.locations.append(event)
                gate = self._gate_of_bit(bit)
                past = set(data.GATE_GARIBS.get(bit, ())) if gate else set()
                # A level's end, and its every-garib record (which the game sets on the end screen), need the gate.
                end_region = areas[bit, data.end_area(bit) if warps_on else 0]
                self._add_location(end_region, data.end_name(w, slot), bit, data.KIND_END, self._needs(bit, True))
                if slot != data.BOSS_SLOT:
                    self._add_location(end_region, data.all_garibs_name(w, slot), bit, data.KIND_ALL_GARIBS,
                                       self._needs(bit, True, True))
                    if garibs:
                        for i in range(data.GARIB_COUNTS.get(bit, 0)):
                            n = data.area_of_garib(bit, i) if warps_on else 0
                            self._add_location(areas[bit, n], data.garib_name(w, slot, i), bit, data.KIND_GARIB + i,
                                               self._needs(bit, i in past and not self._area_past_gate(bit, n), True,
                                                           False))
        if warps_on:
            for bit, a, b in data.WARP_WALKS:
                areas[bit, a].connect(areas[bit, b], f"{data.level_name(bit // 5, bit % 5)} Drop",
                                      self._rule(list(data.NEEDS[bit][0])))
            for bit, a, b in (data.TRICK_WALKS if self.options.l_cancelling else ()):
                areas[bit, a].connect(areas[bit, b], f"{data.level_name(bit // 5, bit % 5)} L-Cancel",
                                      self._rule([data.ROLL]))
            for warp, to in enumerate(self.warps):
                bit, pad, _arrival = data.WARPS[warp]
                target = areas[data.WARPS[to][0], data.WARPS[to][2]]
                # A pad in the level's main part needs what the level's way needs, and its in-level item when it
                # stands behind it. A pad in a closed-off area is right there.
                groups: list = []
                if pad == 0:
                    groups += data.NEEDS[bit][0]
                    if warp in data.WARP_PAD_GATED and self._gate_of_bit(bit):
                        groups.append(self._gate_of_bit(bit))
                areas[bit, pad].connect(target, f"Warp {warp + 1}", self._rule(groups))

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

    def _needs(self, bit: int, gated: bool, garibs: bool = False, end: bool = True) -> list:
        """The groups a location at a level bit needs: its gate, and the moves and forms of its end and its garibs.

        A group is an item, or a tuple of choices; a choice is an item, or a tuple of items needed together. The
        every-garib record comes on the end screen, so it needs the end as well.
        """
        groups: list = []
        warps_on = bool(self.options.warp_randomizer)
        gate = self._gate_of_bit(bit) if gated else None
        # With warps linked, an end in a closed-off area needs that area, not the item that guards its own warp.
        if gate and not (warps_on and end and self._area_past_gate(bit, data.end_area(bit))):
            groups.append(gate)
        end_needs, garib_needs = data.NEEDS[bit]
        if end:
            groups += end_needs
            if warps_on and data.end_area(bit):
                groups.append(f"{data.area_name(bit, data.end_area(bit))} Reached")
        if garibs:
            groups += garib_needs
            if warps_on and end:
                # The every-garib check: each area that holds garibs, over any number of visits.
                groups += [f"{data.area_name(bit, n)} Reached"
                           for n, (_name, held, _end) in enumerate(data.WARP_AREAS.get(bit, ()), 1) if held]
        return groups

    def _area_past_gate(self, bit: int, area: int) -> bool:
        """Is this area reached by a warp whose pad stands behind the level's in-level item?"""
        return area > 0 and any(w in data.WARP_PAD_GATED and data.WARPS[w][0] == bit and data.WARPS[w][2] == area
                                for w in range(len(data.WARPS)))

    def _met(self, state, groups: list) -> bool:
        player = self.player
        shuffled = self.shuffled

        def has(item: str) -> bool:
            if item == data.FIST_SLAM and not has(data.JUMP):
                return False
            if item in data.MOVES or item in data.BALLS:
                return item not in shuffled or state.has(item, player)
            return state.has(item, player)

        def choice(c) -> bool:
            return all(has(i) for i in c) if isinstance(c, tuple) else has(c)

        return all(any(choice(c) for c in g) if isinstance(g, tuple) else has(g) for g in groups)

    def _start_moves(self) -> list[str]:
        """The shuffled moves and forms the ends of the starting wayroom's three levels need, other than Jump. They
        come with the starting key, as those levels' in-level items do. Of two choices, the first is given."""
        given: list[str] = []
        groups = [g for n in data.LEVEL_SLOTS
                  for g in data.NEEDS[self.entrances[data.level_bit(self.portals[self.starting_world], n)]][0]]
        for group in groups:
            choice = group[0] if isinstance(group, tuple) else group
            for name in (choice if isinstance(choice, tuple) else (choice,)):
                if name in self.shuffled and name != data.JUMP and name not in given:
                    given.append(name)
        return given

    def _rule(self, groups: list):
        if not groups:
            return None
        return lambda state: self._met(state, groups)

    def _add_location(self, region: Region, name: str, bit: int, kind: int, groups: list) -> None:
        location = GloverPCLocation(self.player, name, data.location_id(bit, kind), region)
        rule = self._rule(groups)
        if rule:
            location.access_rule = rule
        region.locations.append(location)

    def _door_rule(self, w: int, slot: int, door_keys: bool):
        """The rule for a door in a world's wayroom.

        Level 1's door is always open. Without door keys, the game opens each later door once the level behind the
        door before it is done, so a door needs the ends of the levels behind the doors before it. The bonus door
        opens with every garib of the levels behind the first three doors, so it needs all of those. With door keys,
        a door needs its key, and the bonus door needs the keys of levels 2 and 3 and those garibs as well.
        """
        if slot == 0:
            return None
        groups: list = []
        bonus = slot == data.BONUS_SLOT
        before = (0, 1, 2) if slot in (data.BOSS_SLOT, data.BONUS_SLOT) else tuple(range(slot))
        if door_keys:
            if bonus:
                groups += [data.door_name(w, s) for s in (1, 2)]
            else:
                groups.append(data.door_name(w, slot))
        if bonus or not door_keys:
            for s in before:
                target = self.entrances[data.level_bit(w, s)]
                groups += self._needs(target, True, bonus and target % 5 != data.BOSS_SLOT)
        return self._rule(groups)

    def create_item(self, name: str) -> GloverPCItem:
        return GloverPCItem(name, self._classification(name), data.ITEM_NAME_TO_ID[name], self.player)

    def _classification(self, name: str) -> ItemClassification:
        if name in data.FILLER:
            return ItemClassification.filler
        if name in data.TRAPS:
            return ItemClassification.trap
        # With L-cancelling and linked warps, Roll opens two secret rooms.
        if name == data.ROLL and self.options.l_cancelling and self.options.warp_randomizer:
            return ItemClassification.progression
        if name == data.LOCATE_SPELL or name in data.UNNEEDED:
            return ItemClassification.useful
        return ItemClassification.progression

    def create_items(self) -> None:
        self.multiworld.push_precollected(self.create_item(data.key_name(self.starting_world)))
        pool = [self.create_item(data.key_name(w)) for w in range(len(data.WORLDS)) if w != self.starting_world]
        pool += [self.create_item(data.CRYSTAL) for _ in range(data.CRYSTAL_COUNT)]
        pool.append(self.create_item(data.LOCATE_SPELL))
        if self.options.door_keys:
            # The starting wayroom's level 2 key comes with its world's key.
            start_door = data.door_name(self.portals[self.starting_world], 1)
            self.multiworld.push_precollected(self.create_item(start_door))
            pool += [self.create_item(data.door_name(w, s))
                     for w in range(len(data.WORLDS)) for s in data.DOOR_SLOTS if data.door_name(w, s) != start_door]
        if self.options.level_gates:
            # The starting world's level 1 gate comes with its key: the run then has checks open at its start.
            # The starting wayroom's three level items come with its key: the run then has checks open at its start.
            start_gates = [g for g in (self._gate(self.portals[self.starting_world], n) for n in data.LEVEL_SLOTS) if g]
            for name in start_gates:
                self.multiworld.push_precollected(self.create_item(name))
            pool += [self.create_item(name) for _w, _s, name in data.GATES if name not in start_gates]
        start_moves = self._start_moves()
        for name in start_moves:
            self.multiworld.push_precollected(self.create_item(name))
        pool += [self.create_item(name) for name in (*self.moves, *self.balls) if name not in start_moves]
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
        if self.options.warp_randomizer:
            slot_data["warps"] = self.warps
        if self.options.entrance_randomizer:
            slot_data["portals"] = self.portals
            slot_data["entrances"] = self.entrances
        slot_data["slot_data_version"] = 1
        return slot_data
