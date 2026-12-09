/*
 * The Marienbad game (Nim): the rules' test (src/games/nim_rules.c). The layouts (Marienbad's 1 3 5 7, the random
 * ones), legal and illegal takes, the turn, misere and normal play's ends, undo, the notation, the winning strategy,
 * and whole random games from seeds; the count read bounded, the notation's round trip (history()). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/nim.h"

static int checks, failed;

#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static uint32_t rng = 12345;
static int rnd(int n)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (int)(rng % (uint32_t)n);
}

/* a random legal move: a row with matches, a random non-empty subset of them */
static void random_move(const nim_game *g, int *row, int *mask)
{
    do *row = rnd(g->rows); while (!g->mask[*row]);
    do *mask = g->mask[*row] & rnd(256); while (!*mask);
}

/* plays the strategy against random moves: the strategist (player who) must win from a winning start */
static int strategy_wins(int variant, uint32_t seed, int who)
{
    nim_game g;
    nim_new(&g, variant, seed);
    while (nim_status(&g) == NIM_PLAY) {
        int row, mask;
        if (g.turn == who) {
            if (!nim_best(&g, &row, &mask)) return -1;   /* the strategist faces a lost position */
        } else {
            random_move(&g, &row, &mask);
        }
        if (!nim_play(&g, row, mask)) return -2;
    }
    return nim_status(&g) == NIM_WIN0 + who;
}

/* ---- the count read bounded: a count past the longest row refused as it is read, never grown past int ---------- */
/* nim_script as it read before the bound (a copy, with its helper): fed counts of 9 digits at most here, where it
 * cannot overflow */
static int old_rightmost(uint8_t mask, int take)
{
    int m = 0;
    for (int i = 7; i >= 0 && take > 0; i--)
        if (mask >> i & 1) m |= 1 << i, take--;
    return m;
}

static int old_script(nim_game *g, const char *s)
{
    while (*s) {
        while (*s == ' ') s++;
        if (!*s) break;
        if (*s < 'a' || *s > 'a' + NIM_ROWS - 1) return 0;
        int row = *s++ - 'a', mask = 0;
        if (row >= g->rows) return 0;
        if (*s == ':') {
            for (s++; *s >= '0' && *s <= '7'; s++) mask |= 1 << (*s - '0');
        } else {
            int k = 0;
            for (; *s >= '0' && *s <= '9'; s++) k = 10 * k + (*s - '0');
            if (k < 1 || k > nim_count(g->mask[row])) return 0;
            mask = old_rightmost(g->mask[row], k);
        }
        if (!nim_play(g, row, mask)) return 0;
    }
    return 1;
}

static int same_game(const nim_game *a, const nim_game *b)
{
    int same = a->n == b->n && a->turn == b->turn && a->rows == b->rows && a->taken[0] == b->taken[0] &&
               a->taken[1] == b->taken[1];
    for (int r = 0; r < NIM_ROWS; r++) same &= a->mask[r] == b->mask[r];
    for (int i = 0; i < a->n && same; i++) same &= a->move[i].row == b->move[i].row && a->move[i].mask == b->move[i].mask;
    return same;
}

/* s read by both on copies of g: the same answer, the same game after */
static int reads_alike(const nim_game *g, const char *s)
{
    nim_game a = *g, b = *g;
    return nim_script(&a, s) == old_script(&b, s) && same_game(&a, &b);
}

/* k in `digits` digits (1 to 9), zeros first */
static const char *padded(int digits, int k, char out[10])
{
    for (int i = digits - 1; i >= 0; i--, k /= 10) out[i] = (char)('0' + k % 10);
    out[digits] = 0;
    return out;
}

static int bounded_count(void)
{
    static const char *after[3] = {"", " a1", "c1"};
    nim_game pos[3];
    char s[80], num[10];
    int alike = 1, tried = 0;
    nim_new(&pos[0], NIM_MARIENBAD, 1);
    nim_new(&pos[1], NIM_MARIENBAD, 1);
    nim_script(&pos[1], "d:13 c1");             /* rows partly taken, a gap in row d */
    nim_new(&pos[2], NIM_RANDOM, 7);
    for (int p = 0; p < 3; p++)
        for (int row = 0; row < 6; row++)
            for (int x = 0; x < 3; x++) {
                for (int v = 0; v < 1110; v++) {  /* every count of 1 to 3 digits, leading zeros too */
                    int digits = v < 10 ? 1 : v < 110 ? 2 : 3, k = v < 10 ? v : v < 110 ? v - 10 : v - 110;
                    snprintf(s, sizeof s, "%c%s%s", 'a' + row, padded(digits, k, num), after[x]);
                    alike &= reads_alike(&pos[p], s);
                    tried++;
                }
                for (int c = 0; c <= 9; c++)    /* a count of one digit after zeros, 2 to 9 digits in all */
                    for (int digits = 2; digits <= 9; digits++, tried++) {
                        snprintf(s, sizeof s, "%c%s%s", 'a' + row, padded(digits, c, num), after[x]);
                        alike &= reads_alike(&pos[p], s);
                    }
                static const char *const NINE[] = {"123456789", "999999999", "100000000", "000000008", "87654321",
                                                   "10000", "0000009", "214748364"};
                for (int i = 0; i < (int)(sizeof NINE / sizeof NINE[0]); i++, tried++) {
                    snprintf(s, sizeof s, "%c%s%s", 'a' + row, NINE[i], after[x]);
                    alike &= reads_alike(&pos[p], s);
                }
            }
    printf("nim bounded count: %d texts read alike before and after the bound\n", tried);
    return alike;
}

/* a count of `digits` digits, the first not a zero, on row d: refused with nothing played (after a move before it,
 * that one alone played, as before) */
static int long_refused(int digits, char fill)
{
    static const char BIG[] = "2147483648";      /* (2^31: past int at once, repeated) */
    char s[80] = "d1";
    nim_game g;
    nim_new(&g, NIM_MARIENBAD, 1);
    for (int i = 2; i <= digits; i++) s[i] = fill;
    s[digits + 1] = 0;
    int ok = (int)strlen(s) == digits + 1 && !nim_script(&g, s) && g.n == 0 && nim_left(&g) == 16;
    strcpy(s, "b1 d");
    for (int i = 0; i < digits; i++) s[4 + i] = BIG[i % 10];
    s[4 + digits] = 0;
    ok &= (int)strlen(s) == digits + 4 && !nim_script(&g, s) && g.n == 1 && nim_left(&g) == 15;
    return ok;
}

/* ---- the notation's round trip: a move read from its text by the shell is taken only when reading it plays one move
 * and history() (nim.c: nim_move_text of that move) writes the same text back. The shell's two readers, script() (a
 * game's moves at its start: nim_script) and nim_show() (the bot's play: in play), history() and the bot's writer
 * (nim_bot.c), copied from nim.c and nim_bot.c (SDL there). */
static int read_show(nim_game *g, const char *move)
{
    nim_game t = *g;
    if (nim_status(g) != NIM_PLAY || !nim_script(&t, move) || t.n != g->n + 1) return 0;
    nim_play(g, t.move[g->n].row, t.move[g->n].mask);   /* (take: a take refused is a sound, the text taken) */
    return 1;
}

static int history_of(const nim_game *g, int i, char *move, int cap)
{
    if (move && i >= 0 && i < g->n) nim_move_text(g, i, move, cap);
    return g->n;
}

static void bot_text(int row, int take, char *move, int cap) { snprintf(move, (size_t)cap, "%c%d", 'a' + row, take); }

/* s read on g (show: by nim_show, else by script) and judged as the shell does: 1 taken; *played: the moves it
 * played, taken or not (the caller takes them back) */
static int trip(nim_game *g, int show, const char *s, int *played)
{
    int before = g->n, took = show ? read_show(g, s) : nim_script(g, s);
    char m[64] = "";
    *played = g->n - before;
    if (took && *played == 1) history_of(g, before, m, sizeof m);
    return took && *played == 1 && history_of(g, -1, NULL, 0) == before + 1 && !strcmp(m, s);
}

/* the take of `mask` from `row` by its text, read by both readers to exactly that take, then taken back; the text is
 * the bot's when the take is the rightmost matches. *counted: written as a count */
static int trips_to(nim_game *g, int row, int mask, int *counted)
{
    char t[11], bt[16];
    nim_game was = *g, want = *g;
    if (!nim_play(&want, row, mask)) return 0;
    int len = nim_move_text(&want, g->n, t, sizeof t);   /* (exactly the room it asks for) */
    *counted = old_rightmost(g->mask[row], nim_count((uint8_t)mask)) == mask;
    bot_text(row, nim_count((uint8_t)mask), bt, sizeof bt);
    if (len < 2 || len > 10 || len != (int)strlen(t) || (*counted ? strcmp(t, bt) : t[1] != ':')) return 0;
    for (int show = 0; show < 2; show++) {
        int played, took = trip(g, show, t, &played), good = took && same_game(g, &want);
        while (played-- > 0) nim_undo(g);
        if (!good || !same_game(g, &was)) return 0;
    }
    return 1;
}

/* fixed games of `variant` from seeds 1..seeds, move (7 * n + 3) mod the legal count; at every position every row's
 * every non-empty set of the matches left read back by both readers. The takes checked, or -1; *counts: those
 * written as a count, *places: as places, *longest: the longest text */
static int round_trips(int variant, int seeds, int *positions, int *counts, int *places, int *longest)
{
    int checked = 0;
    for (int seed = 1; seed <= seeds; seed++) {
        nim_game g, again;
        nim_new(&g, variant, (uint32_t)seed);
        while (nim_status(&g) == NIM_PLAY) {
            int legal = 0;
            (*positions)++;
            for (int r = 0; r < g.rows; r++)
                for (int m = g.mask[r]; m; m = (m - 1) & g.mask[r], legal++, checked += 2) {
                    int counted;
                    char t[11];
                    if (!trips_to(&g, r, m, &counted)) {
                        printf("nim round trip: variant %d seed %d move %d row %d mask %#x\n", variant, seed, g.n, r, m);
                        fflush(stdout);
                        return -1;
                    }
                    *counts += counted;
                    *places += !counted;
                    nim_game w = g;
                    nim_play(&w, r, m);
                    int len = nim_move_text(&w, g.n, t, sizeof t);
                    if (len > *longest) *longest = len;
                }
            int k = (int)((7u * (unsigned)g.n + 3u + 13u * (unsigned)seed) % (unsigned)legal);
            for (int r = 0; r < g.rows; r++)
                for (int m = g.mask[r]; m; m = (m - 1) & g.mask[r])
                    if (k-- == 0) nim_play(&g, r, m);
        }
        /* the whole game sent: every move's text played again from the same start, the two readers in turn */
        nim_new(&again, variant, (uint32_t)seed);
        int n = history_of(&g, -1, NULL, 0), ok = n == g.n;
        for (int i = 0; i < n && ok; i++) {
            char t[64] = "";
            int played;
            history_of(&g, i, t, sizeof t);
            ok = trip(&again, i % 2, t, &played);
        }
        if (!ok || !same_game(&again, &g) || nim_status(&again) != nim_status(&g)) return -1;
    }
    return checked;
}

/* a form the readers take, wholly or in part, or refuse, read by both on g: 1 when the round trip refuses it,
 * script() played at least `least` moves of it, and g is as it was once they are taken back */
static int refused(nim_game *g, const char *s, int least)
{
    int all = 1;
    nim_game was = *g;
    for (int show = 0; show < 2; show++) {
        int played;
        all &= !trip(g, show, s, &played) && (show || played >= least);
        while (played-- > 0) nim_undo(g);
        all &= same_game(g, &was);
    }
    return all;
}

static int text_is(const nim_game *g, int i, const char *want)
{
    char t[11] = "x";
    return nim_move_text(g, i, t, sizeof t) == (int)strlen(want) && !strcmp(t, want);
}

static void notation(void)
{
    nim_game g;
    char t[16] = "x";
    int played;

    /* the writer: the count when the take is the rightmost matches left, else the places, from the left */
    nim_new(&g, NIM_MARIENBAD, 1);
    CHECK(nim_script(&g, "d:56 d:4 c:0 c:24 b3 a1 d:13") && g.n == 7);
    CHECK(text_is(&g, 0, "d2") && text_is(&g, 1, "d1") && text_is(&g, 2, "c:0") && text_is(&g, 3, "c:24") &&
          text_is(&g, 4, "b3") && text_is(&g, 5, "a1") && text_is(&g, 6, "d:13"));
    nim_new(&g, NIM_MARIENBAD, 1);
    CHECK(nim_script(&g, "d:0123456") && text_is(&g, 0, "d7") && nim_undo(&g) && nim_script(&g, "d:012345") &&
          text_is(&g, 0, "d:012345"));
    t[0] = 'x';
    CHECK(nim_move_text(&g, 0, t, 10) == 0 && !t[0] && nim_move_text(&g, 0, NULL, 11) == 0);
    t[0] = 'x';
    CHECK(nim_move_text(&g, 1, t, 11) == 0 && !t[0] && nim_move_text(&g, -1, t, 11) == 0 && !t[0] &&
          nim_move_text(&g, 0, t, 0) == 0);
    t[0] = 'x';
    CHECK(nim_move_text(NULL, 0, t, 11) == 0 && !t[0]);

    /* every take of every position of fixed games, each variant, by both readers; the whole games sent */
    for (int v = 0; v < NIM_VARIANTS; v++) {
        int positions = 0, counts = 0, places = 0, longest = 0;
        int moves = round_trips(v, v < NIM_RANDOM ? 4 : 60, &positions, &counts, &places, &longest);
        printf("nim round trip, variant %d: %d positions, %d takes read back, %d written as a count and %d as places, "
               "the longest %d characters\n", v, positions, moves, counts, places, longest);
        /* (a take of a whole row is its rightmost matches: written as places, 7 of a row of 8 at most, 9 characters) */
        CHECK(moves > 0 && positions > 10 && counts > 0 && places > 0 && longest == (v < NIM_RANDOM ? 8 : 9));
    }

    /* the random rows: the same from the same seed, misere or normal */
    int same = 1;
    for (uint32_t seed = 0; seed < 200; seed++) {
        nim_game a, b, c;
        nim_new(&a, NIM_RANDOM, seed * 7919u);
        nim_new(&b, NIM_RANDOM, seed * 7919u);
        nim_new(&c, NIM_RANDOM_NORMAL, seed * 7919u);
        same &= same_game(&a, &b) && a.rows == c.rows && !memcmp(a.start, b.start, sizeof a.start) &&
                !memcmp(a.start, c.start, sizeof a.start);
    }
    CHECK(same);

    /* the sent forms, by both readers */
    nim_new(&g, NIM_MARIENBAD, 1);
    CHECK(trip(&g, 0, "d3", &played) && trip(&g, 1, "b:0", &played) && trip(&g, 1, "d:02", &played) &&
          trip(&g, 0, "c5", &played) && g.n == 4);

    /* refused: forms the readers take, wholly or in part, written otherwise; what is not a take */
    nim_new(&g, NIM_MARIENBAD, 1);
    CHECK(refused(&g, "d03", 1) && refused(&g, "d:456", 1) && refused(&g, "d:310", 1) && refused(&g, "d:0013", 1) &&
          refused(&g, "b:001", 1) && refused(&g, "d:6543210", 1) && refused(&g, "d00000000003", 1));
    CHECK(refused(&g, "d3c2", 2) && refused(&g, "b:01c2", 2) && refused(&g, "d3 c2", 2) && refused(&g, "d3 ", 1) &&
          refused(&g, " d3", 1) && refused(&g, "d3x", 1));
    CHECK(refused(&g, "d", 0) && refused(&g, "d0", 0) && refused(&g, "d:", 0) && refused(&g, "d:8", 0) &&
          refused(&g, "e1", 0) && refused(&g, "b:310", 0) && refused(&g, "b:0013", 0) && refused(&g, "d8", 0) &&
          refused(&g, "D3", 0) && refused(&g, "", 0) && refused(&g, ":", 0) && refused(&g, "d-3", 0) &&
          refused(&g, "d99999999999999999999", 0) && refused(&g, "a2", 0));
    CHECK(trip(&g, 0, "d3", &played));          /* (and the first is still there to take) */
    CHECK(refused(&g, "d:6", 0) && refused(&g, "d:3", 1) && trip(&g, 1, "d1", &played) &&
          text_is(&g, 1, "d1") && g.mask[3] == 0x07);
    /* the game over: nothing more taken */
    nim_new(&g, NIM_MARIENBAD, 1);
    CHECK(nim_script(&g, "a1 b3 c5 d7") && nim_status(&g) != NIM_PLAY && refused(&g, "d1", 0) &&
          refused(&g, "a1", 0));
}

int main(void)
{
    nim_game g;

    /* Marienbad: 1, 3, 5, 7 matches from the top; misere; ivory first */
    nim_new(&g, NIM_MARIENBAD, 1);
    CHECK(g.rows == 4 && g.start[0] == 1 && g.start[1] == 3 && g.start[2] == 5 && g.start[3] == 7);
    CHECK(g.mask[3] == 0x7f && nim_left(&g) == 16 && g.misere && g.turn == 0 && nim_status(&g) == NIM_PLAY);
    nim_new(&g, NIM_MARIENBAD_NORMAL, 1);
    CHECK(g.rows == 4 && !g.misere && nim_left(&g) == 16);

    /* the random layouts: 3 to 5 rows of 1 to 8, the shortest at the top, the same for the same seed */
    int ok = 1, rows_seen = 0;
    for (uint32_t seed = 1; seed < 400; seed++) {
        nim_game a, b;
        nim_new(&a, NIM_RANDOM, seed);
        nim_new(&b, NIM_RANDOM_NORMAL, seed);
        ok &= a.rows >= 3 && a.rows <= 5 && a.misere && !b.misere && a.rows == b.rows;
        rows_seen |= 1 << a.rows;
        for (int r = 0; r < a.rows; r++) {
            ok &= a.start[r] >= 1 && a.start[r] <= NIM_LONG && a.start[r] == b.start[r];
            ok &= a.mask[r] == (1 << a.start[r]) - 1;
            if (r) ok &= a.start[r - 1] <= a.start[r];
        }
    }
    CHECK(ok && rows_seen == (1 << 3 | 1 << 4 | 1 << 5));

    /* a take: any number from one row, the matches that are there */
    nim_new(&g, NIM_MARIENBAD, 1);
    CHECK(!nim_legal(&g, 0, 0) && !nim_legal(&g, 0, 2) && !nim_legal(&g, 4, 1) && !nim_legal(&g, -1, 1));
    CHECK(nim_legal(&g, 3, 0x7f) && nim_legal(&g, 2, 0x15) && !nim_legal(&g, 2, 0x20));
    CHECK(nim_play(&g, 2, 0x15) && g.mask[2] == 0x0a && g.taken[0] == 3 && g.turn == 1 && nim_left(&g) == 13);
    CHECK(!nim_play(&g, 2, 0x01) && g.turn == 1);                   /* taken already */
    CHECK(nim_play(&g, 3, 0x40) && g.taken[1] == 1 && g.turn == 0);

    /* misere: who takes the last match loses */
    CHECK(nim_script(&g, "a1 b3 c2 d6") && nim_left(&g) == 0);   /* ebony took the last */
    CHECK(nim_status(&g) == NIM_WIN0 && !nim_play(&g, 0, 1));
    nim_new(&g, NIM_MARIENBAD, 1);
    CHECK(nim_script(&g, "d7 c5 b3") && nim_status(&g) == NIM_PLAY && nim_script(&g, "a1"));
    CHECK(nim_status(&g) == NIM_WIN0);                              /* ebony took the last one */
    /* normal play: who takes the last match wins */
    nim_new(&g, NIM_MARIENBAD_NORMAL, 1);
    CHECK(nim_script(&g, "d7 c5 b3 a1") && nim_status(&g) == NIM_WIN1);
    nim_new(&g, NIM_MARIENBAD_NORMAL, 1);
    CHECK(nim_script(&g, "d7 c5 b3 a1") && !nim_script(&g, "a1"));

    /* the notation: places from the left; a count takes the rightmost; bad words */
    nim_new(&g, NIM_MARIENBAD, 1);
    CHECK(nim_script(&g, "d:036") && g.mask[3] == 0x36 && nim_script(&g, "d2") && g.mask[3] == 0x06);
    CHECK(!nim_script(&g, "e1") && !nim_script(&g, "a2") && !nim_script(&g, "b0") && !nim_script(&g, "x"));

    /* undo: back to the start, the turn and the counts too */
    nim_new(&g, NIM_MARIENBAD, 1);
    CHECK(nim_script(&g, "d3 b:1 c5"));
    CHECK(nim_undo(&g) && g.turn == 0 && g.mask[2] == 0x1f && g.taken[0] == 3 && g.taken[1] == 1);
    CHECK(nim_undo(&g) && nim_undo(&g) && !nim_undo(&g) && nim_left(&g) == 16 && g.taken[0] == 0 && g.turn == 0);
    CHECK(nim_script(&g, "d7 c5 b3 a1") && nim_undo(&g) && nim_status(&g) == NIM_PLAY && g.mask[0] == 1);

    /* the strategy: Marienbad's 1 3 5 7 is lost for the first player (its nim-sum is zero), in both plays */
    nim_new(&g, NIM_MARIENBAD, 1);
    int row, mask;
    CHECK(!nim_best(&g, &row, &mask));
    nim_new(&g, NIM_MARIENBAD_NORMAL, 1);
    CHECK(!nim_best(&g, &row, &mask));
    CHECK(nim_script(&g, "d1") && nim_best(&g, &row, &mask) && row == 0 && mask == 1);   /* 1 3 5 6: take the 1 */
    /* misere's end: three single matches lose for the one to move; a big row is cut to leave an odd number */
    nim_new(&g, NIM_MARIENBAD, 1);
    CHECK(nim_script(&g, "a1 b2 c4 d6") && !nim_best(&g, &row, &mask));
    nim_new(&g, NIM_MARIENBAD, 1);
    CHECK(nim_script(&g, "b2 c4 d3") && nim_best(&g, &row, &mask) && row == 3 && nim_count((uint8_t)mask) == 4);
    nim_new(&g, NIM_MARIENBAD, 1);
    CHECK(nim_script(&g, "a1 b2 c4 d3") && nim_best(&g, &row, &mask) && row == 3 && nim_count((uint8_t)mask) == 3);

    /* the strategy wins from winning starts against random play: the second player at Marienbad, whoever can win a
     * random layout */
    ok = 1;
    for (uint32_t seed = 1; seed <= 300; seed++) {
        ok &= strategy_wins(NIM_MARIENBAD, seed, 1) == 1;
        ok &= strategy_wins(NIM_MARIENBAD_NORMAL, seed, 1) == 1;
        for (int v = NIM_RANDOM; v <= NIM_RANDOM_NORMAL; v++) {
            nim_new(&g, v, seed);
            int first_wins = nim_best(&g, &row, &mask);
            ok &= strategy_wins(v, seed, !first_wins) == 1;
        }
    }
    CHECK(ok);

    /* whole random games from seeds: every match taken once, the counts add up, undo goes back to the start */
    ok = 1;
    for (uint32_t seed = 1; seed <= 500; seed++) {
        int v = (int)(seed % NIM_VARIANTS);
        nim_new(&g, v, seed);
        int total = nim_left(&g), moves = 0;
        while (nim_status(&g) == NIM_PLAY) {
            random_move(&g, &row, &mask);
            int t = g.turn;
            ok &= nim_play(&g, row, mask) && g.turn == !t;
            moves++;
        }
        ok &= g.taken[0] + g.taken[1] == total && g.n == moves && nim_left(&g) == 0;
        int last = (moves - 1) & 1;
        ok &= nim_status(&g) == NIM_WIN0 + (g.misere ? !last : last);
        while (nim_undo(&g)) {}
        ok &= nim_left(&g) == total && g.turn == 0 && g.taken[0] == 0 && g.taken[1] == 0;
    }
    CHECK(ok);

    /* the count read bounded: 1 to 9 digits read as before; 10 to 62, the first not a zero, refused with nothing of
     * the move played (sanitized: no overflow); leading zeros read as before ("d03": 3) */
    CHECK(bounded_count());
    ok = 1;
    for (int digits = 10; digits <= 62; digits++) ok &= long_refused(digits, '9') && long_refused(digits, '0');
    CHECK(ok && long_refused(20, '7') && long_refused(62, '9'));
    nim_new(&g, NIM_MARIENBAD, 1);
    CHECK(nim_script(&g, "d03") && g.n == 1 && g.mask[3] == 0x0f && nim_script(&g, "c0000000000002") &&
          g.mask[2] == 0x07);

    notation();

    printf("nim: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
