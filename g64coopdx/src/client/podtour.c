/* Glod's tournament on a save slot (podtour.h). */
#include "podtour.h"

static int32_t money_add(int32_t money, int32_t add) {
    int64_t m = (int64_t)money + add;
    if (m < 0)
        m = 0;
    if (m > G64_PODSAVE_MONEY_MAX)
        m = G64_PODSAVE_MONEY_MAX;
    return (int32_t)m;
}

static int32_t line_ok(int32_t line) {
    return line >= 0 && line < G64PE_LINES;
}

int32_t g64_podtour_level(const G64PodSlot *s) {
    if (s->circuit < 0 || s->circuit >= G64PE_CIRCUITS || s->race < 0 || s->race >= g64pe_races(s->circuit))
        return -1;
    return g64peCircuits[s->circuit][s->race];
}

int32_t g64_podtour_race_of(const G64PodSlot *s, int32_t *count) {
    *count = g64pe_races(s->circuit);
    return s->race + 1;
}

void g64_podtour_bonus(const G64PodSlot *s, int32_t bonus[G64PE_LINES]) {
    int32_t k;
    for (k = 0; k < G64PE_LINES; k++)
        bonus[k] = g64pe_stat(0, s->parts[k]);
}

int32_t g64_podtour_choose(G64PodSlot *s, int32_t diff, int32_t circuit) {
    if (!g64pe_diff_open(&s->progress, diff) || !g64pe_circuit_open(&s->progress, diff, circuit))
        return 0;
    if (diff != s->diff || circuit != s->circuit) {
        s->diff = diff;
        s->circuit = circuit;
        s->race = 0;
        memset(s->points, 0, sizeof s->points);
        memset(s->last, 0, sizeof s->last);
    }
    return 1;
}

int32_t g64_podtour_racer_free(const G64PodSlot *s, int32_t racer) {
    return racer >= 0 && racer < G64PR_RACERS && (s->open & (1u << racer)) && s->race == 0;
}

int32_t g64_podtour_buy_price(const G64PodSlot *s, int32_t line) {
    int32_t price;
    if (!line_ok(line) || s->parts[line].grade >= G64PE_GRADES)
        return -1;
    price = g64pePrice[s->parts[line].grade + 1] - g64pe_trade_in(s->parts[line]);
    return price > 0 ? price : 0;
}

int32_t g64_podtour_buy(G64PodSlot *s, int32_t line) {
    int32_t price = g64_podtour_buy_price(s, line);
    if (price < 0 || price > s->money)
        return 0;
    s->money -= price;
    s->parts[line].grade++;
    s->parts[line].cond = 100;
    return 1;
}

int32_t g64_podtour_sell(G64PodSlot *s, int32_t line) {
    if (!line_ok(line) || s->parts[line].grade < 2)
        return 0;
    s->money = money_add(s->money, g64pe_trade_in(s->parts[line]));
    s->parts[line].grade = 1;
    s->parts[line].cond = 100;
    return 1;
}

int32_t g64_podtour_repair(G64PodSlot *s, int32_t line) {
    int32_t price;
    if (!line_ok(line) || s->parts[line].grade < 2 || s->parts[line].cond >= 100)
        return 0;
    price = g64pe_repair_price(s->parts[line]);
    if (price > s->money)
        return 0;
    s->money -= price;
    s->parts[line].cond = 100;
    return 1;
}

int32_t g64_podtour_junk(const G64PodSlot *s, int32_t k, G64PEJunk *out) {
    G64PEJunk all[G64PE_JUNK];
    if (k < 0 || k >= G64PE_JUNK)
        return 0;
    g64pe_junkyard(s->junkSeed, all);
    *out = all[k];
    return !(s->junkSold & (1u << k));
}

int32_t g64_podtour_junk_buy(G64PodSlot *s, int32_t k) {
    G64PEJunk j;
    int32_t trade;
    if (!g64_podtour_junk(s, k, &j))
        return 0;
    trade = g64pe_trade_in(s->parts[j.line]);
    if (j.price > s->money + trade)
        return 0;
    s->money = money_add(s->money, trade - j.price);
    s->parts[j.line].grade = j.grade;
    s->parts[j.line].cond = j.cond;
    s->junkSold |= 1u << k;
    return 1;
}

int32_t g64_podtour_helper(G64PodSlot *s) {
    int32_t price;
    if (s->helpers >= G64PE_HELPERS)
        return 0;
    price = g64pe_helper_price(s->helpers);
    if (price > s->money)
        return 0;
    s->money -= price;
    s->helpers++;
    return 1;
}

/* The circuit's racers: every racer with a place in its last race. */
static uint32_t circuit_racers(const G64PodSlot *s) {
    uint32_t in = 0;
    int32_t k;
    for (k = 0; k < G64PR_RACERS; k++)
        if (s->last[k] > 0)
            in |= 1u << k;
    return in;
}

void g64_podtour_result(G64PodSlot *s, const G64PTRecord *records, int32_t count, uint32_t seed, G64PTOutcome *out) {
    const G64PTRecord *me = NULL;
    int32_t level = g64_podtour_level(s), purse, k;
    memset(out, 0, sizeof *out);
    for (k = 0; k < count; k++)
        if (records[k].kind == 1 && me == NULL)
            me = &records[k];
    if (me == NULL || level < 0 || me->place < 1 || me->place > G64PE_RACERS * 2)
        return;
    out->place = me->place;
    purse = g64pe_purse(s->circuit, s->diff);
    /* The parts wear, the helpers mend, and the junkyard has new parts. */
    g64pe_wear(s->parts, me->hurt > 0 ? me->hurt : 0, me->blasts > 0 ? me->blasts : 0, s->helpers, seed);
    s->junkSeed = seed ^ (uint32_t)(level * 0x9E3779B9u) ^ (uint32_t)me->clock;
    if (s->junkSeed == 0)
        s->junkSeed = 1;
    s->junkSold = 0;
    if (me->finished && me->clock > 0 && me->clock <= G64_PODSAVE_TIME_MAX &&
        (s->best[level] == 0 || me->clock < s->best[level])) {
        s->best[level] = me->clock;
        s->bestRacer[level] = me->racer;
        out->best = 1;
    }
    out->prize = g64pe_prize(purse, s->split, me->place);
    s->money = money_add(s->money, out->prize);
    /* Too low a place: the race is run again, for a tenth of its purse. */
    if (me->place > G64PE_GO_ON) {
        out->cost = purse / 10 < s->money ? purse / 10 : s->money;
        s->money -= out->cost;
        return;
    }
    out->onward = 1;
    for (k = 0; k < count; k++) {
        const G64PTRecord *r = &records[k];
        if (r->racer < 0 || r->racer >= G64PR_RACERS || r->place < 1)
            continue;
        if (r->place <= 8)
            s->points[r->racer] += g64pePoints[r->place];
        if (s->points[r->racer] > 200)
            s->points[r->racer] = 200;
        s->last[r->racer] = r->place <= G64PE_RACERS ? r->place : G64PE_RACERS;
    }
    /* A win on a locked racer's home track opens that racer. */
    if (me->place == 1)
        for (k = 0; k < G64PR_RACERS; k++)
            if (g64peHome[k] == level && !(s->open & (1u << k))) {
                s->open |= 1u << k;
                out->newRacer = k + 1;
            }
    s->race++;
    if (s->race >= g64pe_races(s->circuit)) {
        int32_t order[G64PR_RACERS], n, place = 0, was[G64PE_CIRCUITS], *best = &s->progress.best[s->diff][s->circuit];
        g64pe_standings(s->points, s->last, circuit_racers(s), order, &n);
        for (k = 0; k < n && place == 0; k++)
            if (order[k] == me->racer)
                place = k + 1;
        if (place == 0)
            place = n + 1;
        out->circuitPlace = place;
        for (k = 0; k < G64PE_CIRCUITS; k++)
            was[k] = g64pe_circuit_open(&s->progress, s->diff, k);
        if (*best == 0 || place < *best)
            *best = place > G64PE_RACERS ? G64PE_RACERS : place;
        for (k = 0; k < G64PE_CIRCUITS; k++)
            if (!was[k] && g64pe_circuit_open(&s->progress, s->diff, k))
                out->newCircuit = k + 1;
        s->race = 0;
        memset(s->points, 0, sizeof s->points);
        memset(s->last, 0, sizeof s->last);
    }
}

int32_t g64_podtour_tracks(const G64PodSlot *s, int32_t out[G64PE_LEVELS]) {
    int32_t c, d, k, j, n = 0, open;
    for (c = 0; c < G64PE_CIRCUITS; c++) {
        for (d = 0, open = 0; d < G64PE_DIFFS; d++)
            open |= g64pe_circuit_open(&s->progress, d, c);
        if (!open)
            continue;
        for (k = 0; k < G64PE_RACES_MAX && g64peCircuits[c][k] >= 0; k++) {
            int32_t level = g64peCircuits[c][k];
            for (j = 0; j < n && out[j] != level; j++)
                ;
            if (j == n && n < G64PE_LEVELS)
                out[n++] = level;
        }
    }
    return n;
}

void g64_podtour_free_result(G64PodSlot *s, int32_t level, const G64PTRecord *records, int32_t count,
                             G64PTOutcome *out) {
    const G64PTRecord *me = NULL;
    int32_t k;
    memset(out, 0, sizeof *out);
    for (k = 0; k < count; k++)
        if (records[k].kind == 1 && me == NULL)
            me = &records[k];
    if (!s->used || me == NULL || level < 0 || level >= G64PE_LEVELS || me->place < 1 || me->place > G64PE_RACERS * 2)
        return;
    out->place = me->place;
    if (me->finished && me->clock > 0 && me->clock <= G64_PODSAVE_TIME_MAX && me->racer >= 0 &&
        me->racer < G64PR_RACERS && (s->best[level] == 0 || me->clock < s->best[level])) {
        s->best[level] = me->clock;
        s->bestRacer[level] = me->racer;
        out->best = 1;
    }
}
