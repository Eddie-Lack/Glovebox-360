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

    def generate_early(self) -> None:
        if self.options.garibsanity and not data.GARIB_COUNTS:
            raise OptionError(f"{self.player_name}: Garibsanity needs the garib counts, which are not in this "
                              f"version of Glover PC.")
        self.starting_world = self.options.starting_world.value

    def create_regions(self) -> None:
        hub = Region("Hub", self.player, self.multiworld)
        self.multiworld.regions.append(hub)
        door_keys = bool(self.options.door_keys)
        garibs = bool(self.options.garibsanity)

        for w, world_name in enumerate(data.WORLDS):
            key = data.key_name(w)
            wayroom = Region(f"{world_name} Wayroom", self.player, self.multiworld)
            self.multiworld.regions.append(wayroom)
            hub.connect(wayroom, f"{world_name} Portal", lambda state, k=key: state.has(k, self.player))

            for slot in (*data.LEVEL_SLOTS, data.BOSS_SLOT, data.BONUS_SLOT):
                region = Region(data.level_name(w, slot), self.player, self.multiworld)
                self.multiworld.regions.append(region)
                bit = data.level_bit(w, slot)
                self._add_location(region, data.end_name(w, slot), bit, data.KIND_END)
                if slot != data.BOSS_SLOT:
                    self._add_location(region, data.all_garibs_name(w, slot), bit, data.KIND_ALL_GARIBS)
                    if garibs:
                        for i in range(data.GARIB_COUNTS.get(bit, 0)):
                            self._add_location(region, data.garib_name(w, slot, i), bit, data.KIND_GARIB + i)
                wayroom.connect(region, f"{data.level_name(w, slot)} Door", self._door_rule(w, slot, door_keys))

        # The goal: the crystals placed in the cave.
        cave = Region("Cave", self.player, self.multiworld)
        self.multiworld.regions.append(cave)
        hub.connect(cave, "Cave Entrance")
        goal = GloverPCLocation(self.player, "Crystals Placed", None, cave)
        goal.place_locked_item(GloverPCItem("Victory", ItemClassification.progression, None, self.player))
        cave.locations.append(goal)

    def _add_location(self, region: Region, name: str, bit: int, kind: int) -> None:
        region.locations.append(GloverPCLocation(self.player, name, data.location_id(bit, kind), region))

    def _door_rule(self, w: int, slot: int, door_keys: bool):
        """The rule for a door in a world's wayroom.

        Level 1's door is always open. Without door keys, the game opens each later door after the one before it,
        so the door needs nothing more. The bonus door opens with every garib of the world's three levels, so it
        needs levels 2 and 3. With door keys, a door needs its key.
        """
        player = self.player
        if not door_keys or slot == 0:
            return None
        if slot == data.BONUS_SLOT:
            doors = [data.door_name(w, s) for s in (1, 2)]
            return lambda state: state.has_all(doors, player)
        door = data.door_name(w, slot)
        return lambda state: state.has(door, player)

    def create_item(self, name: str) -> GloverPCItem:
        return GloverPCItem(name, self._classification(name), data.ITEM_NAME_TO_ID[name], self.player)

    def _classification(self, name: str) -> ItemClassification:
        if name in data.FILLER:
            return ItemClassification.filler
        if name in data.TRAPS:
            return ItemClassification.trap
        if name == data.LOCATE_SPELL:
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
        slot_data = self.options.as_dict("crystals_needed", "door_keys", "garibsanity", "death_link")
        slot_data["starting_world"] = self.starting_world
        slot_data["slot_data_version"] = 1
        return slot_data
