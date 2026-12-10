/*
 * Ring and Fork's rules test (src/games/havannah_rules.c, no SDL): the board (its cells, corners, sides, the
 * notation), the three shapes (a ring round an empty cell, round the other's stone, round one's own; no ring round a
 * rim cell, nor a triangle, a rhombus or a horseshoe open to the rim; a bridge along a side; a fork, and two sides
 * with a corner that is not one), the swap, undo, the winner's shape lit, then random games (each ends at its first
 * shape or in a draw on a full board).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/havannah.h"

static hvgame G;
static int fails, checks;

#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static int C(int q, int r) { return (r + G.n - 1) * HV_W + q + G.n - 1; }   /* a cell from the middle */

static void board(int n) { hv_new(&G, n, 0); }

static void put(int p, int q, int r) { G.cell[C(q, r)] = (uint8_t)(p + 1); }

static int shapes(int p) { return hv_shapes(G.n, G.cell, p, -1); }

static void fresh(int n, int swap, const char *moves)
{
    hv_new(&G, n, swap);
    if (!hv_script(&G, moves)) printf("bad script: %s\n", moves);
}

/* the six cells round (q, r) */
static void flower(int p, int q, int r)
{
    for (int i = 0; i < 6; i++) put(p, q + HV_DX[i], r + HV_DY[i]);
}

/* ---- the notation's round trip: a move read from its text by the shell is taken only when reading it plays one move
 * and history() (havannah.c: hv_name of that move) writes the same text back. The shell's two readers: script() (a
 * game's moves at its start: hv_script) and havannah_show() (the bot's play: in play), and history(), copied from
 * havannah.c (SDL there; the stone's animation left out). The bot writes with hv_name too (havannah_bot.c). */
static int read_show(hvgame *g, const char *move)
{
    int len, m = hv_cell(g->n, move, &len);
    if (g->winner >= 0 || m == HV_NONE || move[len]) return 0;
    if (m == HV_SWAP ? !hv_can_swap(g) : !hv_legal(g, m)) return 0;
    return m == HV_SWAP ? hv_swap(g) : hv_play(g, m);
}

static int history_of(const hvgame *g, int i, char *move, int cap)
{
    if (move && i >= 0 && i < g->nmoves) hv_name(g->move[i], move, cap);
    return g->nmoves;
}

static int side_of(int variant) { return variant % 2 ? 8 : 6; }   /* havannah.c's start(): the swap from 2 on */

/* s read on g (show: by havannah_show, else by script) and judged as the shell does: 1 taken; *played: the moves it
 * played, taken or not (the caller takes them back) */
static int trip(hvgame *g, int show, const char *s, int *played)
{
    char in[24] = {0}, t[64] = "";              /* hv_cell reads a cell's second character before the first is
                                                 * judged: a zeroed block, as the shell's MOVE is never empty */
    size_t n = strlen(s);
    *played = 0;
    if (n >= 16) return 0;
    memcpy(in, s, n);
    int before = g->nmoves, took = show ? read_show(g, in) : hv_script(g, in);
    *played = g->nmoves - before;
    if (took && *played == 1) history_of(g, before, t, sizeof t);
    return took && *played == 1 && history_of(g, -1, NULL, 0) == before + 1 && !strcmp(t, s);
}

static int same(const hvgame *a, const hvgame *b)
{
    return a->n == b->n && a->swap == b->swap && a->nmoves == b->nmoves && a->winner == b->winner &&
           a->how == b->how && !memcmp(a->cell, b->cell, sizeof a->cell) &&
           !memcmp(a->move, b->move, sizeof a->move[0] * (size_t)a->nmoves);
}

/* g's move m (a cell or HV_SWAP) by its text, read by both readers: exactly that move, taken, and taken back after */
static int trips_to(hvgame *g, int m)
{
    char t[8];
    hvgame was = *g, want = *g;
    if (!(m == HV_SWAP ? hv_swap(&want) : hv_play(&want, m))) return 0;
    int len = hv_name(m, t, sizeof t);
    if (len < 2 || len > 4 || (m == HV_SWAP) != (len == 4)) return 0;
    for (int show = 0; show < 2; show++) {
        int played, took = trip(g, show, t, &played), good = took && same(g, &want);
        while (played-- > 0) hv_undo(g);
        if (!good || !same(g, &was)) return 0;
    }
    return 1;
}

/* a form the readers take, wholly or in part, or refuse, read by both on g: 1 when the round trip refuses it, script()
 * played at least `least` moves of it, and g is as it was once they are taken back */
static int not_taken(hvgame *g, const char *s, int least)
{
    int all = 1;
    hvgame kept = *g;
    for (int show = 0; show < 2; show++) {
        int played;
        all &= !trip(g, show, s, &played) && (show || played >= least);
        while (played-- > 0) hv_undo(g);
        all &= same(g, &kept);
    }
    if (!all) printf("havannah: \"%s\" taken where it should not be\n", s);
    return all;
}

/* at g, every cell's text and the swap's read back by both readers: to that move when it may be played, else refused.
 * 0: one was not; *marks: the moves read back */
static int every_move(hvgame *g, int *marks)
{
    for (int c = 0; c < HV_SQ; c++) {
        char s[8];
        if (!hv_valid(g->n, c)) continue;
        hv_name(c, s, sizeof s);
        if (hv_legal(g, c) ? !trips_to(g, c) : !not_taken(g, s, 0)) {
            printf("havannah round trip: board %d move %d cell %s\n", g->n, g->nmoves, s);
            fflush(stdout);
            return 0;
        }
        *marks += hv_legal(g, c);
    }
    if (hv_can_swap(g) ? !trips_to(g, HV_SWAP) : !not_taken(g, "swap", 0)) {
        printf("havannah round trip: board %d move %d the swap\n", g->n, g->nmoves);
        fflush(stdout);
        return 0;
    }
    *marks += hv_can_swap(g);
    return 1;
}

/* the whole game sent: every move's text played again from the same start, the two readers in turn */
static int sent_whole(const hvgame *g)
{
    static hvgame again;
    hv_new(&again, g->n, g->swap);
    int n = history_of(g, -1, NULL, 0), ok = n == g->nmoves;
    for (int i = 0; i < n && ok; i++) {
        char t[64] = "";
        int played;
        history_of(g, i, t, sizeof t);
        ok = trip(&again, i % 2, t, &played);
    }
    return ok && same(&again, g);
}

/* a game of the variant from the start on G, to its end: the swap as move 2 if `swap`, else each move the (seed) mod
 * the legal cells and the swap; at every position every move by both readers, at the end the whole game sent */
static int round_trip(int variant, int swap, unsigned seed, int *positions, int *marks)
{
    int ok = 1;
    hv_new(&G, side_of(variant), variant >= 2);
    while (ok && G.winner < 0) {
        int legal[HV_SQ], k = 0, can = hv_can_swap(&G);
        ok = every_move(&G, marks);
        (*positions)++;
        for (int c = 0; c < HV_SQ; c++)
            if (hv_legal(&G, c)) legal[k++] = c;
        seed = seed * 1103515245u + 12345u;
        int pick = swap && can ? k : (k + can ? (int)((seed >> 8) % (unsigned)(k + can)) : -1);
        ok = ok && pick >= 0 && (pick == k ? hv_swap(&G) : hv_play(&G, legal[pick]));
    }
    ok = ok && every_move(&G, marks) && sent_whole(&G);
    (*positions)++;
    return ok;
}

/* the notation's round trip on every variant; the swap at move 2 only; the readers' lenient forms */
static void notation(void)
{
    char t[8] = "x";
    int played;
    for (int v = 0; v < 4; v++) {
        int positions = 0, marks = 0, games = 0, swapped = 0, ok = 1;
        for (unsigned k = 0; k < 2 && ok; k++, games++) {
            ok = round_trip(v, v >= 2 && !k, 77u + 13u * k + 101u * (unsigned)v, &positions, &marks);
            swapped += G.nmoves > 1 && G.move[1] == HV_SWAP;
        }
        printf("havannah round trip, board %d%s: %d games sent whole (%d swapped), %d positions, %d moves read back\n",
               side_of(v), v >= 2 ? " with the swap" : "", games, swapped, positions, marks);
        CHECK(ok && games == 2 && positions > 2 * 10 && (v < 2 ? !swapped : swapped >= 1));
    }

    /* history(): the count alone; nothing written for a move that is not there */
    fresh(6, 1, "f6 swap a6");
    CHECK(history_of(&G, -1, NULL, 0) == 3 && history_of(&G, 3, t, sizeof t) == 3 && t[0] == 'x');
    CHECK(history_of(&G, 1, t, sizeof t) == 3 && !strcmp(t, "swap") && history_of(&G, 2, t, sizeof t) == 3 &&
          !strcmp(t, "a6"));

    /* the sent forms, by both readers: a cell, the swap as move 2, a cell of three characters */
    hv_new(&G, 6, 1);
    CHECK(trip(&G, 1, "f6", &played) && trip(&G, 0, "swap", &played) && trip(&G, 1, "a6", &played) && G.nmoves == 3);
    hv_new(&G, 8, 1);
    CHECK(trip(&G, 0, "h15", &played) && trip(&G, 1, "swap", &played) && trip(&G, 0, "o8", &played));

    /* the readers' lenient forms: both take a row written with leading zeros ("f01", "f001"); script() reads two moves
     * with or without a space between, leaves spaces around a move, and plays a move before failing on what follows
     * it. None round-trips. */
    hv_new(&G, 6, 1);
    CHECK(not_taken(&G, "f01", 1) && not_taken(&G, "f001", 1) && not_taken(&G, "f1 ", 1) && not_taken(&G, " f1", 1));
    CHECK(not_taken(&G, "f1 e2", 2) && not_taken(&G, "f1e2", 2) && not_taken(&G, "f1x", 1) &&
          not_taken(&G, "f1 f1", 1) && not_taken(&G, "f1-", 1));
    /* the swap as move 1, a cell off a 6-side board, not a move: refused, nothing played */
    CHECK(not_taken(&G, "swap", 0) && not_taken(&G, "a1", 0) && not_taken(&G, "f0", 0) && not_taken(&G, "f0001", 0) &&
          not_taken(&G, "l3", 0) && not_taken(&G, "k11", 0) && not_taken(&G, "F1", 0) && not_taken(&G, "f", 0) &&
          not_taken(&G, "", 0) && not_taken(&G, "SWAP", 0) && not_taken(&G, "swa", 0) && not_taken(&G, "-f1", 0));
    hv_script(&G, "f1");
    CHECK(not_taken(&G, "swapx", 1) && not_taken(&G, "swap ", 1) && not_taken(&G, "swapf2", 2) &&
          not_taken(&G, "swapswap", 1) && not_taken(&G, "f1", 0) && not_taken(&G, "f01", 0));
    hv_script(&G, "swap");
    CHECK(not_taken(&G, "swap", 0) && not_taken(&G, "f1", 0) && G.nmoves == 2);
    hv_script(&G, "f6");
    CHECK(not_taken(&G, "swap", 0) && G.nmoves == 3);
    /* no swap at variants 0 and 1 */
    for (int v = 0; v < 2; v++) {
        hv_new(&G, side_of(v), 0);
        CHECK(hv_script(&G, "f6") && not_taken(&G, "swap", 0) && not_taken(&G, "swapf1", 0) && G.nmoves == 1);
    }
    /* the game over: nothing read */
    fresh(6, 0, "f1 a6 g1 a7 h1 a8 i1 a9 j1 b10 f2 a10 k1");
    int none = G.winner == 0;
    for (int c = 0; c < HV_SQ && none; c++) {
        char s[8];
        if (!hv_valid(6, c)) continue;
        hv_name(c, s, sizeof s);
        none = not_taken(&G, s, 0);
    }
    CHECK(none && not_taken(&G, "swap", 0));
}

int main(void)
{
    /* ---- the board -------------------------------------------------------------------------------------------- */
    for (int n = 6; n <= 8; n += 2) {
        int cells = 0, corners = 0, sides[6] = {0}, nb[6];
        for (int i = 0; i < HV_SQ; i++) {
            if (!hv_valid(n, i)) continue;
            cells++;
            int c = hv_corner(n, i), s = hv_side(n, i), k = hv_around(n, i, nb);
            if (c >= 0) { corners++; CHECK(k == 3 && s < 0); }
            if (s >= 0) { sides[s]++; CHECK(k == 4); }
            if (c < 0 && s < 0) CHECK(k == 6);
            char name[8];
            int len;
            hv_name(i, name, sizeof name);
            CHECK(hv_cell(n, name, &len) == i && len == (int)strlen(name));
        }
        CHECK(cells == hv_count(n) && corners == 6);
        for (int s = 0; s < 6; s++) CHECK(sides[s] == n - 2);
    }
    {
        int len;
        CHECK(hv_cell(6, "f1", &len) == 5 && hv_corner(6, 5) == 0);          /* the top left corner of 6 */
        CHECK(hv_cell(6, "a6", &len) == 5 * HV_W && hv_corner(6, 5 * HV_W) == 5);
        CHECK(hv_cell(6, "a1", &len) == HV_NONE && hv_cell(6, "l3", &len) == HV_NONE);
        CHECK(hv_cell(8, "o8", &len) == 7 * HV_W + 14 && hv_cell(6, "swap", &len) == HV_SWAP);
    }

    /* ---- rings ------------------------------------------------------------------------------------------------ */
    board(8);
    flower(0, 0, 0);
    CHECK(shapes(0) == HV_RING && shapes(1) == 0);             /* round the empty middle */
    put(1, 0, 0);
    CHECK(shapes(0) == HV_RING);                               /* round the other's stone */
    put(0, 0, 0);
    CHECK(shapes(0) == HV_RING);                               /* a patch of seven: round one's own */
    board(8);
    flower(0, 0, 0);
    G.cell[C(1, 0)] = 0;
    CHECK(shapes(0) == 0);                                     /* five of six: open */
    put(1, 1, 0);
    CHECK(shapes(0) == 0);                                     /* the gap taken by the other: still open */
    board(8);                                                  /* a triangle and a rhombus enclose no cell */
    put(0, 0, 0), put(0, 1, 0), put(0, 0, 1), put(0, 1, -1);
    CHECK(shapes(0) == 0);
    board(6);
    put(0, 2, -5), put(0, 1, -4), put(0, 0, -4), put(0, 0, -5);   /* (1, -5) on the rim, its four on-board neighbours */
    CHECK(shapes(0) == 0);
    board(6);                                                  /* a cell one in from the rim: a real ring */
    flower(0, 1, -4);
    CHECK(shapes(0) == HV_RING);
    board(8);                                                  /* a horseshoe open to the rim, then closed far in */
    for (int r = -7; r <= -3; r++) put(0, 2, r), put(0, 5, r);
    for (int q = 2; q <= 5; q++) put(0, q, -3);
    CHECK(shapes(0) == 0);
    put(0, 3, -6), put(0, 4, -6);
    CHECK(shapes(0) == HV_RING);
    board(8);                                                  /* a ring of twelve round seven cells */
    for (int i = 0; i < 6; i++)
        for (int k = 0; k < 2; k++) {
            int a = (i + 2) % 6;
            put(0, 2 * HV_DX[i] + k * HV_DX[a], 2 * HV_DY[i] + k * HV_DY[a]);
        }
    CHECK(shapes(0) == HV_RING);
    put(0, 0, 0), put(1, 1, 0);                                /* stones of both inside it: still a ring */
    CHECK(shapes(0) == HV_RING);

    /* ---- bridges and forks ------------------------------------------------------------------------------------ */
    board(6);
    for (int q = 0; q <= 5; q++) put(0, q, -5);                /* the top side from corner to corner */
    CHECK(shapes(0) == HV_BRIDGE);
    G.cell[C(5, -5)] = 0;
    CHECK(shapes(0) == 0);                                     /* one corner and one side */
    board(6);                                                  /* a Y from the middle: the top and upper right sides */
    for (int k = 0; k <= 4; k++) put(0, 0, -k);
    put(0, 1, -5);                                             /* the top side, off its corner (0, -5) */
    for (int k = 1; k <= 4; k++) put(0, k, 0);
    put(0, 5, -1);                                             /* the upper right side */
    for (int k = 1; k <= 4; k++) put(0, -k, k);
    CHECK(shapes(0) == 0);
    put(0, -5, 5);                                             /* the lower left corner: two sides and a corner */
    CHECK(shapes(0) == 0);
    G.cell[C(-5, 5)] = 0, put(0, -4, 5);                       /* the bottom side, off the corner: a fork */
    CHECK(shapes(0) == HV_FORK);
    put(0, 1, -4), put(0, 0, -5);                              /* the top left corner too: still one corner */
    CHECK(shapes(0) == HV_FORK);

    /* ---- play, the swap, undo ------------------------------------------------------------------------------- */
    fresh(6, 0, "f6");
    CHECK(G.cell[C(0, 0)] == HV_IVORY && hv_turn(&G) == 1 && !hv_can_swap(&G));
    CHECK(!hv_script(&G, "swap") && !hv_script(&G, "f6"));
    fresh(6, 1, "f6 swap");
    CHECK(G.cell[C(0, 0)] == HV_EBONY && hv_turn(&G) == 0 && hv_last(&G) == C(0, 0));
    CHECK(!hv_script(&G, "swap"));
    CHECK(hv_undo(&G) && G.cell[C(0, 0)] == HV_IVORY && hv_turn(&G) == 1);
    {   /* ivory closes a ring (six round f6), ebony elsewhere; the last stone wins and the ring is lit */
        hv_new(&G, 6, 0);
        static const int RQ[6] = {1, 1, 0, -1, -1, 0}, RR[6] = {0, -1, -1, 0, 1, 1};
        char moves[200] = "", nm[8];
        for (int i = 0; i < 6; i++) {
            hv_name(C(RQ[i], RR[i]), nm, sizeof nm);
            strcat(moves, nm), strcat(moves, " ");
            if (i < 5) { hv_name(C(-4, 4 - i), nm, sizeof nm); strcat(moves, nm), strcat(moves, " "); }
        }
        CHECK(hv_script(&G, moves) && G.winner == 0 && G.how == HV_RING);
        int cells[HV_SQ], k = hv_shape_cells(&G, cells), ok = k == 6;
        for (int i = 0; i < k; i++) ok &= G.cell[cells[i]] == HV_IVORY && cells[i] != C(0, 0);
        CHECK(ok);
        CHECK(!hv_play(&G, C(2, 2)));                          /* the game is over */
        CHECK(hv_undo(&G) && G.winner < 0 && G.how == 0);
    }
    {   /* a bridge lit: its stones from corner to corner, not the stone hanging off it */
        hv_new(&G, 6, 0);
        CHECK(hv_script(&G, "f1 a6 g1 a7 h1 a8 i1 a9 j1 b10 f2 a10"));
        CHECK(G.winner < 0 && hv_script(&G, "k1") && G.winner == 0 && G.how == HV_BRIDGE);
        int cells[HV_SQ], k = hv_shape_cells(&G, cells), corners = 0, ok = k == 6;
        for (int i = 0; i < k; i++) corners += hv_corner(6, cells[i]) >= 0, ok &= cells[i] != C(0, -4);
        CHECK(ok && corners == 2);
    }

    /* ---- random games: each ends at its first shape (or a full board) -------------------------------------- */
    unsigned seed = 12345;
    int wins[3] = {0, 0, 0}, by[8] = {0};
    for (int game = 0; game < 400; game++) {
        int n = game & 1 ? 8 : 6;
        hv_new(&G, n, game % 3 == 0);
        int ok = 1;
        while (G.winner < 0 && ok) {
            int empty[HV_SQ], k = 0;
            for (int i = 0; i < HV_SQ; i++)
                if (hv_legal(&G, i)) empty[k++] = i;
            seed = seed * 1103515245u + 12345u;
            int mover = hv_turn(&G);
            if (hv_can_swap(&G) && (seed >> 16) % 2) { ok = hv_swap(&G); continue; }
            ok = k > 0 && hv_play(&G, empty[(seed >> 16) % (unsigned)k]);
            if (ok && G.winner < 0) ok = hv_shapes(n, G.cell, mover, -1) == 0 && hv_shapes(n, G.cell, !mover, -1) == 0;
        }
        CHECK(ok);
        wins[G.winner == HV_DRAW ? 2 : G.winner]++;
        if (G.winner != HV_DRAW) {
            by[G.how]++;
            CHECK(hv_shapes(n, G.cell, G.winner, -1) == G.how && hv_shape_cells(&G, NULL) > 0);
        } else {
            int stones = 0;
            for (int i = 0; i < HV_SQ; i++) stones += G.cell[i] != 0;
            CHECK(stones == hv_count(n));
        }
    }
    printf("random games: ivory %d, ebony %d, draws %d; rings %d, bridges %d, forks %d, several %d\n", wins[0], wins[1],
           wins[2], by[HV_RING], by[HV_BRIDGE], by[HV_FORK], by[3] + by[5] + by[6] + by[7]);
    CHECK(by[HV_RING] > 0 && by[HV_BRIDGE] > 0 && by[HV_FORK] > 0);

    notation();

    printf("havannah: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
