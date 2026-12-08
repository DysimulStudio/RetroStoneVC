/*
 * Lasca: the rules' test (the board, the columns and their order, the top piece taken, soldiers and officers, captures
 * compulsory and their chains, no square jumped twice, the crowning ending a chain, no move: lost; the draws, undo,
 * a whole game keeping every piece). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/lasca.h"
#include "bots.h"
#include "remote.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static lsgame G;
static lsmove L[LS_MAX_MOVES];

static void setup(const char *columns, int side)
{
    ls_new(&G);
    if (!ls_setup(&G.pos[0], side, columns)) printf("bad setup %s\n", columns);
}

static const lspos *pos(void) { return ls_pos(&G); }
static int nlegal(void) { return ls_legal(pos(), L); }
static lscol col(const char *sq) { return pos()->col[ls_square(sq)]; }

/* the column on a square, written from the top as ls_setup does ("wB"; "" empty) */
static int is(const char *sq, const char *want)
{
    lscol c = col(sq);
    if (c.h != strlen(want)) return 0;
    for (int i = 0; i < c.h; i++)
        if ("wbWB"[ls_piece(c, i)] != want[i]) return 0;
    return 1;
}

static int all_captures(void)
{
    int n = nlegal();
    for (int i = 0; i < n; i++)
        if (L[i].over < 0) return 0;
    return n > 0;
}

/* the board: 25 squares (the corners among them), 11 soldiers each, the middle row empty */
static void test_board(void)
{
    int used = 0;
    for (int s = 0; s < LS_SQUARES; s++) used += ls_used(s);
    CHECK(used == 25 && ls_used(0) && ls_used(6) && ls_used(42) && ls_used(48) && !ls_used(1));
    CHECK(ls_square("a1") == 0 && ls_square("g7") == 48 && ls_square("b1") < 0 && ls_square("h1") < 0);
    ls_new(&G);
    CHECK(pos()->side == 0 && pos()->chain < 0);
    CHECK(ls_columns(pos(), 0) == 11 && ls_columns(pos(), 1) == 11 && ls_prisoners(pos(), 0) == 0);
    CHECK(is("a1", "w") && is("c3", "w") && is("g3", "w") && is("b4", "") && is("d4", "") && is("a5", "b"));
    CHECK(is("g7", "b") && is("b6", "b"));
    CHECK(nlegal() == 6);                       /* a3, c3, e3, g3 into the middle row */
    CHECK(ls_status(&G) == LS_PLAY);
}

/* the columns: the top piece taken goes under the capturing column; what is beneath stays */
static void test_stacking(void)
{
    setup("c3:w d4:b", 0);
    CHECK(ls_script(&G, "c3xe5") && is("e5", "wb") && is("d4", "") && is("c3", ""));
    CHECK(ls_prisoners(pos(), 0) == 1 && ls_columns(pos(), 1) == 0);
    setup("c3:wB d4:bW g7:b", 0);               /* a column taking from a column: only its top piece, to the bottom */
    CHECK(ls_script(&G, "c3xe5") && is("e5", "wBb") && is("d4", "W"));
    CHECK(ls_columns(pos(), 0) == 2 && ls_prisoners(pos(), 0) == 2 && ls_prisoners(pos(), 1) == 0);
    setup("c3:w d4:bww g7:b", 0);               /* the jumped column freed: commanded now by player 0 */
    CHECK(ls_script(&G, "c3xe5") && is("d4", "ww") && is("e5", "wb") && ls_columns(pos(), 0) == 2);
    setup("e5:b d4:wbw a1:w", 1);               /* player 1 too, downwards */
    CHECK(ls_script(&G, "e5xc3") && is("c3", "bw") && is("d4", "bw"));
    setup("c3:wbbbbbbbbbb d4:bwwwwwwwwww", 0);  /* tall columns: 11 and 11, then 12 and 10 */
    CHECK(ls_script(&G, "c3xe5") && col("e5").h == 12 && col("d4").h == 10 && is("e5", "wbbbbbbbbbbb"));
}

/* soldiers forwards only, officers both ways; a column moves as its top piece */
static void test_moves(void)
{
    setup("d4:w g7:b", 0);
    CHECK(nlegal() == 2 && !ls_script(&G, "d4-c3") && ls_script(&G, "d4-e5"));
    setup("d4:b a1:w", 1);
    CHECK(nlegal() == 2 && !ls_script(&G, "d4-e5") && ls_script(&G, "d4-c3"));
    setup("d4:W g7:b", 0);
    CHECK(nlegal() == 4 && ls_script(&G, "d4-c3"));
    setup("d4:Wb g7:b", 0);                     /* an officer on top: the column moves as an officer */
    CHECK(nlegal() == 4);
    setup("d4:wB g7:b", 0);                     /* a soldier on top of an officer: as a soldier */
    CHECK(nlegal() == 2);
    setup("a1:w g7:b", 0);                      /* the edge */
    CHECK(nlegal() == 1);
    setup("d4:w c3:b g7:b", 0);                 /* a soldier does not capture backwards */
    CHECK(nlegal() == 2 && !all_captures());
    setup("d4:W c3:b g7:b", 0);                 /* an officer does */
    CHECK(all_captures() && nlegal() == 1 && ls_script(&G, "d4xb2") && is("b2", "Wb"));
    setup("c3:w d4:w g7:b", 0);                 /* nor over one's own column, nor onto a column */
    CHECK(!all_captures());
    setup("c3:w d4:b e5:w g7:b", 0);
    CHECK(!all_captures());
}

/* captures are compulsory; a chain goes on, the same column only, a jump at a time, never over a square twice */
static void test_chains(void)
{
    setup("a1:w g1:w b2:b d4:b a7:b", 0);       /* a1 must take; then on from c3 over d4 */
    CHECK(all_captures() && nlegal() == 1);
    CHECK(!ls_script(&G, "g1-f2") && ls_script(&G, "a1xc3"));
    CHECK(pos()->side == 0 && pos()->chain == ls_square("c3") && ls_status(&G) == LS_PLAY);
    CHECK(nlegal() == 1 && !ls_script(&G, "g1-f2") && ls_script(&G, "c3xe5"));
    CHECK(pos()->side == 1 && pos()->chain < 0 && pos()->jumped == 0 && is("e5", "wbb"));
    setup("a1:w g1:w b2:b d4:b a7:b", 0);       /* written at once */
    CHECK(ls_script(&G, "a1xc3xe5") && G.ply == 2 && pos()->side == 1);
    setup("a1:W b2:bb g7:b", 0);                /* b2 still ebony on top after the jump: not jumped back over */
    CHECK(ls_script(&G, "a1xc3") && pos()->side == 1 && is("b2", "b") && is("c3", "Wb"));
    setup("c3:W d4:bb f4:b f2:b g7:b", 0);      /* over d4, f4, f2: an officer turning, d4 never twice */
    CHECK(ls_script(&G, "c3xe5xg3xe1") && pos()->side == 1 && is("e1", "Wbbb") && is("d4", "b"));
    setup("b2:W c3:b e3:b c5:b e5:b a7:b", 0);  /* a ring of four: on from the middle, any way */
    CHECK(ls_script(&G, "b2xd4") && pos()->chain == ls_square("d4"));
    CHECK(ls_script(&G, "d4xf6") || ls_script(&G, "d4xb6") || ls_script(&G, "d4xf2"));
}

/* the crowning: on the far row a soldier on top becomes an officer; in a capture that ends the move */
static void test_crowning(void)
{
    setup("b6:w g1:b", 0);
    CHECK(ls_script(&G, "b6-c7") && is("c7", "W") && pos()->side == 1);
    setup("b6:wb g1:b", 0);                     /* only the top piece */
    CHECK(ls_script(&G, "b6-a7") && is("a7", "Wb"));
    setup("b2:b a7:w", 1);
    CHECK(ls_script(&G, "b2-c1") && is("c1", "B"));
    setup("c5:w d6:b f6:b a1:b", 0);            /* c5xe7 crowns: f6 could be taken by the new officer, but not now */
    CHECK(ls_script(&G, "c5xe7") && pos()->side == 1 && pos()->chain < 0 && is("e7", "Wb") && is("f6", "b"));
    setup("c5:W d6:b f6:b a1:b", 0);            /* an officer on the far row goes on */
    CHECK(ls_script(&G, "c5xe7") && pos()->side == 0 && ls_script(&G, "e7xg5") && is("g5", "Wbb"));
}

/* the end: no move (no column, or every one blocked) loses; the draws */
static void test_ends(void)
{
    setup("a1:w b2:b c3:b", 0);                 /* hemmed in */
    CHECK(nlegal() == 0 && ls_status(&G) == LS_STUCK);
    setup("c3:bw g7:b", 0);                     /* every piece of player 0 a prisoner: no column */
    CHECK(ls_columns(pos(), 0) == 0 && ls_status(&G) == LS_STUCK);
    setup("c3:w d4:b", 0);                      /* the last column taken */
    CHECK(ls_script(&G, "c3xe5") && ls_status(&G) == LS_STUCK && pos()->side == 1);
    setup("a1:W g7:B", 0);                      /* the same position a third time */
    CHECK(ls_script(&G, "a1-b2 g7-f6 b2-a1 f6-g7 a1-b2 g7-f6 b2-a1"));
    CHECK(ls_status(&G) == LS_PLAY);
    CHECK(ls_script(&G, "f6-g7") && ls_status(&G) == LS_REPETITION);
    setup("a1:W g7:B", 0);                      /* 40 moves each without a capture or a soldier moving */
    G.pos[0].quiet = LS_QUIET - 1;
    CHECK(ls_status(&G) == LS_PLAY && ls_script(&G, "a1-b2") && ls_status(&G) == LS_QUIET_DRAW);
    setup("a1:w g7:B", 0);                      /* a soldier's move starts the count again */
    G.pos[0].quiet = LS_QUIET - 1;
    CHECK(ls_script(&G, "a1-b2") && pos()->quiet == 0 && ls_status(&G) == LS_PLAY);
}

/* a whole game: every piece stays on the board (22 in all), undo all the way back */
static void test_game(void)
{
    ls_new(&G);
    lspos start = *pos();
    CHECK(!ls_undo(&G));
    unsigned seed = 11;
    int ok = 1, plies = 0, tallest = 0;
    while (ls_status(&G) == LS_PLAY && plies < 1500) {
        int n = nlegal();
        seed = seed * 1103515245u + 12345u;
        ls_play(&G, L[(seed >> 16) % (unsigned)n]);
        plies++;
        int total = 0;
        for (int s = 0; s < LS_SQUARES; s++) {
            total += pos()->col[s].h;
            ok &= ls_used(s) || !pos()->col[s].h;
            if (pos()->col[s].h > tallest) tallest = pos()->col[s].h;
        }
        ok &= total == 2 * LS_PIECES;
    }
    CHECK(ok && tallest >= 3 && ls_status(&G) != LS_PLAY);
    int n = 0;
    while (ls_undo(&G)) n++;
    CHECK(n == plies && !memcmp(&pos()->col, &start.col, sizeof start.col) && pos()->side == 0);
    CHECK(!ls_script(&G, "b1-c2") && !ls_script(&G, "c3") && !ls_script(&G, "c3-c4"));
    CHECK(ls_script(&G, "c3-d4 e5xc3 b2xd4") && is("d4", "wb") && is("c3", "w") && pos()->side == 1);
}

/* ---- whole turns: history() (lasca.c: ls_turns, ls_turn_text) gives one entry per whole turn, plies() the rules'
 * moves (G.ply). A seat played on another device reads a turn with script(), whole: the line is taken only when the
 * turn count rose by one and the turn's text is the line; else undo() until plies() is what it was (shell.c
 * remote_play). The line is read from a zeroed slot of the remote seat's size (remote.h). */
static int same(const lspos *a, const lspos *b)
{
    if (a->side != b->side || a->chain != b->chain || a->jumped != b->jumped || a->quiet != b->quiet) return 0;
    for (int s = 0; s < LS_SQUARES; s++)
        if (a->col[s].h != b->col[s].h || a->col[s].pc != b->col[s].pc) return 0;
    return 1;
}

/* the line s read as the shell reads it: 1 taken; refused: every move of it taken back */
static int take(const char *s)
{
    char slot[REMOTE_MOVE_MAX + 3] = {0};
    if (strlen(s) > REMOTE_MOVE_MAX) return 0;
    memcpy(slot, s, strlen(s));
    int before = ls_turns(&G), made = G.ply;
    if (ls_status(&G) != LS_PLAY) return 0;
    int ok = ls_script(&G, slot), after = ls_turns(&G);
    char m[BOT_MOVE_CAP] = "";
    if (ok && after == before + 1 && ls_turn_text(&G, before, m, sizeof m) && !strcmp(m, s)) return 1;
    while (G.ply > made && ls_undo(&G)) {}
    return 0;
}

/* the bot's writer (lasca_bot.c: encode, decode, lsb_write), copied: the turn's moves in the notation */
static int bot_encode(lsmove m) { return m.from | m.to << 6 | (m.over >= 0) << 12; }
static lsmove bot_decode(int m)
{
    int from = m & 63, to = m >> 6 & 63;
    return (lsmove){(int8_t)from, (int8_t)to, (int8_t)(m >> 12 ? (from + to) / 2 : -1)};
}
static void bot_write(const int *moves, int n, char *out, int cap)
{
    int k = 0;
    for (int i = 0; i < n && k + 6 < cap; i++) {
        lsmove x = bot_decode(moves[i]);
        if (!i) k += snprintf(out + k, (size_t)(cap - k), "%c%c", 'a' + ls_x(x.from), '1' + ls_y(x.from));
        k += snprintf(out + k, (size_t)(cap - k), "%c%c%c", x.over >= 0 ? 'x' : '-',
                      'a' + ls_x(x.to), '1' + ls_y(x.to));
    }
}

static struct { int turns, chains, longest, mid, bad; } W;

/* every whole turn from the position at ply `start` (turn count t), a move of the rules at a time (depth first):
 * mid-chain the count is still t; at the turn's end its text is the bot's, and read by take() from the start it
 * reaches the same position with the count t + 1 and every move of it in plies() */
static void walk(int start, int t)
{
    if (G.ply > start && pos()->side != G.pos[start].side) {
        int k = G.ply - start, mv[LS_PIECES + 1];
        lsmove made[LS_PIECES + 1];
        char text[BOT_MOVE_CAP], bot[BOT_MOVE_CAP] = "";
        for (int j = 0; j < k && j <= LS_PIECES; j++) mv[j] = bot_encode(made[j] = G.move[start + j]);
        bot_write(mv, k, bot, sizeof bot);
        lspos end = *pos();
        int len = ls_turn_text(&G, t, text, sizeof text);
        W.bad += ls_turns(&G) != t + 1 || len != 2 + 3 * k || strcmp(text, bot);
        for (int j = 0; j < k; j++) W.bad += !ls_undo(&G);
        int good = G.ply == start && take(text) && G.ply == start + k && ls_turns(&G) == t + 1 && same(pos(), &end);
        if (!good && !W.bad) printf("walk: turn %d '%s' (bot '%s') not read back to its position\n", t, text, bot);
        W.bad += !good;
        while (G.ply > start) ls_undo(&G);
        for (int j = 0; j < k && j <= LS_PIECES; j++) ls_play(&G, made[j]);   /* as it came: the caller undoes */
        W.bad += G.ply != start + k || !same(pos(), &end);
        W.turns++;
        W.chains += k > 1;
        if (k > W.longest) W.longest = k;
        return;
    }
    if (G.ply - start > LS_PIECES) {            /* (more jumps than enemy columns: never) */
        W.bad++;
        return;
    }
    if (G.ply > start) {
        W.mid++;
        W.bad += ls_turns(&G) != t;             /* a turn half made is not counted */
    }
    lsmove l[LS_MAX_MOVES];
    int n = ls_legal(pos(), l);
    for (int i = 0; i < n; i++) {
        int before = G.ply;
        W.bad += !ls_play(&G, l[i]) || G.ply != before + 1;
        walk(start, t);
        W.bad += !ls_undo(&G) || G.ply != before;
    }
}

/* a fixed game: at each turn's start every whole turn walked; then one played, move (7 * ply + 3) mod the legal
 * count, to the game's end */
static int fixed_game(void)
{
    int positions = 0;
    while (ls_status(&G) == LS_PLAY && positions < 300) {
        int t = ls_turns(&G), side = pos()->side;
        positions++;
        walk(G.ply, t);
        do {
            lsmove l[LS_MAX_MOVES];
            int n = ls_legal(pos(), l);
            ls_play(&G, l[(7u * (unsigned)G.ply + 3u) % (unsigned)n]);
        } while (pos()->side == side);
        W.bad += ls_turns(&G) != t + 1;
    }
    return positions;
}

static void test_turns_walk(void)
{
    memset(&W, 0, sizeof W);
    ls_new(&G);
    int positions = fixed_game();
    printf("lasca turns: %d positions, %d whole turns walked (%d chains, the longest %d jumps), %d half-made turns, "
           "ended %d at ply %d, turn %d; %d bad\n", positions, W.turns, W.chains, W.longest, W.mid,
           (int)ls_status(&G), G.ply, ls_turns(&G), W.bad);
    CHECK(!W.bad && positions > 20 && W.chains > 0 && W.mid > 0);
    memset(&W, 0, sizeof W);                    /* an officer's chain of three; a ring of four */
    setup("c3:W d4:bb f4:b f2:b g7:b", 0);
    positions = fixed_game();
    setup("b2:W c3:b e3:b c5:b e5:b a7:b", 0);
    positions += fixed_game();
    printf("lasca turns of officers: %d positions, %d whole turns walked (%d chains, the longest %d jumps), %d "
           "half-made turns; %d bad\n", positions, W.turns, W.chains, W.longest, W.mid, W.bad);
    CHECK(!W.bad && W.chains > 0 && W.longest >= 3 && W.mid > 0);
}

/* the turn's text: whole, or "" when it does not fit; none past the turns made */
static void test_turn_text(void)
{
    char t[16] = "x";
    setup("a1:w g1:w b2:b d4:b a7:b", 0);
    CHECK(ls_script(&G, "a1xc3") && ls_turns(&G) == 0 && G.ply == 1);   /* half made: not counted */
    CHECK(ls_turn_text(&G, 0, t, sizeof t) == 0 && !t[0]);
    CHECK(ls_script(&G, "c3xe5") && ls_turns(&G) == 1 && G.ply == 2);
    CHECK(ls_turn_text(&G, 0, t, sizeof t) == 8 && !strcmp(t, "a1xc3xe5"));
    t[0] = 'x';
    CHECK(ls_turn_text(&G, 0, t, 8) == 0 && !t[0]);                     /* never cut */
    CHECK(ls_turn_text(&G, 1, t, sizeof t) == 0 && ls_turn_text(&G, -1, t, sizeof t) == 0 && !t[0]);
    CHECK(ls_turn_text(&G, 0, NULL, 8) == 0);
    setup("c5:w d6:b f6:b a1:b", 0);            /* a crowning ends the capture: a turn of one jump */
    CHECK(ls_script(&G, "c5xe7") && ls_turns(&G) == 1 && ls_turn_text(&G, 0, t, sizeof t) == 5 && !strcmp(t, "c5xe7"));
    ls_new(&G);
    CHECK(ls_script(&G, "c3-d4 e5xc3 b2xd4") && ls_turns(&G) == 3);
    CHECK(ls_turn_text(&G, 0, t, sizeof t) == 5 && !strcmp(t, "c3-d4"));
    CHECK(ls_turn_text(&G, 1, t, sizeof t) == 5 && !strcmp(t, "e5xc3"));
    CHECK(ls_turn_text(&G, 2, t, sizeof t) == 5 && !strcmp(t, "b2xd4"));
}

/* a refused line leaves nothing: the game as it was, plies() and the count too */
static int refused(const char *s)
{
    lspos was = *pos();
    int ply = G.ply, turns = ls_turns(&G);
    return !take(s) && G.ply == ply && ls_turns(&G) == turns && same(pos(), &was);
}

/* the reader's lenient forms (ls_script takes each, the round trip refuses it), a word stopping short, a later step
 * not legal, two turns in one, a 63-character word ending mid-square */
static void test_lenient(void)
{
    ls_new(&G);
    CHECK(refused("c3d4") && refused("c3xd4") && refused("c3-d4 ") && refused(" c3-d4"));
    CHECK(refused("c3-d4-e5") && refused("c3-d4 e5-f4") && refused("c3-d4x") && refused("c3-d4-"));
    CHECK(refused("c3-") && refused("c3") && refused("C3-D4") && refused("c3-c4") && refused("e5-f4"));
    CHECK(take("c3-d4") && G.ply == 1 && ls_turns(&G) == 1);
    setup("c3:w d4:b g7:b", 0);
    CHECK(refused("c3-e5") && refused("c3e5") && refused("c3xe5 ") && take("c3xe5") && is("e5", "wb"));
    setup("a1:w g1:w b2:b d4:b a7:b", 0);
    CHECK(refused("a1-c3") && refused("a1c3") && refused("a1xc3") && refused("a1xc3-e5") && refused("a1c3e5"));
    CHECK(refused("a1-c3-e5") && refused("a1-c3xe5") && refused("a1xc3xe5 ") && refused("a1xc3xe5xc3"));
    CHECK(refused("a1xc3xa1") && refused("a1xc3xe5 a7-b6") && refused("a1xc3xe5a7-b6"));
    CHECK(take("a1xc3xe5") && G.ply == 2 && ls_turns(&G) == 1 && pos()->side == 1);
    char word[REMOTE_MOVE_MAX + 1];
    int k = snprintf(word, sizeof word, "a1xc3xe5");
    while (k < REMOTE_MOVE_MAX - 1) k += snprintf(word + k, sizeof word - (size_t)k, "xc3xe5");
    word[REMOTE_MOVE_MAX - 1] = 'x';
    word[REMOTE_MOVE_MAX] = 0;
    setup("a1:w g1:w b2:b d4:b a7:b", 0);
    CHECK(strlen(word) == REMOTE_MOVE_MAX && refused(word) && G.ply == 0);
}

int main(void)
{
    test_board();
    test_stacking();
    test_moves();
    test_chains();
    test_crowning();
    test_ends();
    test_game();
    test_turn_text();
    test_turns_walk();
    test_lenient();
    printf("lasca: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
