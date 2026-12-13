from .. import data
from .bases import GloverPCTestBase


class TestDefault(GloverPCTestBase):
    options = {"starting_world": "atlantis", "level_gates": False}

    def test_location_count(self) -> None:
        # 18 level ends, 18 all-garibs, 6 bosses, 6 bonus ends, 6 bonus all-garibs, and the goal.
        self.assertEqual(len(self.multiworld.get_locations(self.player)), 55)

    def test_starting_key(self) -> None:
        self.assertTrue(self.can_reach_location("Atlantis 1: End"))
        self.assertFalse(self.can_reach_location("Carnival 1: End"))
        self.collect_by_name("Carnival Key")
        self.assertTrue(self.can_reach_location("Carnival Boss Beaten"))

    def test_doors_open_in_order(self) -> None:
        self.assertTrue(self.can_reach_location("Atlantis Boss Beaten"))
        self.assertTrue(self.can_reach_location("Atlantis Bonus: All Garibs"))

    def test_goal_needs_crystals(self) -> None:
        self.assertBeatable(False)
        self.collect_by_name(data.CRYSTAL)
        self.assertBeatable(True)


class TestFewerCrystals(GloverPCTestBase):
    options = {"crystals_needed": 3}

    def test_goal_needs_three(self) -> None:
        crystals = self.get_items_by_name(data.CRYSTAL)
        self.assertEqual(len(crystals), 7)
        self.collect(crystals[:2])
        self.assertBeatable(False)
        self.collect(crystals[2:3])
        self.assertBeatable(True)


class TestDoorKeys(GloverPCTestBase):
    options = {"door_keys": True, "starting_world": "pirates", "level_gates": False}

    def test_doors_need_keys(self) -> None:
        self.assertTrue(self.can_reach_location("Pirates 1: End"))
        self.assertFalse(self.can_reach_location("Pirates 2: End"))
        self.assertFalse(self.can_reach_location("Pirates Boss Beaten"))
        self.assertFalse(self.can_reach_location("Pirates Bonus: End"))
        self.collect_by_name("Pirates 2")
        self.assertTrue(self.can_reach_location("Pirates 2: End"))
        self.assertFalse(self.can_reach_location("Pirates Bonus: End"))
        self.collect_by_name("Pirates 3")
        self.assertTrue(self.can_reach_location("Pirates Bonus: End"))
        self.collect_by_name("Pirates Boss")
        self.assertTrue(self.can_reach_location("Pirates Boss Beaten"))


class TestRandomStart(GloverPCTestBase):
    options = {"starting_world": "random", "trap_percentage": 100}

    def test_one_key_precollected(self) -> None:
        keys = [item.name for item in self.multiworld.precollected_items[self.player] if item.name.endswith(" Key")]
        self.assertEqual(len(keys), 1)
        self.assertIn(keys[0], [data.key_name(w) for w in range(len(data.WORLDS))])

    def test_filler_is_traps(self) -> None:
        filler = [item for item in self.multiworld.itempool if item.player == self.player and item.name in data.FILLER]
        self.assertEqual(filler, [])


class TestNames(GloverPCTestBase):
    def test_door_keys_are_named_after_their_levels(self) -> None:
        self.assertEqual(data.ITEM_NAME_TO_ID["Carnival 3"], data.BASE_ID + 10 + 1 * 3 + 1)
        self.assertEqual(data.ITEM_NAME_TO_ID["Fear Boss"], data.BASE_ID + 10 + 4 * 3 + 2)
        self.assertNotIn("Fear 1", data.ITEM_NAME_TO_ID)


class TestIds(GloverPCTestBase):
    def test_ids_follow_the_formula(self) -> None:
        self.assertEqual(data.LOCATION_NAME_TO_ID["Atlantis 1: End"], data.BASE_ID)
        self.assertEqual(data.LOCATION_NAME_TO_ID["Space Bonus: All Garibs"], data.BASE_ID + 29 * 1000 + 1)
        self.assertEqual(data.LOCATION_NAME_TO_ID["Fear Boss Beaten"], data.BASE_ID + 23 * 1000)

    def test_move_and_ball_ids_match_the_client(self) -> None:
        # src/archipelago/approto.h: AP_ITEM_MOVE_FIRST 80, AP_ITEM_BALL_FIRST 100.
        self.assertEqual(data.ITEM_NAME_TO_ID["Jump"], data.BASE_ID + 80)
        self.assertEqual(data.ITEM_NAME_TO_ID["Catch"], data.BASE_ID + 91)
        self.assertEqual(data.ITEM_NAME_TO_ID["Bowling Ball"], data.BASE_ID + 100)
        self.assertEqual(data.ITEM_NAME_TO_ID["Power Ball"], data.BASE_ID + 103)


class TestGaribsanity(GloverPCTestBase):
    options = {"garibsanity": True}

    def test_location_count(self) -> None:
        self.assertEqual(sum(data.GARIB_COUNTS.values()), 1496)
        self.assertEqual(len(self.multiworld.get_locations(self.player)), 55 + 1496)

    def test_garib_ids(self) -> None:
        self.assertEqual(data.LOCATION_NAME_TO_ID["Atlantis 1: Garib 1"], data.BASE_ID + data.KIND_GARIB)
        self.assertEqual(data.LOCATION_NAME_TO_ID["Space Bonus: Garib 50"], data.BASE_ID + 29 * 1000 + 100 + 49)
        self.assertNotIn("Atlantis 1: Garib 51", data.LOCATION_NAME_TO_ID)


class TestLevelGates(GloverPCTestBase):
    options = {"starting_world": "fear", "garibsanity": True}

    def test_gate_items_are_in_the_pool(self) -> None:
        names = [item.name for item in self.multiworld.itempool if item.player == self.player]
        start = [item.name for item in self.multiworld.precollected_items[self.player]]
        self.assertIn("Fear 1 Drawbridge", start)
        for _w, _s, name in data.GATES:
            if name != "Fear 1 Drawbridge":
                self.assertIn(name, names)
        self.assertEqual(len(data.GATES), 17)

    def test_end_and_every_garib_need_the_gate(self) -> None:
        self.collect_by_name("Fear 1 Drawbridge")
        self.assertFalse(self.can_reach_location("Fear 2: End"))
        self.assertFalse(self.can_reach_location("Fear 2: All Garibs"))
        self.collect_by_name("Fear 2 Door")
        self.assertTrue(self.can_reach_location("Fear 2: End"))
        self.assertTrue(self.can_reach_location("Fear 2: All Garibs"))

    def test_single_garibs_follow_the_distance_test(self) -> None:
        # Fear 3: garib 1 lies before the spikes, garib 5 past them (data.GATE_GARIBS).
        self.collect_by_name("Fear 2 Door")
        self.assertTrue(self.can_reach_location("Fear 3: Garib 1"))
        self.assertFalse(self.can_reach_location("Fear 3: Garib 5"))
        self.collect_by_name("Fear 3 Spikes")
        self.assertTrue(self.can_reach_location("Fear 3: Garib 5"))

    def test_without_door_keys_a_door_needs_the_gates_before_it(self) -> None:
        self.assertTrue(self.can_reach_location("Fear 2: Garib 1"))
        self.assertFalse(self.can_reach_location("Fear 3: Garib 1"))
        self.collect_by_name("Fear 2 Door")
        self.assertTrue(self.can_reach_location("Fear 3: Garib 1"))
        self.assertFalse(self.can_reach_location("Fear Boss Beaten"))
        self.collect_by_name("Fear 3 Spikes")
        self.assertTrue(self.can_reach_location("Fear Boss Beaten"))
        self.assertTrue(self.can_reach_location("Fear Bonus: End"))

    def test_slot_data_has_the_option(self) -> None:
        self.assertEqual(self.world.fill_slot_data()["level_gates"], 1)


class TestLevelGatesWithDoorKeys(GloverPCTestBase):
    options = {"starting_world": "carnival", "door_keys": True, "garibsanity": True}

    def test_bonus_needs_keys_and_gates(self) -> None:
        self.collect_by_name(["Carnival 2", "Carnival 3"])
        self.assertFalse(self.can_reach_location("Carnival Bonus: End"))
        self.collect_by_name(["Carnival 2 Fan", "Carnival 3 Door"])
        self.assertTrue(self.can_reach_location("Carnival Bonus: End"))
        self.assertFalse(self.can_reach_location("Carnival Boss Beaten"))
        self.collect_by_name("Carnival Boss")
        self.assertTrue(self.can_reach_location("Carnival Boss Beaten"))


class TestDoorKeysAndGatesNeedGaribsanity(GloverPCTestBase):
    options = {"door_keys": True, "level_gates": True, "garibsanity": False}
    run_default_tests = False

    def setUp(self) -> None:
        from Options import OptionError
        self.refused = False
        try:
            super().setUp()
        except OptionError:
            self.refused = True

    def test_refused(self) -> None:
        self.assertTrue(self.refused)


class TestWorldPortals(GloverPCTestBase):
    options = {"entrance_randomizer": "world_portals"}

    def test_portals_are_a_shuffle(self) -> None:
        world = self.multiworld.worlds[self.player]
        self.assertEqual(sorted(world.portals), list(range(6)))
        self.assertEqual(world.entrances, list(range(30)))

    def test_starting_portal_leads_to_its_wayroom(self) -> None:
        world = self.multiworld.worlds[self.player]
        behind = data.WORLDS[world.portals[world.starting_world]]
        self.assertTrue(self.can_reach_region(f"{behind} Wayroom"))

    def test_slot_data(self) -> None:
        slot_data = self.multiworld.worlds[self.player].fill_slot_data()
        self.assertEqual(len(slot_data["portals"]), 6)
        self.assertEqual(slot_data["entrances"], list(range(30)))


class TestLevelsWithinWorlds(GloverPCTestBase):
    options = {"entrance_randomizer": "levels_within_worlds"}

    def test_levels_stay_in_their_world(self) -> None:
        world = self.multiworld.worlds[self.player]
        self.assertEqual(sorted(world.entrances), list(range(30)))
        for bit, target in enumerate(world.entrances):
            self.assertEqual(bit // 5, target // 5)
            if bit % 5 >= data.BOSS_SLOT:
                self.assertEqual(bit, target)


class TestLevelsAcrossWorlds(GloverPCTestBase):
    options = {"entrance_randomizer": "levels_across_worlds", "level_gates": True}

    def test_levels_move_and_bosses_stay(self) -> None:
        world = self.multiworld.worlds[self.player]
        self.assertEqual(sorted(world.entrances), list(range(30)))
        for bit, target in enumerate(world.entrances):
            self.assertEqual(bit % 5 < data.BOSS_SLOT, target % 5 < data.BOSS_SLOT)
            if bit % 5 >= data.BOSS_SLOT:
                self.assertEqual(bit, target)

    def test_door_one_leads_where_the_entrances_say(self) -> None:
        world = self.multiworld.worlds[self.player]
        start = world.portals[world.starting_world]
        target = world.entrances[data.level_bit(start, 0)]
        self.assertTrue(self.can_reach_location(data.end_name(target // 5, target % 5)))


class TestBossesAndBonusAcrossWorlds(GloverPCTestBase):
    options = {"entrance_randomizer": "levels_across_worlds", "shuffle_bosses_and_bonus": True}

    def test_every_bit_moves_together(self) -> None:
        world = self.multiworld.worlds[self.player]
        self.assertEqual(sorted(world.entrances), list(range(30)))


class TestBossesAndBonusWithinWorlds(GloverPCTestBase):
    options = {"entrance_randomizer": "levels_within_worlds", "shuffle_bosses_and_bonus": True,
               "door_keys": True, "level_gates": False}

    def test_levels_stay_in_their_world(self) -> None:
        world = self.multiworld.worlds[self.player]
        for bit, target in enumerate(world.entrances):
            self.assertEqual(bit // 5, target // 5)
