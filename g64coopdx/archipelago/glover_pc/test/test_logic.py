import unittest

from .. import data
from .bases import GloverPCTestBase


class TestDefault(GloverPCTestBase):
    options = {"starting_world": "atlantis", "level_gates": False, "ball_forms": False}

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
    options = {"door_keys": True, "starting_world": "pirates", "level_gates": False, "ball_forms": False}

    def test_starting_wayroom_has_its_level_2_key(self) -> None:
        start = [item.name for item in self.multiworld.precollected_items[self.player]]
        self.assertIn("Pirates 2", start)
        self.assertTrue(self.can_reach_location("Pirates 2: End"))
        self.assertFalse(self.can_reach_location("Pirates 3: End"))

    def test_doors_need_keys(self) -> None:
        self.collect_by_name("Fear Key")
        self.assertTrue(self.can_reach_location("Fear 1: End"))
        self.assertFalse(self.can_reach_location("Fear 2: End"))
        self.assertFalse(self.can_reach_location("Fear Boss Beaten"))
        self.assertFalse(self.can_reach_location("Fear Bonus: End"))
        self.collect_by_name("Fear 2")
        self.assertTrue(self.can_reach_location("Fear 2: End"))
        self.assertFalse(self.can_reach_location("Fear Bonus: End"))
        self.collect_by_name("Fear 3")
        self.assertTrue(self.can_reach_location("Fear Bonus: End"))
        self.collect_by_name("Fear Boss")
        self.assertTrue(self.can_reach_location("Fear Boss Beaten"))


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
    options = {"starting_world": "atlantis", "garibsanity": True, "ball_forms": False}

    def test_gate_items_are_in_the_pool(self) -> None:
        names = [item.name for item in self.multiworld.itempool if item.player == self.player]
        start = [item.name for item in self.multiworld.precollected_items[self.player]]
        starting = ("Atlantis 1 Door", "Atlantis 2 Door", "Atlantis 3 Whale")
        for _w, _s, name in data.GATES:
            self.assertIn(name, start if name in starting else names)
        self.assertEqual(len(data.GATES), 17)

    def test_end_and_every_garib_need_the_gate(self) -> None:
        self.collect_by_name(["Fear Key", "Fear 1 Drawbridge"])
        self.assertFalse(self.can_reach_location("Fear 2: End"))
        self.assertFalse(self.can_reach_location("Fear 2: All Garibs"))
        self.collect_by_name("Fear 2 Door")
        self.assertTrue(self.can_reach_location("Fear 2: End"))
        self.assertTrue(self.can_reach_location("Fear 2: All Garibs"))

    def test_single_garibs_follow_the_distance_test(self) -> None:
        # Fear 3: garib 1 lies before the spikes, garib 5 past them (data.GATE_GARIBS).
        self.collect_by_name(["Fear Key", "Fear 1 Drawbridge", "Fear 2 Door"])
        self.assertTrue(self.can_reach_location("Fear 3: Garib 1"))
        self.assertFalse(self.can_reach_location("Fear 3: Garib 5"))
        self.collect_by_name("Fear 3 Spikes")
        self.assertTrue(self.can_reach_location("Fear 3: Garib 5"))

    def test_without_door_keys_a_door_needs_the_gates_before_it(self) -> None:
        self.collect_by_name("Fear Key")
        self.assertTrue(self.can_reach_location("Fear 1: Garib 1"))
        self.assertFalse(self.can_reach_location("Fear 2: Garib 1"))
        self.collect_by_name("Fear 1 Drawbridge")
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
    options = {"starting_world": "atlantis", "door_keys": True, "garibsanity": True, "ball_forms": False}

    def test_bonus_needs_keys_and_gates(self) -> None:
        self.collect_by_name(["Carnival Key", "Carnival 2", "Carnival 3"])
        self.assertFalse(self.can_reach_location("Carnival Bonus: End"))
        self.collect_by_name(["Carnival 1 Rocket", "Carnival 2 Fan", "Carnival 3 Door"])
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


ALL_BUT_JUMP = {"shuffle_" + m.lower().replace(" ", "_"): True for m in data.MOVES if m != "Jump"}


class TestMovesAndForms(GloverPCTestBase):
    options = {**ALL_BUT_JUMP, "level_gates": False, "starting_world": "atlantis"}

    def test_items_in_pool(self) -> None:
        names = {item.name for item in self.multiworld.itempool if item.player == self.player}
        start = {item.name for item in self.multiworld.precollected_items[self.player]}
        for name in (*data.MOVES[1:], *data.BALLS):
            self.assertIn(name, names | start)

    def test_slot_data(self) -> None:
        slot_data = self.multiworld.worlds[self.player].fill_slot_data()
        self.assertEqual(slot_data["moves"], 0xFFF & ~1)
        self.assertEqual((slot_data["ball_forms"], slot_data["power_ball"]), (1, 1))

    def test_first_level_moves_come_with_the_key(self) -> None:
        # Atlantis 1's end needs Fist Slam: it comes with the Atlantis Key.
        start = [item.name for item in self.multiworld.precollected_items[self.player]]
        self.assertIn("Fist Slam", start)
        self.assertNotIn("Fist Slam", [item.name for item in self.multiworld.itempool])
        self.assertTrue(self.can_reach_location("Atlantis 1: End"))

    def test_atlantis_2_needs_fist_slam_or_bowling(self) -> None:
        self.assertTrue(self.can_reach_location("Atlantis 2: End"))
        self.assertFalse(self.can_reach_location("Atlantis 2: All Garibs"))
        self.collect_by_name("Bowling Ball")
        # The pit wall breaks only for a slapped or thrown Bowling ball.
        self.assertFalse(self.can_reach_location("Atlantis 2: All Garibs"))
        self.collect_by_name("Slap")
        self.assertTrue(self.can_reach_location("Atlantis 2: All Garibs"))

    def test_fear_1_needs_push(self) -> None:
        self.collect_by_name(["Fear Key", "Fist Slam"])
        self.assertFalse(self.can_reach_location("Fear 1: End"))
        self.collect_by_name("Push")
        self.assertTrue(self.can_reach_location("Fear 1: End"))

    def test_unneeded_items_are_useful(self) -> None:
        world = self.multiworld.worlds[self.player]
        self.assertFalse(world.create_item("Cartwheel").advancement)
        self.assertFalse(world.create_item("Power Ball").advancement)
        self.assertTrue(world.create_item("Push").advancement)


class TestMovesWithGatesAndEntrances(GloverPCTestBase):
    options = {**ALL_BUT_JUMP, "level_gates": True, "entrance_randomizer": "levels_across_worlds",
               "shuffle_bosses_and_bonus": True}


class TestMovesWithDoorKeys(GloverPCTestBase):
    options = {**ALL_BUT_JUMP, "door_keys": True, "level_gates": False, "garibsanity": True, "starting_world": "fear"}


class TestDoorKeysAndMovesNeedGaribsanity(GloverPCTestBase):
    options = {**ALL_BUT_JUMP, "door_keys": True, "level_gates": False}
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


class TestJumpAloneIsRefused(GloverPCTestBase):
    options = {"shuffle_jump": True}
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


class TestJumpInTwoGames(unittest.TestCase):
    def test_two_glover_games_that_both_shuffle_jump_are_refused(self) -> None:
        from Options import OptionError
        from test.general import setup_multiworld
        from worlds.AutoWorld import AutoWorldRegister
        world = AutoWorldRegister.world_types["Glover PC"]
        with self.assertRaises(OptionError):
            setup_multiworld([world, world], options={"shuffle_jump": True})

    def test_jump_with_a_glover_game_that_keeps_it_fills(self) -> None:
        from Fill import distribute_items_restrictive
        from test.general import setup_multiworld
        from worlds.AutoWorld import AutoWorldRegister
        world = AutoWorldRegister.world_types["Glover PC"]
        for seed in range(5):
            multiworld = setup_multiworld([world, world], seed=seed, options=[{"shuffle_jump": True}, {}])
            distribute_items_restrictive(multiworld)
            self.assertTrue(multiworld.can_beat_game())


class TestWarpLinks(unittest.TestCase):
    def test_the_games_own_warps_reach_every_area(self) -> None:
        self.assertTrue(data.warps_reach_every_area(list(range(12))))

    def test_a_secret_room_that_leads_only_to_itself_is_shut(self) -> None:
        links = list(range(12))
        links[0], links[1] = 1, 0  # the walkway's pad arrives on the walkway; the room's pad arrives in the room
        self.assertFalse(data.warps_reach_every_area(links))

    def test_a_warp_behind_a_later_door_doesnt_fit(self) -> None:
        # Space 3 behind Atlantis's level 1 door and Fear 3 behind its level 3 door. Fear 3's door warp leads to Space
        # 3's upper part, which holds its end, and Space 3's warp to Fear 3's end side. Space 3's end then waits on
        # Fear 3's main part, which waits on Space 3's end.
        entrances = list(range(30))
        entrances[0], entrances[27] = 27, 0
        entrances[2], entrances[22] = 22, 2
        links = list(range(12))
        links[8], links[11] = 11, 8
        self.assertFalse(data.warps_fit_doors(links, entrances))
        self.assertTrue(data.warps_fit_doors(links, list(range(30))))
        self.assertTrue(data.warps_fit_doors(list(range(12)), list(range(30))))

    def test_l_cancelling_opens_the_secret_rooms(self) -> None:
        links = list(range(12))
        links[0], links[1] = 1, 0
        self.assertTrue(data.warps_reach_every_area(links, data.WARP_WALKS + data.TRICK_WALKS))

    def test_another_levels_warp_opens_the_secret_room(self) -> None:
        links = list(range(12))
        links[0], links[11] = 11, 0  # Space 3's warp arrives in Atlantis 3's secret room
        self.assertTrue(data.warps_reach_every_area(links))


class TestWarpsDecoupled(GloverPCTestBase):
    options = {"warp_randomizer": "decoupled", "garibsanity": True}

    def test_links(self) -> None:
        world = self.multiworld.worlds[self.player]
        self.assertEqual(sorted(world.warps), list(range(12)))
        self.assertTrue(data.warps_reach_every_area(world.warps))
        self.assertEqual(world.fill_slot_data()["warps"], world.warps)

    def test_the_upper_part_holds_space_3s_end(self) -> None:
        self.assertEqual(self.multiworld.get_location("Space 3: End", self.player).parent_region.name,
                         "Space 3: Upper Part")
        self.assertEqual(self.multiworld.get_location("Space 3: Garib 1", self.player).parent_region.name,
                         "Space 3: Upper Part")
        self.assertEqual(self.multiworld.get_location("Space 3: Garib 27", self.player).parent_region.name, "Space 3")

    def test_the_end_side_holds_fear_3s_end(self) -> None:
        self.assertEqual(self.multiworld.get_location("Fear 3: End", self.player).parent_region.name, "Fear 3: End Side")
        self.assertEqual(self.multiworld.get_location("Atlantis 3: Garib 1", self.player).parent_region.name,
                         "Atlantis 3: Secret Room")
        self.assertEqual(self.multiworld.get_location("Atlantis 3: Garib 9", self.player).parent_region.name,
                         "Atlantis 3")


class TestWarpsCoupled(GloverPCTestBase):
    options = {"warp_randomizer": "coupled"}

    def test_links_come_in_twos(self) -> None:
        world = self.multiworld.worlds[self.player]
        for warp, to in enumerate(world.warps):
            self.assertNotEqual(warp, to)
            self.assertEqual(world.warps[to], warp)


class TestWarpsOff(GloverPCTestBase):
    def test_no_warps_in_slot_data(self) -> None:
        self.assertNotIn("warps", self.multiworld.worlds[self.player].fill_slot_data())
        self.assertEqual(self.multiworld.get_location("Fear 3: End", self.player).parent_region.name, "Fear 3")


class TestWarpsWithEverything(GloverPCTestBase):
    options = {**ALL_BUT_JUMP, "warp_randomizer": "decoupled", "entrance_randomizer": "levels_across_worlds",
               "shuffle_bosses_and_bonus": True}


class TestLCancelling(GloverPCTestBase):
    options = {"warp_randomizer": "decoupled", "l_cancelling": True, "shuffle_roll": True}

    def test_roll_is_progression(self) -> None:
        self.assertTrue(self.multiworld.worlds[self.player].create_item("Roll").advancement)

    def test_the_secret_room_has_a_way_in_with_roll(self) -> None:
        entrance = self.multiworld.get_entrance("Atlantis 3 L-Cancel", self.player)
        self.assertEqual(entrance.connected_region.name, "Atlantis 3: Secret Room")
        self.assertFalse(entrance.access_rule(self.multiworld.state))
        self.collect_by_name("Roll")
        self.assertTrue(entrance.access_rule(self.multiworld.state))


class TestLCancellingOff(GloverPCTestBase):
    options = {"warp_randomizer": "decoupled", "shuffle_roll": True}

    def test_no_trick_entrance(self) -> None:
        names = {e.name for e in self.multiworld.get_entrances(self.player)}
        self.assertNotIn("Atlantis 3 L-Cancel", names)
        self.assertFalse(self.multiworld.worlds[self.player].create_item("Roll").advancement)
