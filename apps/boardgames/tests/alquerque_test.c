/*
 * Alquerque: the rules' test (the board, the steps, the captures and their chains, compulsory capture, the ends,
 * draws, undo). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/alquerque.h"
#include "bots.h"
#include "remote.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static aqgame G;
static aqmove L[AQ_MAX_MOVES];

/* a position: player 0's pieces ("c3 d5"), player 1's, who moves */
static void setup(const char *light, const char *dark, int side)
{
    aq_new(&G);
    aqpos *p = &G.pos[0];
    memset(p->at, -1, sizeof p->at);
    p->left[0] = p->left[1] = 0;
    const char *list[2] = {light, dark};
    for (int c = 0; c < 2; c++)
        for (const char *t = list[c]; *t; t++) {
            int pt = aq_point(t);
            if (pt < 0) continue;
            p->at[pt] = (int8_t)c;
            p->left[c]++;
            t++;
        }
    p->side = (uint8_t)side;
}

static const aqpos *pos(void) { return aq_pos(&G); }
static int nlegal(void) { return aq_legal(pos(), L); }
static int at(const char *pt) { return pos()->at[aq_point(pt)]; }

/* the board: 25 points, 56 lines between neighbours (40 along rows and columns, 16 diagonals), the start */
static void test_board(void)
{
    int n = 0, diag = 0, ok = 1;
    for (int i = 0; i < AQ_POINTS; i++) {
        char name[3] = {(char)('a' + aq_x(i)), (char)('1' + aq_y(i)), 0};
        CHECK(aq_point(name) == i);
        for (int d = 0; d < 8; d++) {
            int j = aq_next(i, d);
            if (j < 0) continue;
            n++;
            diag += aq_dx[d] && aq_dy[d];
            ok &= aq_next(j, (d + 4) % 8) == i && aq_x(j) == aq_x(i) + aq_dx[d] && aq_y(j) == aq_y(i) + aq_dy[d];
            ok &= !(aq_dx[d] && aq_dy[d]) || (aq_x(i) + aq_y(i)) % 2 == 0;
        }
    }
    CHECK(ok && n == 2 * 56 && diag == 2 * 16);
    CHECK(aq_next(aq_point("b1"), 1) < 0 && aq_next(aq_point("c1"), 1) == aq_point("d2"));
    CHECK(aq_point("f1") < 0 && aq_point("a6") < 0 && aq_point("a0") < 0);
    aq_new(&G);
    CHECK(pos()->side == 0 && pos()->chain < 0 && pos()->left[0] == 12 && pos()->left[1] == 12);
    CHECK(at("c3") < 0 && at("d3") == 0 && at("e3") == 0 && at("a3") == 1 && at("b3") == 1);
    CHECK(at("a1") == 0 && at("e2") == 0 && at("a4") == 1 && at("e5") == 1);
    CHECK(nlegal() == 4);                       /* b2, c2, d2 and d3 into the middle */
    CHECK(aq_status(&G) == AS_PLAY);
}

/* steps: forwards (straight or slanting) or sideways, never backwards */
static void test_steps(void)
{
    setup("c3", "a5", 0);                       /* c3: N NE E W NW, not S SE SW */
    CHECK(nlegal() == 5);
    int ok = 1;
    for (int i = 0; i < 5; i++) ok &= aq_y(L[i].to) >= aq_y(L[i].from) && L[i].over < 0;
    CHECK(ok);
    CHECK(!aq_script(&G, "c3-c2") && !aq_script(&G, "c3-b2") && aq_script(&G, "c3-d3") && pos()->side == 1);
    setup("a1", "c3", 1);                       /* player 1 goes down the board */
    CHECK(nlegal() == 5);
    CHECK(!aq_script(&G, "c3-c4") && !aq_script(&G, "c3-d4") && aq_script(&G, "c3-b2"));
    setup("b3", "a5", 0);                       /* b3: no diagonals there */
    CHECK(nlegal() == 3);
    setup("c5", "a1", 0);                       /* the far row: only sideways */
    CHECK(nlegal() == 2);
    aq_new(&G);                                 /* a game's worth of steps: never backwards */
    ok = 1;
    for (int k = 0; k < 60 && aq_status(&G) == AS_PLAY; k++) {
        int n = nlegal(), side = pos()->side;
        for (int i = 0; i < n; i++)
            if (L[i].over < 0) ok &= side ? aq_y(L[i].to) <= aq_y(L[i].from) : aq_y(L[i].to) >= aq_y(L[i].from);
        aq_play(&G, L[(k * 5) % n]);
    }
    CHECK(ok);
}

/* captures: in all eight directions (backwards too), over a piece next to it, onto the empty point beyond */
static void test_captures(void)
{
    setup("c3", "b2 c2 d2 b3 d3 b4 c4 d4", 0);
    CHECK(nlegal() == 8);
    int ok = 1;
    for (int i = 0; i < 8; i++) ok &= L[i].over >= 0;
    CHECK(ok);
    CHECK(aq_script(&G, "c3xc1") && at("c2") < 0 && at("c1") == 0 && pos()->left[1] == 7);
    CHECK(pos()->side == 0 && pos()->chain == aq_point("c1"));   /* b2 next, a3 beyond: it jumps on */
    setup("b3", "b2 c3 c4", 0);                 /* b3 has no diagonals: c4 cannot be jumped from there */
    CHECK(nlegal() == 2);
    setup("c3", "c4", 0);                       /* no capture when the point beyond is taken or off the board */
    G.pos[0].at[aq_point("c5")] = 0;
    CHECK(nlegal() > 0 && L[0].over < 0);
    setup("a1", "b1 c1", 0);                    /* nor over two pieces, nor over one's own */
    CHECK(nlegal() == 2);                       /* a2, b2 */
    setup("c3 c4", "a1", 0);
    CHECK(!aq_script(&G, "c3xc5"));
}

/* chains: the same piece jumps on in the same turn, a jump at a time; it alone moves */
static void test_chains(void)
{
    setup("a1 e1", "b2 d4 a5", 0);
    CHECK(aq_script(&G, "a1xc3"));
    CHECK(pos()->side == 0 && pos()->chain == aq_point("c3") && aq_status(&G) == AS_PLAY);
    CHECK(nlegal() == 1 && L[0].from == aq_point("c3"));   /* e1 cannot move now */
    CHECK(!aq_script(&G, "e1-e2"));
    CHECK(aq_script(&G, "c3xe5"));
    CHECK(pos()->side == 1 && pos()->chain < 0 && pos()->left[1] == 1 && at("e5") == 0);
    setup("a1", "b2 c4 e2", 0);                 /* written at once: a1xc3xc5, then nothing more to take */
    CHECK(aq_script(&G, "a1xc3xc5") && pos()->side == 1 && G.ply == 2);
    setup("a1", "b2 d4", 0);                    /* a chain may not stop half-way */
    CHECK(aq_script(&G, "a1xc3") && pos()->side == 0 && !aq_script(&G, "c3-c4"));
}

/* captures are compulsory: a step is not allowed while a capture is */
static void test_compulsory(void)
{
    setup("a1 e1", "e2", 1);                    /* e2 can take... nothing (e1 has no beyond); e2-d2 etc. are steps */
    int n = nlegal(), steps = 1;
    for (int i = 0; i < n; i++) steps &= L[i].over < 0;
    CHECK(n > 0 && steps);
    setup("a1 c2", "c3", 0);                    /* c2 can take c3 (onto c4): a1's steps are not allowed */
    CHECK(nlegal() == 1 && L[0].from == aq_point("c2") && L[0].over == aq_point("c3"));
    CHECK(!aq_script(&G, "a1-a2") && !aq_script(&G, "c2-b2") && aq_script(&G, "c2xc4"));
    aq_new(&G);                                 /* a real opening: after d3-c3, b3 must take */
    CHECK(aq_script(&G, "d3-c3"));
    n = nlegal();
    int caps = 1;
    for (int i = 0; i < n; i++) caps &= L[i].over >= 0;
    CHECK(n > 0 && caps);
}

/* the ends: no pieces, no move; the draws */
static void test_ends(void)
{
    setup("a1", "b2", 0);                       /* the last piece taken: player 1 has none, and lost */
    CHECK(aq_script(&G, "a1xc3") && pos()->left[1] == 0 && aq_status(&G) == AS_STUCK && pos()->side == 1);
    setup("b1 c1", "a1", 1);                    /* a1 cannot step sideways (b1), nor take (c1 behind), nor go up */
    CHECK(nlegal() == 0 && aq_status(&G) == AS_STUCK);
    setup("a5", "e1", 0);                       /* sideways and back: the same position a third time */
    CHECK(aq_script(&G, "a5-b5 e1-d1 b5-a5 d1-e1 a5-b5 e1-d1 b5-a5"));
    CHECK(aq_status(&G) == AS_PLAY);
    CHECK(aq_script(&G, "d1-e1") && aq_status(&G) == AS_REPETITION);
    setup("a5", "e1", 0);                       /* fifty moves each without a capture */
    G.pos[0].quiet = AQ_QUIET - 1;
    CHECK(aq_status(&G) == AS_PLAY && aq_script(&G, "a5-b5") && aq_status(&G) == AS_QUIET);
    setup("a1", "b2 e5", 0);                    /* a capture starts the count again */
    G.pos[0].quiet = AQ_QUIET - 1;
    CHECK(aq_script(&G, "a1xc3") && pos()->quiet == 0 && aq_status(&G) == AS_PLAY);
}

/* undo: back one move (one jump) at a time, all the way to the start */
static void test_undo(void)
{
    aq_new(&G);
    aqpos start = *pos();
    CHECK(!aq_undo(&G));
    CHECK(aq_script(&G, "d3-c3 b3xd3 e3xc3"));
    CHECK(G.ply == 3 && pos()->left[0] == 11 && pos()->left[1] == 11);
    int n = 0;
    while (aq_undo(&G)) n++;
    CHECK(n == 3 && !memcmp(pos(), &start, sizeof start));
    setup("a1", "b2 d4 e5", 0);
    CHECK(aq_script(&G, "a1xc3") && aq_undo(&G) && pos()->chain < 0 && at("a1") == 0 && at("b2") == 1);
    CHECK(!aq_script(&G, "a1-c3x") && !aq_script(&G, "zz"));
}

/* ---- whole turns: history() (alquerque.c: aq_turns, aq_turn_text) gives one entry per whole turn, plies() the
 * rules' moves (G.ply). A seat played on another device reads a turn with script(), whole: the line is taken only
 * when the turn count rose by one and the turn's text is the line; else undo() until plies() is what it was
 * (shell.c remote_play). The line is read from a zeroed slot of the remote seat's size (remote.h). */
static int same(const aqpos *a, const aqpos *b)
{
    return !memcmp(a->at, b->at, sizeof a->at) && a->side == b->side && a->chain == b->chain &&
           a->left[0] == b->left[0] && a->left[1] == b->left[1] && a->quiet == b->quiet;
}

/* the line s read as the shell reads it: 1 taken; refused: every move of it taken back */
static int take(const char *s)
{
    char slot[REMOTE_MOVE_MAX + 3] = {0};
    if (strlen(s) > REMOTE_MOVE_MAX) return 0;
    memcpy(slot, s, strlen(s));
    int before = aq_turns(&G), made = G.ply;
    if (aq_status(&G) != AS_PLAY) return 0;
    int ok = aq_script(&G, slot), after = aq_turns(&G);
    char m[BOT_MOVE_CAP] = "";
    if (ok && after == before + 1 && aq_turn_text(&G, before, m, sizeof m) && !strcmp(m, s)) return 1;
    while (G.ply > made && aq_undo(&G)) {}
    return 0;
}

/* the bot's writer (alquerque_bot.c: encode, decode, aqb_write), copied: the turn's moves in the notation */
static int bot_encode(aqmove m) { return m.from | m.to << 5 | (m.over + 1) << 10; }
static aqmove bot_decode(int m) { return (aqmove){(int8_t)(m & 31), (int8_t)(m >> 5 & 31), (int8_t)((m >> 10) - 1)}; }
static void bot_write(const int *moves, int n, char *out, int cap)
{
    int k = 0;
    for (int i = 0; i < n && k + 6 < cap; i++) {
        aqmove x = bot_decode(moves[i]);
        if (!i) k += snprintf(out + k, (size_t)(cap - k), "%c%c", 'a' + aq_x(x.from), '1' + aq_y(x.from));
        k += snprintf(out + k, (size_t)(cap - k), "%c%c%c", x.over >= 0 ? 'x' : '-',
                      'a' + aq_x(x.to), '1' + aq_y(x.to));
    }
}

static struct { int turns, chains, longest, mid, bad; } W;

/* every whole turn from the position at ply `start` (turn count t), a move of the rules at a time (depth first):
 * mid-chain the count is still t; at the turn's end its text is the bot's, and read by take() from the start it
 * reaches the same position with the count t + 1 and every move of it in plies() */
static void walk(int start, int t)
{
    if (G.ply > start && pos()->side != G.pos[start].side) {
        int k = G.ply - start, mv[AQ_PIECES + 1];
        aqmove made[AQ_PIECES + 1];
        char text[BOT_MOVE_CAP], bot[BOT_MOVE_CAP] = "";
        for (int j = 0; j < k && j <= AQ_PIECES; j++) mv[j] = bot_encode(made[j] = G.move[start + j]);
        bot_write(mv, k, bot, sizeof bot);
        aqpos end = *pos();
        int len = aq_turn_text(&G, t, text, sizeof text);
        W.bad += aq_turns(&G) != t + 1 || len != 2 + 3 * k || strcmp(text, bot);
        for (int j = 0; j < k; j++) W.bad += !aq_undo(&G);
        int good = G.ply == start && take(text) && G.ply == start + k && aq_turns(&G) == t + 1 && same(pos(), &end);
        if (!good && !W.bad) printf("walk: turn %d '%s' (bot '%s') not read back to its position\n", t, text, bot);
        W.bad += !good;
        while (G.ply > start) aq_undo(&G);
        for (int j = 0; j < k && j <= AQ_PIECES; j++) aq_play(&G, made[j]);   /* as it came: the caller undoes */
        W.bad += G.ply != start + k || !same(pos(), &end);
        W.turns++;
        W.chains += k > 1;
        if (k > W.longest) W.longest = k;
        return;
    }
    if (G.ply - start > AQ_PIECES) {            /* (more jumps than enemy pieces: never) */
        W.bad++;
        printf("walk: no end at ply %d from %d, side %d chain %d\n", G.ply, start, pos()->side, pos()->chain);
        return;
    }
    if (G.ply > start) {
        W.mid++;
        W.bad += aq_turns(&G) != t;             /* a turn half made is not counted */
    }
    aqmove l[AQ_MAX_MOVES];
    int n = aq_legal(pos(), l);
    for (int i = 0; i < n; i++) {
        int before = G.ply;
        W.bad += !aq_play(&G, l[i]) || G.ply != before + 1;
        walk(start, t);
        W.bad += !aq_undo(&G) || G.ply != before;
    }
}

/* a fixed game: at each turn's start every whole turn walked; then one played, move (7 * ply + 3) mod the legal
 * count, to the game's end */
static void test_turns_walk(void)
{
    memset(&W, 0, sizeof W);
    aq_new(&G);
    int positions = 0;
    while (aq_status(&G) == AS_PLAY && positions < 400) {
        int t = aq_turns(&G), side = pos()->side;
        positions++;
        walk(G.ply, t);
        do {
            aqmove l[AQ_MAX_MOVES];
            int n = aq_legal(pos(), l);
            aq_play(&G, l[(7u * (unsigned)G.ply + 3u) % (unsigned)n]);
        } while (pos()->side == side);
        W.bad += aq_turns(&G) != t + 1;
    }
    printf("alquerque turns: %d positions, %d whole turns walked (%d chains, the longest %d jumps), %d half-made "
           "turns, ended %d at ply %d, turn %d\n", positions, W.turns, W.chains, W.longest, W.mid, (int)aq_status(&G),
           G.ply, aq_turns(&G));
    CHECK(!W.bad && positions > 20 && W.chains > 0 && W.longest >= 2 && W.mid > 0);
}

/* the turn's text: whole, or "" when it does not fit; none past the turns made */
static void test_turn_text(void)
{
    char t[16] = "x";
    setup("a1 e1", "b2 d4 a5", 0);
    CHECK(aq_script(&G, "a1xc3") && aq_turns(&G) == 0 && G.ply == 1);   /* half made: not counted */
    CHECK(aq_turn_text(&G, 0, t, sizeof t) == 0 && !t[0]);
    CHECK(aq_script(&G, "c3xe5") && aq_turns(&G) == 1 && G.ply == 2);
    CHECK(aq_turn_text(&G, 0, t, sizeof t) == 8 && !strcmp(t, "a1xc3xe5"));
    t[0] = 'x';
    CHECK(aq_turn_text(&G, 0, t, 8) == 0 && !t[0]);                     /* never cut */
    CHECK(aq_turn_text(&G, 1, t, sizeof t) == 0 && aq_turn_text(&G, -1, t, sizeof t) == 0 && !t[0]);
    CHECK(aq_turn_text(&G, 0, NULL, 8) == 0);
    aq_new(&G);
    CHECK(aq_script(&G, "d3-c3 b3xd3 e3xc3") && aq_turns(&G) == 3);
    CHECK(aq_turn_text(&G, 0, t, sizeof t) == 5 && !strcmp(t, "d3-c3"));
    CHECK(aq_turn_text(&G, 1, t, sizeof t) == 5 && !strcmp(t, "b3xd3"));
    CHECK(aq_turn_text(&G, 2, t, sizeof t) == 5 && !strcmp(t, "e3xc3"));
}

/* a refused line leaves nothing: the game as it was, plies() and the count too */
static int refused(const char *s)
{
    aqpos was = *pos();
    int ply = G.ply, turns = aq_turns(&G);
    return !take(s) && G.ply == ply && aq_turns(&G) == turns && same(pos(), &was);
}

/* the reader's lenient forms (aq_script takes each, the round trip refuses it), a word stopping short, a later step
 * not legal, two turns in one, a 63-character word ending mid-point */
static void test_lenient(void)
{
    aq_new(&G);
    CHECK(refused("c2c3") && refused("c2xc3") && refused("c2-c3 ") && refused(" c2-c3"));
    CHECK(refused("c2-c3-c4") && refused("c2-c3 b4-b3") && refused("c2-c3x") && refused("c2-c3-"));
    CHECK(refused("c2-") && refused("c2") && refused("C2-C3") && refused("c2-c5") && refused("b4-b3"));
    CHECK(take("c2-c3") && G.ply == 1 && aq_turns(&G) == 1);
    setup("b2", "c3 c4 e5", 0);
    CHECK(refused("b2-d4") && refused("b2d4") && refused("b2xd4") && refused("b2xd4-b4") && refused("b2d4b4"));
    CHECK(refused("b2-d4-b4") && refused("b2-d4xb4") && refused("b2xd4xb4 ") && refused("b2xd4xb4xd4"));
    CHECK(refused("b2xd4xa4") && refused("b2xd4xb4 e5-e4") && refused("b2xd4xb4e5-e4"));
    CHECK(take("b2xd4xb4") && G.ply == 2 && aq_turns(&G) == 1 && pos()->side == 1);
    setup("a1 e1", "b2 d4 a5", 0);
    CHECK(refused("a1xc3") && refused("a1xc3xa1") && refused("a1-c3-e5") && refused("a1c3e5"));
    char word[REMOTE_MOVE_MAX + 1];
    int k = snprintf(word, sizeof word, "b2xd4xb4");
    while (k < REMOTE_MOVE_MAX - 1) k += snprintf(word + k, sizeof word - (size_t)k, "xd4xb4");
    word[REMOTE_MOVE_MAX - 1] = 'x';
    word[REMOTE_MOVE_MAX] = 0;
    setup("b2", "c3 c4 e5", 0);
    CHECK(strlen(word) == REMOTE_MOVE_MAX && refused(word) && G.ply == 0);
}

int main(void)
{
    test_board();
    test_steps();
    test_captures();
    test_chains();
    test_compulsory();
    test_ends();
    test_undo();
    test_turn_text();
    test_turns_walk();
    test_lenient();
    printf("alquerque: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
