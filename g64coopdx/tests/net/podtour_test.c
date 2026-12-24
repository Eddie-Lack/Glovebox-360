/* Glod's tournament on a save slot (src/client/podtour.h): the shops, the junkyard, the helpers and a whole circuit
   of results, without the game. */
#include <stdio.h>
#include <string.h>

#include "../../src/client/podtour.h"

static int failed;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed += !ok;
}

/* A race's results: the player in place, with racer 0, and 11 bots on racers 1 to 11 in the other places. */
static int field(G64PTRecord *r, int place, int hurt, int blasts) {
    int k, next = 1;
    for (k = 0; k < G64PE_RACERS; k++) {
        memset(&r[k], 0, sizeof r[k]);
        r[k].kind = k == 0 ? 1 : 2;
        r[k].racer = k;
        r[k].finished = 1;
    }
    r[0].place = place;
    r[0].clock = 2000 + place;
    r[0].hurt = hurt;
    r[0].blasts = blasts;
    for (k = 1; k < G64PE_RACERS; k++) {
        if (next == place)
            next++;
        r[k].place = next++;
        r[k].clock = 2000 + r[k].place;
    }
    return G64PE_RACERS;
}

static void test_shops(void) {
    G64PodSlot s;
    G64PEJunk j;
    int b[G64PE_LINES], k, money, sold = 0;
    g64_podsave_new(&s, "TEST");
    s.money = 1000;
    check(g64_podtour_buy_price(&s, 0) == 150, "grade 2 costs 150 over a stock part");
    check(g64_podtour_buy(&s, 0) && s.money == 850 && s.parts[0].grade == 2 && s.parts[0].cond == 100,
          "a bought part is new");
    g64_podtour_bonus(&s, b);
    check(b[0] == 12 && b[1] == 0, "grade 2 adds 12 to its stat");
    check(g64_podtour_buy_price(&s, 0) == 285 - 60, "the next grade costs its price less the trade-in");
    s.parts[0].cond = 50;
    g64_podtour_bonus(&s, b);
    check(b[0] == 6, "a worn part gives half its bonus at 50%");
    check(g64_podtour_repair(&s, 0) && s.money == 800 && s.parts[0].cond == 100, "a repair costs 1 for each 1%");
    check(!g64_podtour_repair(&s, 0) && !g64_podtour_repair(&s, 1), "a new part or a stock part needs no repair");
    check(g64_podtour_sell(&s, 0) && s.money == 860 && s.parts[0].grade == 1, "a sold part gives 40% back");
    check(!g64_podtour_sell(&s, 0), "the stock part can't be sold");
    s.money = 100;
    check(!g64_podtour_buy(&s, 0) && s.money == 100 && s.parts[0].grade == 1, "too little money buys nothing");
    s.parts[2].grade = G64PE_GRADES;
    check(g64_podtour_buy_price(&s, 2) == -1 && !g64_podtour_buy(&s, 2), "grade 6 is the top");
    check(g64_podtour_buy_price(&s, -1) == -1 && !g64_podtour_sell(&s, 7) && !g64_podtour_repair(&s, 9),
          "a line out of range does nothing");
    s.money = 100000;
    for (k = 0; k < G64PE_JUNK; k++) {
        money = s.money;
        if (g64_podtour_junk(&s, k, &j) && g64_podtour_junk_buy(&s, k)) {
            sold++;
            if (s.parts[j.line].grade != j.grade || s.parts[j.line].cond != j.cond)
                sold = -100;
            (void)money;
        }
    }
    check(sold == G64PE_JUNK && !g64_podtour_junk_buy(&s, 0) && !g64_podtour_junk(&s, 0, &j),
          "every junkyard part is bought once, as it was on sale");
    s.money = 10000;
    for (k = 0; k < 6; k++)
        g64_podtour_helper(&s);
    check(s.helpers == 4 && s.money == 10000 - 200 - 300 - 400 - 500, "4 helpers at most, each 100 more");
}

static void test_circuit(void) {
    G64PodSlot s;
    G64PTRecord r[G64PE_RACERS];
    G64PTOutcome o;
    int n, k, count, money;
    g64_podsave_new(&s, "TEST");
    check(g64_podtour_level(&s) == 9 && g64_podtour_race_of(&s, &count) == 1 && count == 4,
          "a new slot's next race is Practice Run, race 1 of 4");
    check(!g64_podtour_choose(&s, 0, 1) && !g64_podtour_choose(&s, 2, 0), "a closed circuit or difficulty refused");
    check(g64_podtour_choose(&s, 1, 0) && s.diff == 1, "PRO may be chosen");
    s.split = G64PE_WINNER;
    money = s.money;
    n = field(r, 6, 40, 1);
    g64_podtour_result(&s, r, n, 77, &o);
    check(o.place == 6 && !o.onward && o.prize == 0 && o.cost == 90 && s.money == money - 90 && s.race == 0,
          "6th: no prize, the race again for a tenth of its purse");
    check(!g64_podtour_racer_free(&s, 16) && g64_podtour_racer_free(&s, 3),
          "an open racer may be chosen before the circuit's first race, a locked one not");
    money = s.money;
    n = field(r, 1, 0, 0);
    g64_podtour_result(&s, r, n, 78, &o);
    check(o.onward && o.prize == 900 && s.money == money + 900 && s.race == 1 && s.points[0] == 10,
          "1st at PRO with WINNER: the whole purse, 600 times 1.5");
    check(o.best && s.best[9] == 2001, "the finish is the track's best time");
    check(!g64_podtour_racer_free(&s, 0), "the racer stays for the circuit");
    for (k = 0; k < 3; k++) {
        n = field(r, k == 0 ? 2 : 1, 0, 0);
        g64_podtour_result(&s, r, n, 79 + k, &o);
    }
    check(o.circuitPlace == 1 && s.progress.best[1][0] == 1 && o.newCircuit == 2 && s.race == 0 && s.points[0] == 0,
          "the Castle Cup won: the Atlantis Cup opens, the points start again");
    /* Crystal Cave, the circuit's last race, is the home of Garibaldi (19): a win there opens it. */
    check(o.newRacer == 20 && (s.open & (1u << 19)), "a win on Crystal Cave opened Garibaldi");
    check(g64_podtour_choose(&s, 1, 1) && g64_podtour_level(&s) == 10, "the Atlantis Cup starts at Shallows");
}

/* The wear: damage takes condition from the parts above stock, the helpers mend it. */
static void test_wear(void) {
    G64PodSlot s;
    G64PTRecord r[G64PE_RACERS];
    G64PTOutcome o;
    int n, k, sum = 0;
    g64_podsave_new(&s, "TEST");
    for (k = 0; k < G64PE_LINES; k++)
        s.parts[k].grade = 3, s.parts[k].cond = 100;
    n = field(r, 2, 200, 2);
    g64_podtour_result(&s, r, n, 5, &o);
    for (k = 0; k < G64PE_LINES; k++)
        sum += 100 - s.parts[k].cond;
    check(sum == 50 + 30, "200 units of wear and 2 explosions take 80% in all");
    s.helpers = 4;
    for (k = 0; k < G64PE_LINES; k++)
        s.parts[k].cond = 100;
    n = field(r, 2, 40, 0);
    g64_podtour_result(&s, r, n, 6, &o);
    sum = 0;
    for (k = 0; k < G64PE_LINES; k++)
        sum += 100 - s.parts[k].cond;
    check(sum < 10, "4 helpers mend some of the 10% that 40 units took");
    check(o.place == 2, "the place counts");
}

/* Results that hold no player, a place out of range or a slot without a race change nothing. */
static void test_bad(void) {
    G64PodSlot s, was;
    G64PTRecord r[G64PE_RACERS];
    G64PTOutcome o;
    int n;
    g64_podsave_new(&s, "TEST");
    was = s;
    n = field(r, 1, 0, 0);
    r[0].kind = 2;
    g64_podtour_result(&s, r, n, 1, &o);
    check(memcmp(&s, &was, sizeof s) == 0 && o.place == 0, "results without the player change nothing");
    n = field(r, 1, 0, 0);
    r[0].place = 99;
    g64_podtour_result(&s, r, n, 1, &o);
    check(memcmp(&s, &was, sizeof s) == 0, "a place out of range changes nothing");
    s.circuit = 9;
    was = s;
    n = field(r, 1, 0, 0);
    g64_podtour_result(&s, r, n, 1, &o);
    check(memcmp(&s, &was, sizeof s) == 0 && g64_podtour_level(&s) == -1, "a circuit out of range has no race");
}

/* Outside the tournament: the open tracks, and a race that only keeps a best time. */
static void test_free(void) {
    G64PodSlot s, was;
    G64PTRecord r[G64PE_RACERS];
    G64PTOutcome o;
    int32_t tracks[G64PE_LEVELS], n;
    g64_podsave_new(&s, "FREE");
    n = g64_podtour_tracks(&s, tracks);
    check(n == 4 && tracks[0] == 9 && tracks[3] == 8, "a new slot races the Castle Cup's 4 tracks outside it");
    s.progress.best[0][0] = 2;
    n = g64_podtour_tracks(&s, tracks);
    check(n == 7 && tracks[4] == 10, "the Atlantis Cup's tracks open with it");
    was = s;
    field(r, 2, 30, 1);
    g64_podtour_free_result(&s, 9, r, G64PE_RACERS, 1, &o);
    check(o.place == 2 && o.best && s.best[9] == 2002 && s.bestRacer[9] == 0 && s.money == was.money &&
              memcmp(s.parts, was.parts, sizeof s.parts) == 0,
          "a free race keeps its best time, and no money or wear");
    field(r, 3, 0, 0);
    g64_podtour_free_result(&s, 9, r, G64PE_RACERS, 1, &o);
    check(o.place == 3 && !o.best && s.best[9] == 2002, "a slower time is not kept");
    r[0].clock = 1000;
    g64_podtour_free_result(&s, 9, r, G64PE_RACERS, 0, &o);
    check(o.place == 3 && !o.best && s.best[9] == 2002, "a race that isn't timed keeps no time");
    r[0].racer = 24;
    g64_podtour_free_result(&s, 9, r, G64PE_RACERS, 1, &o);
    check(s.best[9] == 2002, "a wrong racer keeps no time");
    g64_podtour_free_result(&s, 43, r, G64PE_RACERS, 1, &o);
    check(o.place == 0, "a wrong level changes nothing");
}

/* The codes, the cheats they give, and the secrets. */
static void test_codes(void) {
    G64PodSlot s, empty;
    G64PTRecord r[G64PE_RACERS];
    G64PTOutcome o;
    int32_t tracks[G64PE_LEVELS], money, k;
    g64_podsave_new(&s, "CODES");
    memset(&empty, 0, sizeof empty);
    check(g64_podtour_code(&s, "NOT A CODE") == -1 && s.codes == 0, "a word that is no code does nothing");
    check(g64_podtour_code(&empty, "WARP ZONE") == -1, "an empty slot takes no code");
    check(g64_podtour_code(&s, "  warp zone ") == G64PT_CODE_TRACKS && g64_podtour_tracks(&s, tracks) == 22,
          "WARP ZONE, in any case and with spaces round it, opens every track outside the tournament");
    check(!g64_podtour_diff_open(&s, 3) && g64_podtour_code(&s, "TALL HAT") == G64PT_CODE_WIZARD &&
              g64_podtour_diff_open(&s, 3) && g64_podtour_choose(&s, 3, 0),
          "TALL HAT opens WIZARD");
    check(!(s.open & (1u << G64PT_BALL)) && g64_podtour_code(&s, "HIDDEN PODS") == G64PT_CODE_SECRET &&
              (s.open & (1u << G64PT_BALL)) && (s.open & (1u << G64PT_WIZARD)) && g64_podsave_valid(&s),
          "HIDDEN PODS opens The Ball and The Wizard");
    check(!g64_podtour_mirror_open(&s) && g64_podtour_code(&s, "LOOKING GLAS") == G64PT_CODE_MIRROR &&
              g64_podtour_mirror_open(&s),
          "LOOKING GLAS opens the mirrored tracks");
    money = s.money;
    g64_podtour_code(&s, "GARIB RAIN");
    g64_podtour_code(&s, "GARIB RAIN");
    check(s.money == money + G64PT_MONEY_CODE, "GARIB RAIN gives 5000 garibs once");
    check(g64_podtour_cheats(&s) == 0, "no cheats yet");
    g64_podtour_code(&s, "IRON GLOVE");
    g64_podtour_code(&s, "BREADCRUMBS");
    check(g64_podtour_cheats(&s) == (1u | 16u), "IRON GLOVE and BREADCRUMBS give the cheat bits 1 and 16");
    g64_podtour_code(&s, "COLD ENGINES");
    g64_podtour_code(&s, "SLEEPWALKER");
    g64_podtour_code(&s, "BIG NOGGIN");
    check(g64_podtour_cheats(&s) == 31 && g64_podsave_valid(&s), "the five cheats");
    check(g64_podtour_code(&s, "GARIB RAIN TOO MUCH") == -1, "a word longer than a name is no code");

    /* The Ball: Bubble Chute finished without damage, in free play. */
    g64_podsave_new(&s, "BALL");
    field(r, 3, 5, 0);
    g64_podtour_free_result(&s, G64PT_BALL_LEVEL, r, G64PE_RACERS, 1, &o);
    check(o.newRacer == 0 && !(s.open & (1u << G64PT_BALL)), "Bubble Chute with damage opens nothing");
    field(r, 5, 0, 0);
    g64_podtour_free_result(&s, 9, r, G64PE_RACERS, 1, &o);
    check(o.newRacer == 0, "another track without damage opens nothing");
    g64_podtour_free_result(&s, G64PT_BALL_LEVEL, r, G64PE_RACERS, 1, &o);
    check(o.newRacer == G64PT_BALL + 1 && (s.open & (1u << G64PT_BALL)), "Bubble Chute without damage opens The Ball");

    /* The Wizard: the Crystal Cup won at ACE. Mirrored tracks: the Crystal Cup won at PRO. */
    g64_podsave_new(&s, "WIZ");
    for (k = 0; k < G64PE_CIRCUITS - 1; k++)
        s.progress.best[0][k] = s.progress.best[1][k] = s.progress.best[2][k] = 1;
    s.progress.best[1][G64PT_CRYSTAL_CUP] = 2;
    check(!g64_podtour_mirror_open(&s), "the Crystal Cup in 2nd at PRO opens no mirrored tracks");
    s.progress.best[1][G64PT_CRYSTAL_CUP] = 1;
    check(g64_podtour_mirror_open(&s), "the Crystal Cup won at PRO opens the mirrored tracks");
    check(g64_podtour_choose(&s, 2, G64PT_CRYSTAL_CUP), "the Crystal Cup at ACE");
    s.race = g64pe_races(G64PT_CRYSTAL_CUP) - 1;
    s.points[0] = 150;
    field(r, 1, 0, 0);
    g64_podtour_result(&s, r, G64PE_RACERS, 7, &o);
    check(o.circuitPlace == 1 && o.newRacer == G64PT_WIZARD + 1 && (s.open & (1u << G64PT_WIZARD)),
          "the Crystal Cup won at ACE opens The Wizard");
}

/* The hidden garib bags: each counts once per race of the circuit; all of them pay the bag bonus at its end. */
static void test_bags(void) {
    G64PodSlot s;
    G64PTRecord r[G64PE_RACERS];
    G64PTOutcome o;
    int k, money;
    g64_podsave_new(&s, "BAGS");
    for (k = 0; k < 4; k++) {
        field(r, k == 1 ? 6 : 1, 0, 0);
        r[0].bag = 1;
        money = s.money;
        g64_podtour_result(&s, r, G64PE_RACERS, 40 + k, &o);
        check(o.bag && o.bagBonus == 0, "a bag taken");
    }
    check(s.race == 3 && s.bags == 7u, "a race run again keeps its bag, and three races have theirs");
    field(r, 1, 0, 0);
    r[0].bag = 1;
    money = s.money;
    g64_podtour_result(&s, r, G64PE_RACERS, 50, &o);
    check(o.circuitPlace > 0 && o.bagBonus == 4 * g64pe_purse(0, 0) && s.money == money + o.prize + o.bagBonus &&
              s.bags == 0,
          "every bag of the Castle Cup: its purse once more for each race at its end");
    g64_podsave_new(&s, "BAGS");
    for (k = 0; k < 4; k++) {
        field(r, 1, 0, 0);
        r[0].bag = k != 2;
        g64_podtour_result(&s, r, G64PE_RACERS, 60 + k, &o);
    }
    check(o.circuitPlace > 0 && o.bagBonus == 0 && s.bags == 0, "a bag missed: no bonus");
}

int main(void) {
    test_bags();
    test_codes();
    test_free();
    test_shops();
    test_circuit();
    test_wear();
    test_bad();
    printf("ok: %d failures\n", failed);
    return failed != 0;
}
