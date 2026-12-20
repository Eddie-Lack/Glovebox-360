/* Glod's tournament, shops and money without the game (src/client/podecon.h). make pod-unit runs it; make test does
 * too. */
#include <stdio.h>

#include "../../src/client/podecon.h"

static int failures;

static void check(int ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}

static void test_tables(void) {
    int c, r, seen[G64PE_LEVELS] = {0}, all = 1, n = 0;
    /* The first seven circuits hold each road's level once. The Crystal Cup holds levels of the others again. */
    for (c = 0; c < G64PE_CIRCUITS; c++)
        for (r = 0; r < g64pe_races(c); r++) {
            int level = g64peCircuits[c][r];
            if (level < 0 || level >= G64PE_LEVELS)
                all = 0;
            else if (c < G64PE_CIRCUITS - 1 ? seen[level]++ : !seen[level])
                all = 0;
            n += c < G64PE_CIRCUITS - 1;
        }
    check(all && n == 22, "the first seven circuits hold 22 tracks once each, and the last holds some of them again");
    check(g64pe_races(0) == 4 && g64pe_races(6) == 3 && g64pe_races(7) == 6 && g64pe_races(8) == 0,
          "the circuits' sizes");
    for (r = 0, all = 1; r < G64PR_RACERS; r++)
        if ((g64prRacers[r].open == G64PR_LOCKED) != (g64peHome[r] >= 0))
            all = 0;
    check(all, "each locked racer, and only a locked racer, has a home track");
    check(g64peSplit[G64PE_SHARE][1] + g64peSplit[G64PE_SHARE][2] + g64peSplit[G64PE_SHARE][3] +
                  g64peSplit[G64PE_SHARE][4] == 100 &&
              g64peSplit[G64PE_TOP3][1] + g64peSplit[G64PE_TOP3][2] + g64peSplit[G64PE_TOP3][3] == 100,
          "each split pays the whole purse");
}

static void test_prices(void) {
    G64PEPart p = {4, 50}, stock = {1, 0}, worn = {3, 20};
    G64PEJunk j[G64PE_JUNK], j2[G64PE_JUNK];
    int k, ok = 1, same = 1;
    check(g64pe_stat(100, p) == 118 && g64pe_stat(100, stock) == 100 && g64pe_stat(195, (G64PEPart){6, 100}) == 200,
          "a part adds its grade's bonus times its condition, up to 200");
    check(g64pe_trade_in(p) == 108 && g64pe_trade_in(stock) == 0, "the trade-in is 40% of the price times the condition");
    check(g64pe_repair_price(worn) == 80 && g64pe_repair_price(stock) == 0, "a repair costs 1 for each 1%");
    check(g64pe_helper_price(0) == 200 && g64pe_helper_price(3) == 500 && g64pe_helper_price(4) == 0,
          "helpers cost 200, then 100 more each, up to 4");
    check(g64pe_purse(0, 0) == 600 && g64pe_purse(0, 1) == 900 && g64pe_purse(0, 2) == 1350 && g64pe_purse(7, 0) == 3400,
          "the purse grows with the circuit and the difficulty");
    check(g64pe_prize(1000, G64PE_SHARE, 1) == 400 && g64pe_prize(1000, G64PE_WINNER, 2) == 0 &&
              g64pe_prize(1000, G64PE_TOP3, 5) == 0,
          "the prize follows the split");
    g64pe_junkyard(42, j);
    g64pe_junkyard(42, j2);
    for (k = 0; k < G64PE_JUNK; k++) {
        ok &= j[k].line >= 0 && j[k].line < G64PE_LINES && j[k].grade >= 2 && j[k].grade <= 5 && j[k].cond >= 25 &&
              j[k].cond <= 80 && j[k].price >= 1 && j[k].price < g64pePrice[j[k].grade];
        same &= j[k].line == j2[k].line && j[k].grade == j2[k].grade && j[k].cond == j2[k].cond;
    }
    check(ok && same, "the junkyard's parts: grades 2 to 5, worn, cheaper than new, the same for the same seed");
}

static void test_wear(void) {
    G64PEPart parts[G64PE_LINES];
    int k, before = 0, after = 0;
    for (k = 0; k < G64PE_LINES; k++)
        parts[k].grade = k < 3 ? 1 : 3, parts[k].cond = 100;
    g64pe_wear(parts, 80, 1, 0, 7);
    for (k = 0; k < G64PE_LINES; k++)
        after += parts[k].cond;
    check(parts[0].cond == 100 && parts[1].cond == 100 && after == 700 - 20 - 15,
          "a race's damage and an explosion wear the parts above grade 1");
    before = after;
    g64pe_wear(parts, 0, 0, 2, 7);
    after = 0;
    for (k = 0; k < G64PE_LINES; k++)
        after += parts[k].cond;
    check(after == before + 20 || after == 700, "two helpers mend 10% each");
}

static void test_progress(void) {
    G64PEProgress g;
    int k;
    memset(&g, 0, sizeof g);
    check(g64pe_circuit_open(&g, 0, 0) && !g64pe_circuit_open(&g, 0, 1), "only the first circuit opens at the start");
    g.best[0][0] = 3;
    check(g64pe_circuit_open(&g, 0, 1) && !g64pe_circuit_open(&g, 1, 1), "a circuit in the top 3 opens the next, at its "
          "own difficulty");
    g.best[0][0] = 4;
    check(!g64pe_circuit_open(&g, 0, 1), "a fourth place opens nothing");
    for (k = 0; k < 7; k++)
        g.best[1][k] = 1;
    check(g64pe_circuit_open(&g, 1, 7) && !g64pe_diff_open(&g, 2), "seven wins open the Crystal Cup");
    g.best[1][7] = 1;
    check(g64pe_diff_open(&g, 2) && !g64pe_diff_open(&g, 3), "every circuit won at PRO opens ACE");
}

static void test_standings(void) {
    int32_t points[G64PR_RACERS] = {0}, last[G64PR_RACERS] = {0}, order[G64PR_RACERS], n;
    points[3] = 18, points[5] = 18, points[7] = 20, points[1] = 2;
    last[3] = 4, last[5] = 2;
    g64pe_standings(points, last, (1u << 1) | (1u << 3) | (1u << 5) | (1u << 7), order, &n);
    check(n == 4 && order[0] == 7 && order[1] == 5 && order[2] == 3 && order[3] == 1,
          "the standings: by points, then the last race's place");
}

/* A whole tournament at ROOKIE: the player wins every other race and is third in the rest, with the SHARE split.
   Each race wears the parts. After each race the player repairs what wears and buys the cheapest next grade it can.
   By the fifth circuit, most lines are at grade 4. */
static void test_tournament(void) {
    G64PEPart parts[G64PE_LINES];
    int32_t money = 0, c, r, races = 0, k, at4 = 0, helpers = 0;
    for (k = 0; k < G64PE_LINES; k++)
        parts[k].grade = 1, parts[k].cond = 100;
    for (c = 0; c < 5; c++)
        for (r = 0; r < g64pe_races(c); r++, races++) {
            int32_t place = races % 2 ? 3 : 1, bought = 1;
            money += g64pe_prize(g64pe_purse(c, 0), G64PE_SHARE, place);
            g64pe_wear(parts, 30, races % 5 == 4, helpers, (uint32_t)races * 977u + 1u);
            for (k = 0; k < G64PE_LINES; k++)
                if (g64pe_repair_price(parts[k]) <= money) {
                    money -= g64pe_repair_price(parts[k]);
                    parts[k].cond = 100;
                }
            while (bought) {
                int best = -1;
                bought = 0;
                for (k = 0; k < G64PE_LINES; k++)
                    if (parts[k].grade < 4 && (best < 0 || parts[k].grade < parts[best].grade))
                        best = k;
                if (best >= 0 && g64pePrice[parts[best].grade + 1] <= money) {
                    money -= g64pePrice[parts[best].grade + 1];
                    parts[best].grade++;
                    parts[best].cond = 100;
                    bought = 1;
                }
            }
        }
    for (k = 0; k < G64PE_LINES; k++)
        at4 += parts[k].grade >= 4;
    printf("     after %d races: %d lines at grade 4, %d garibs left\n", races, at4, money);
    check(at4 >= 4 && at4 < G64PE_LINES, "half the wins buy grade 4 in most lines by the fifth circuit, not in all");
}

int main(void) {
    test_tables();
    test_prices();
    test_wear();
    test_progress();
    test_standings();
    test_tournament();
    printf("%s: %d failures\n", failures ? "FAIL" : "ok", failures);
    return failures != 0;
}
