from .. import data
from .bases import GloverPCTestBase


class TestDefault(GloverPCTestBase):
    options = {"starting_world": "atlantis"}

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
    options = {"door_keys": True, "starting_world": "pirates"}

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
        keys = [item.name for item in self.multiworld.precollected_items[self.player]]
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


class TestGaribsanity(GloverPCTestBase):
    options = {"garibsanity": True}

    def test_location_count(self) -> None:
        self.assertEqual(sum(data.GARIB_COUNTS.values()), 1496)
        self.assertEqual(len(self.multiworld.get_locations(self.player)), 55 + 1496)

    def test_garib_ids(self) -> None:
        self.assertEqual(data.LOCATION_NAME_TO_ID["Atlantis 1: Garib 1"], data.BASE_ID + data.KIND_GARIB)
        self.assertEqual(data.LOCATION_NAME_TO_ID["Space Bonus: Garib 50"], data.BASE_ID + 29 * 1000 + 100 + 49)
        self.assertNotIn("Atlantis 1: Garib 51", data.LOCATION_NAME_TO_ID)
