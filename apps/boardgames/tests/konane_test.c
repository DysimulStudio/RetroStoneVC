/*
 * Konane: the rules' test (the boards, the opening removals, single and multiple jumps, no turning, stopping, the end
 * with no move, undo, the notation). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/konane.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static kngame G;
static knmove L[KN_MAX_MOVES];

static const knpos *pos(void) { return kn_pos(&G); }
static int nlegal(void) { return kn_legal(pos(), L); }
static int sq(const char *s) { return kn_square(pos()->n, s, NULL); }
static int at(const char *s) { return pos()->at[sq(s)]; }

static int has(const char *from, const char *to)
{
    int n = nlegal();
    for (int i = 0; i < n; i++)
        if (L[i].from == sq(from) && L[i].to == sq(to)) return 1;
    return 0;
}

/* a position after the opening on an 8 x 8 board: player 0's stones ("a1 c3"), player 1's, who moves */
static void setup(const char *zero, const char *one, int side)
{
    kn_new(&G, 8);
    knpos *p = &G.pos[0];
    memset(p->at, -1, sizeof p->at);
    p->opening = 2;
    p->side = (uint8_t)side;
    const char *list[2] = {zero, one};
    for (int c = 0; c < 2; c++)
        for (const char *t = list[c]; *t;) {
            int len, s = kn_square(8, t, &len);
            if (s < 0) { t++; continue; }
            p->at[s] = (int8_t)c;
            t += len;
        }
}

/* the boards: full, the colours alternating; player 0 on the squares whose x + y is odd */
static void test_board(void)
{
    for (int v = 0; v < KN_VARIANTS; v++) {
        int n = kn_size(v), ok = 1, count[2] = {0};
        kn_new(&G, n);
        for (int s = 0; s < n * n; s++) {
            ok &= pos()->at[s] == kn_owner(n, s) && pos()->at[s] == (((s % n + s / n) & 1) ? 0 : 1);
            count[pos()->at[s]]++;
        }
        CHECK(ok && count[0] == n * n / 2 && count[1] == n * n / 2);
        CHECK(pos()->side == 0 && pos()->opening == 0 && kn_winner(&G) < 0);
    }
    CHECK(kn_size(0) == 6 && kn_size(1) == 8 && kn_size(2) == 10);
    int len;
    CHECK(kn_square(8, "a1", &len) == 0 && len == 2 && kn_square(8, "h8", NULL) == 63);
    CHECK(kn_square(10, "j10", &len) == 99 && len == 3 && kn_square(8, "a9", NULL) < 0);
    CHECK(kn_square(8, "i1", NULL) < 0 && kn_square(6, "f6", NULL) == 35 && kn_square(6, "a7", NULL) < 0);
}

/* the opening: player 0 lifts a stone of theirs from the middle or a corner, player 1 one next to the hole */
static void test_opening(void)
{
    kn_new(&G, 8);
    CHECK(nlegal() == 4 && has("e4", "e4") && has("d5", "d5") && has("h1", "h1") && has("a8", "a8"));
    CHECK(!kn_script(&G, "d4") && !kn_script(&G, "a1") && !kn_script(&G, "c3"));   /* not theirs, not allowed */
    CHECK(!kn_script(&G, "b2-d2"));             /* no jumps before the removals */
    CHECK(kn_script(&G, "e4") && at("e4") < 0 && pos()->side == 1 && pos()->opening == 1);
    CHECK(nlegal() == 4 && has("e5", "e5") && has("e3", "e3") && has("d4", "d4") && has("f4", "f4"));
    CHECK(!kn_script(&G, "e6") && !kn_script(&G, "d5"));   /* not next to the hole; not theirs */
    CHECK(kn_script(&G, "e5") && at("e5") < 0 && pos()->side == 0 && pos()->opening == 2);
    /* now the jumps: into player 0's hole e4, from e2, c4 and g4 (e6's way is empty) */
    CHECK(nlegal() == 3 && has("e2", "e4") && has("c4", "e4") && has("g4", "e4"));
    kn_new(&G, 8);                              /* a corner: two neighbours */
    CHECK(kn_script(&G, "h1") && nlegal() == 2 && has("g1", "g1") && has("h2", "h2"));
    for (int v = 0; v < KN_VARIANTS; v += 2) {  /* 6 x 6 and 10 x 10: four choices too */
        kn_new(&G, kn_size(v));
        CHECK(nlegal() == 4);
    }
    kn_new(&G, 10);
    CHECK(has("f5", "f5") && has("e6", "e6") && has("j1", "j1") && has("a10", "a10"));
}

/* jumps: over an enemy stone next to it onto the empty square beyond; on in a straight line, never turning */
static void test_jumps(void)
{
    setup("a1", "a2 a4 a6 b3", 0);
    CHECK(nlegal() == 3 && has("a1", "a3") && has("a1", "a5") && has("a1", "a7"));
    CHECK(!has("a1", "c3"));                    /* a3 then right over b3: a turn, not allowed */
    CHECK(kn_script(&G, "a1-a5") && at("a2") < 0 && at("a4") < 0 && at("a5") == 0 && at("a6") == 1);
    CHECK(pos()->took[0] == 2 && pos()->side == 1);
    setup("a1", "a2 a4 a6 b3", 0);              /* stopping is allowed: one jump, then the other player's turn */
    CHECK(kn_script(&G, "a1-a3") && pos()->side == 1 && at("a4") == 1 && pos()->took[0] == 1);
    setup("a1", "a2 a4 a6 b3", 0);              /* written landing by landing */
    CHECK(kn_script(&G, "a1-a3-a5-a7") && pos()->took[0] == 3 && at("a7") == 0);
    setup("a1", "a2 a4 a6 b3", 0);
    CHECK(!kn_script(&G, "a1-a3-c3") && !kn_script(&G, "a1-a5-a3") && !kn_script(&G, "a1xa3xa3"));
    setup("a1 a3", "a2", 0);                    /* the square beyond taken: no jump */
    CHECK(nlegal() == 0);
    setup("a1 a2", "h8", 0);                    /* nor over one's own stone, nor diagonally */
    CHECK(nlegal() == 0);
    setup("c3", "d4 b2", 0);
    CHECK(nlegal() == 0);
    setup("d4", "d5 e4 d3 c4", 0);              /* all four ways */
    CHECK(nlegal() == 4 && has("d4", "d6") && has("d4", "f4") && has("d4", "d2") && has("d4", "b4"));
    setup("a1", "a2 a3", 0);                    /* two stones in a row cannot be jumped */
    CHECK(nlegal() == 0);
}

/* the end: the player to move with no jump loses; no draws (a whole game ends with a winner) */
static void test_end(void)
{
    setup("a1", "h8", 0);
    CHECK(kn_winner(&G) == 1);
    setup("a1", "a2", 1);
    CHECK(kn_winner(&G) == 0);
    setup("a1", "a2", 0);
    CHECK(kn_winner(&G) < 0 && kn_script(&G, "a1-a3") && kn_winner(&G) == 0);
    for (int v = 0; v < KN_VARIANTS; v++)
        for (int seed = 0; seed < 5; seed++) {  /* whole games: every jump takes a stone; the end has a winner */
            kn_new(&G, kn_size(v));
            int ok = 1;
            while (kn_winner(&G) < 0) {
                int n = nlegal();
                if (!kn_play(&G, L[(G.ply * 7 + seed * 3) % n])) { ok = 0; break; }
            }
            ok &= pos()->took[0] + pos()->took[1] >= G.ply - 2 && G.ply >= 2;
            ok &= kn_winner(&G) == !pos()->side;
            CHECK(ok);
        }
}

/* undo: back one move at a time, all the way to the start */
static void test_undo(void)
{
    kn_new(&G, 8);
    knpos start = *pos();
    CHECK(!kn_undo(&G));
    CHECK(kn_script(&G, "e4 e5 c4-e4"));
    CHECK(G.ply == 3 && pos()->took[0] == 1 && at("d4") < 0);
    int n = 0;
    while (kn_undo(&G)) n++;
    CHECK(n == 3 && !memcmp(pos(), &start, sizeof start));
    CHECK(!kn_script(&G, "z9") && !kn_script(&G, "e4-") && !kn_script(&G, "e4e5"));
}

/* ---- the notation's round trip: a move read from its text by the shell is taken only when reading it plays one move
 * and history() (konane.c: kn_move_text of that move) writes the same text back. The shell's two readers: script()
 * (a game's moves at its start: kn_script) and konane_show() (the bot's play: in play), copied from konane.c (SDL
 * there). */
static int read_show(kngame *g, const char *move)
{
    knmove l[KN_MAX_MOVES];
    int n = kn_pos(g)->n, nl = kn_legal(kn_pos(g), l), len = 0, a = kn_square(n, move, &len), b = a, k = -1;
    if (a >= 0 && (move[len] == '-' || move[len] == 'x')) {
        int j = len + 1;
        b = kn_square(n, move + j, &len);
        len += j;
    }
    for (int i = 0; b >= 0 && !move[len] && i < nl; i++)
        if (l[i].from == a && l[i].to == b) { k = i; break; }
    if (k < 0 || kn_winner(g) >= 0) return 0;
    kn_play(g, l[k]);
    return 1;
}

/* s read on g (show: by konane_show, else by script) and judged as the shell does: 1 taken; *played: the moves it
 * played, taken or not (the shell takes a refused text's moves back; the caller here) */
static int trip(kngame *g, int show, const char *s, int *played)
{
    int before = g->ply, ok = show ? read_show(g, s) : kn_script(g, s);
    char m[8] = "";
    *played = g->ply - before;
    if (ok && *played == 1) kn_move_text(kn_pos(g)->n, g->move[before], m, sizeof m);
    return ok && *played == 1 && !strcmp(m, s);
}

static int same(const knpos *a, const knpos *b)
{
    return !memcmp(a->at, b->at, sizeof a->at) && a->n == b->n && a->side == b->side && a->opening == b->opening &&
           a->took[0] == b->took[0] && a->took[1] == b->took[1];
}

/* g's move m by its text, read by both readers: exactly that move, taken, and taken back after */
static int trips_to(kngame *g, knmove m)
{
    char t[8];
    knpos want = *kn_pos(g);
    kn_make(&want, m);
    if (kn_move_text(kn_pos(g)->n, m, t, sizeof t) < 2) return 0;
    for (int show = 0; show < 2; show++) {
        int before = g->ply, played, ok = trip(g, show, t, &played);
        knmove got = g->move[before];
        int good = ok && got.from == m.from && got.to == m.to && same(kn_pos(g), &want);
        while (played-- > 0) kn_undo(g);
        if (!good || g->ply != before) return 0;
    }
    return 1;
}

/* a fixed game on board v from the start, move (7 * ply + 3) mod the legal count, to its end; at every position
 * every legal move's text read back by both readers to exactly that move. The moves checked, or -1; *longs: the
 * jumps of more than one stone among them, *tens: the moves with a rank of two digits */
static int round_trips(int v, int *positions, int *longs, int *tens)
{
    static knmove m[KN_MAX_MOVES];
    int checked = 0, n = kn_size(v);
    kn_new(&G, n);
    *positions = *longs = *tens = 0;
    while (kn_winner(&G) < 0) {
        int nl = kn_legal(pos(), m);
        (*positions)++;
        for (int i = 0; i < nl; i++, checked += 2) {
            int8_t over[KN_MAX_N];
            if (!trips_to(&G, m[i])) return -1;
            *longs += kn_jumped(pos(), m[i], over) > 1;
            *tens += m[i].from >= 9 * n || m[i].to >= 9 * n;
        }
        if (!kn_play(&G, m[(7u * (unsigned)G.ply + 3u) % (unsigned)nl])) return -1;
    }
    return checked;
}

/* a form the readers take, wholly or in part, and the round trip refuses, read by both on the game as it is: 1 when
 * it is so, script() played at least `least` moves of it, and the game is back where it was once they are taken
 * back */
static int refused(const char *s, int least)
{
    int all = 1, ply = G.ply;
    knpos was = *pos();
    for (int show = 0; show < 2; show++) {
        int played;
        all &= !trip(&G, show, s, &played) && (show || played >= least);
        while (played-- > 0) kn_undo(&G);
        all &= G.ply == ply && same(pos(), &was);
    }
    return all;
}

static int text_is(int n, const char *from, const char *to, int cap, const char *want)
{
    char t[8] = "x";
    knmove m = {(int8_t)kn_square(n, from, NULL), (int8_t)kn_square(n, to, NULL)};
    return kn_move_text(n, m, t, cap) == (int)strlen(want) && !strcmp(t, want);
}

/* the notation: a removal's square, a jump's two squares with "-" (a longer one too); none off the board, no room */
static void test_notation(void)
{
    char t[8] = "x";
    CHECK(text_is(8, "e4", "e4", 8, "e4") && text_is(8, "c4", "e4", 8, "c4-e4") && text_is(8, "a1", "a7", 8, "a1-a7"));
    CHECK(text_is(10, "a10", "a10", 8, "a10") && text_is(10, "b10", "h10", 8, "b10-h10") &&
          text_is(10, "j8", "j10", 8, "j8-j10") && text_is(6, "f6", "f2", 8, "f6-f2"));
    CHECK(kn_move_text(6, (knmove){36, 36}, t, 8) == 0 && !t[0]);
    CHECK(kn_move_text(8, (knmove){0, 64}, t, 8) == 0 && !t[0] && kn_move_text(8, (knmove){-1, 2}, t, 8) == 0);
    CHECK(kn_move_text(11, (knmove){0, 2}, t, 8) == 0 && kn_move_text(0, (knmove){0, 0}, t, 8) == 0);
    t[0] = 'x';
    CHECK(kn_move_text(8, (knmove){0, 2}, t, 7) == 0 && !t[0] && kn_move_text(8, (knmove){0, 2}, NULL, 8) == 0);

    /* the round trip over every legal move of every position of a fixed game, on each board */
    for (int v = 0; v < KN_VARIANTS; v++) {
        int positions, longs, tens, moves = round_trips(v, &positions, &longs, &tens);
        printf("konane round trip, board %d: %d positions, %d moves read back, %d longer jumps and %d with a rank of "
               "two digits among them, ended at ply %d\n", kn_size(v), positions, moves, longs, tens, G.ply);
        CHECK(moves > 0 && positions > 10 && longs > 0 && (v < 2 || tens > 0));
    }

    /* the sent forms, taken by both readers */
    int played;
    kn_new(&G, 8);
    CHECK(trip(&G, 1, "e4", &played) && trip(&G, 0, "e5", &played) && trip(&G, 1, "c4-e4", &played));
    setup("a1", "a2 a4 a6 b3", 0);
    CHECK(trip(&G, 0, "a1-a5", &played) && played == 1 && pos()->took[0] == 2);
    setup("a1", "a2 a4 a6 b3", 0);
    CHECK(trip(&G, 1, "a1-a7", &played) && played == 1 && pos()->took[0] == 3);

    /* the readers' lenient forms: konane_show() takes a removal written "e4-e4" or "e4xe4" (script() does not);
     * both take a jump written "c4xe4", and script() a longer one landing by landing ("a1-a3-a5", "a1xa3xa5"); script()
     * also reads two moves with a space between, leaves spaces around a move, and plays a move before failing on what
     * follows it. None round-trips. */
    kn_new(&G, 8);
    CHECK(refused("e4-e4", 0) && refused("e4xe4", 0) && refused("e4 ", 1) && refused(" e4", 1));
    CHECK(refused("e4 e5", 2) && refused("e4 zz", 1) && refused("e4 e4", 1));
    CHECK(refused("e04", 0) && refused("E4", 0) && refused("e9", 0) && refused("i4", 0) && refused("d4", 0));
    CHECK(refused("e4-", 0) && refused("e4e5", 0) && refused("", 0) && refused("c4-e4", 0));
    kn_script(&G, "e4 e5");
    CHECK(refused("c4xe4", 0) && refused("c4-e4 ", 1) && refused("c4-e4-", 0) && refused("c4--e4", 0));
    CHECK(refused("c4-e4x", 0) && refused("c4", 0) && refused("c4-c4", 0) && refused("c4-e4-g4", 0));
    setup("a1", "a2 a4 a6 b3", 0);
    CHECK(refused("a1-a3-a5", 0) && refused("a1xa3xa5", 0) && refused("a1-a3xa5", 0) && refused("a1xa5", 0));
    CHECK(refused("a1-a3-a5-a7", 0) && refused("a1-a5-a7", 0) && refused("a1-a3-c3", 0) && refused("a1-a5-a3", 0));
    kn_new(&G, 6);
    CHECK(refused("a10", 0) && refused("g1", 0) && trip(&G, 1, "f1", &played) && played == 1);
    setup("a1", "a2", 0);
    CHECK(trip(&G, 1, "a1-a3", &played) && kn_winner(&G) == 0 && refused("a2", 0) && refused("a3-a1", 0));
}

int main(void)
{
    test_board();
    test_opening();
    test_jumps();
    test_end();
    test_undo();
    test_notation();
    printf("konane: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
