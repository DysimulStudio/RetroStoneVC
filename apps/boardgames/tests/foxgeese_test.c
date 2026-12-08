/*
 * Fox and geese: the rules' test (the board, the geese's steps, the fox's jumps and chains, the ends, draws, undo).
 * No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/foxgeese.h"
#include "bots.h"
#include "remote.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static fggame G;
static fgmove L[FG_MAX_MOVES];

/* a position: the geese ("c3 d5"), the fox's point, who moves */
static void setup(const char *geese, const char *fox, int side)
{
    fg_new(&G);
    fgpos *p = &G.pos[0];
    memset(p->at, -1, sizeof p->at);
    p->geese = 0;
    for (const char *t = geese; *t; t++) {
        int pt = fg_point(t);
        if (pt < 0) continue;
        p->at[pt] = FG_GOOSE;
        p->geese++;
        t++;
    }
    p->fox = (int8_t)fg_point(fox);
    p->at[p->fox] = FG_FOX;
    p->side = (uint8_t)side;
}

static const fgpos *pos(void) { return fg_pos(&G); }
static int nlegal(void) { return fg_legal(pos(), L); }
static int at(const char *pt) { return pos()->at[fg_point(pt)]; }

/* the board: 33 points, 72 lines between neighbours (52 along rows and columns, 20 diagonals), the start */
static void test_board(void)
{
    fg_init();
    int n = 0, ok = 1, diag = 0;
    for (int i = 0; i < FG_POINTS; i++) {
        char name[3] = {(char)('a' + fg_x[i]), (char)('1' + fg_y[i]), 0};
        CHECK(fg_point(name) == i);
        for (int d = 0; d < 8; d++) {
            int j = fg_next[i][d];
            if (j < 0) continue;
            n++;
            diag += fg_dx[d] && fg_dy[d];
            ok &= fg_next[j][(d + 4) % 8] == i && fg_x[j] == fg_x[i] + fg_dx[d] && fg_y[j] == fg_y[i] + fg_dy[d];
        }
    }
    CHECK(ok && n == 2 * 72 && diag == 2 * 20);
    CHECK(fg_point("a1") < 0 && fg_point("b2") < 0 && fg_point("f6") < 0 && fg_point("h4") < 0);
    fg_new(&G);
    CHECK(pos()->geese == 13 && pos()->side == 0 && at("d4") == FG_FOX && at("g3") == FG_GOOSE && at("d1") == 0);
    CHECK(nlegal() == 10);                      /* the third row: a3 2, b3 1, c3 2, d3 0, e3 2, f3 1, g3 2 */
}

/* the geese: forwards and sideways, never backwards, never a jump */
static void test_geese(void)
{
    setup("d5", "d1", 0);                       /* d5: no diagonals there */
    CHECK(nlegal() == 3);
    setup("c5", "d1", 0);                       /* c5: up, up and right, both sides */
    CHECK(nlegal() == 4);
    CHECK(!fg_script(&G, "c5-c4") && !fg_script(&G, "c5-b4") && fg_script(&G, "c5-b5") && pos()->side == 1);
    setup("d3 d4", "d5", 0);                    /* no jumping over the fox, nor over a goose */
    CHECK(!fg_script(&G, "d3-d5") && !fg_script(&G, "d4-d6"));
    fg_new(&G);                                 /* a whole game's worth of geese moves: never down */
    int ok = 1;
    for (int k = 0; k < 40 && fg_status(&G) == FS_PLAY; k++) {
        int n = nlegal();
        for (int i = 0; i < n && pos()->side == 0; i++) ok &= fg_y[L[i].to] >= fg_y[L[i].from] && L[i].over < 0;
        fg_play(&G, L[(k * 7) % n]);
    }
    CHECK(ok);
}

/* the fox: steps every way, a jump not compulsory, a chain of jumps that must go on */
static void test_fox(void)
{
    setup("d5 d3 a3 b3 f3 g3 c1 d1 e1", "d6", 1);
    CHECK(nlegal() == 7 + 1);                   /* steps all round but d5, the jump over d5 */
    CHECK(fg_script(&G, "d6-c6") && pos()->side == 0 && pos()->geese == 9);   /* the fox may step instead */
    fg_undo(&G);
    CHECK(fg_script(&G, "d6xd4") && pos()->side == 1 && pos()->chain && at("d5") < 0 && pos()->geese == 8);
    CHECK(nlegal() == 1 && L[0].over == fg_point("d3") && L[0].to == fg_point("d2"));
    CHECK(fg_status(&G) == FS_FEW);            /* 8 geese left: already won */
    setup("d5 d3 a3 b3 f3 g3 c1 d1 e1 a5", "d6", 1);
    CHECK(fg_script(&G, "d6xd4xd2") && pos()->side == 0 && !pos()->chain && pos()->geese == 8 && at("d2") == 1);
    setup("e4 c1 d1 e1 c2 d2 e2 a3 b3", "d5", 1);   /* no diagonal through d5: no jump over e4, four steps */
    CHECK(!fg_script(&G, "d5xf3") && nlegal() == 4);
    setup("e5 c3 a3 b3 f3 g3 c1 d1 e1 a5 g5", "e6", 1);   /* one jump, then none: the geese's turn */
    CHECK(fg_script(&G, "e6xe4") && pos()->side == 0 && !pos()->chain && pos()->geese == 10);
}

/* the ends: the fox trapped, fewer than 9 geese, geese that cannot move */
static void test_ends(void)
{
    setup("c7 e7 d5 d4 c6 a3 b3 c3 e3 f3 g3", "d7", 0);
    CHECK(fg_status(&G) == FS_PLAY);
    CHECK(fg_script(&G, "c6-d6") && pos()->side == 1 && fg_status(&G) == FS_TRAPPED);
    setup("d5 a3 b3 c3 e3 f3 g3 c1 d1 e1", "d6", 1);
    CHECK(fg_script(&G, "d6xd4") && pos()->geese == 9 && fg_status(&G) == FS_PLAY);
    setup("d5 a3 b3 c3 e3 f3 g3 c1 d1", "d6", 1);
    CHECK(fg_script(&G, "d6xd4") && pos()->geese == 8 && fg_status(&G) == FS_FEW);
    setup("a5 b5 c5 d5 e5 f5 g5 c6 d6 e6 c7 d7 e7", "d3", 0);
    CHECK(fg_status(&G) == FS_STUCK);
    G.pos[0].side = 1;
    CHECK(fg_status(&G) == FS_PLAY);
}

/* draws: the third time the same position; 50 moves each without a capture or a goose going forwards */
static void test_draws(void)
{
    setup("c1 d1 e1 c2 d2 e2 a3 b3 d3", "d7", 0);
    CHECK(fg_script(&G, "d3-c3 d7-d6 c3-d3 d6-d7") && fg_status(&G) == FS_PLAY);
    CHECK(fg_script(&G, "d3-c3 d7-d6 c3-d3") && fg_status(&G) == FS_PLAY);
    CHECK(fg_script(&G, "d6-d7") && fg_status(&G) == FS_REPETITION);
    setup("c1 d1 e1 c2 d2 e2 a3 b3 d3", "d7", 0);
    G.pos[0].quiet = FG_QUIET - 2;
    CHECK(fg_script(&G, "d3-c3") && fg_status(&G) == FS_PLAY);
    CHECK(fg_script(&G, "d7-d6") && fg_status(&G) == FS_QUIET);
    fg_undo(&G);
    CHECK(fg_undo(&G) && fg_script(&G, "d3-d4") && pos()->quiet == 0);   /* forwards: the count starts again */
}

/* undo: a move at a time, through a chain of jumps, back to the start */
static void test_undo(void)
{
    setup("d5 d3 a3 b3 f3 g3 c1 d1 e1 a5", "d6", 1);
    fgpos start = *pos();
    CHECK(fg_script(&G, "d6xd4xd2"));
    CHECK(fg_undo(&G) && pos()->chain && pos()->side == 1 && at("d3") == 0 && at("d4") == 1 && pos()->geese == 9);
    while (fg_undo(&G)) {}
    CHECK(G.ply == 0 && !memcmp(pos(), &start, sizeof start) && !fg_undo(&G));
    fg_new(&G);
    CHECK(!fg_script(&G, "d4-d5") && !fg_script(&G, "c3") && !fg_script(&G, "b2-b3") && !fg_script(&G, "zz"));
}

/* ---- whole turns: history() (foxgeese.c: fg_turns, fg_turn_text) gives one entry per whole turn, plies() the
 * rules' moves (G.ply). A seat played on another device reads a turn with script(), whole: the line is taken only
 * when the turn count rose by one and the turn's text is the line; else undo() until plies() is what it was
 * (shell.c remote_play). The line is read from a zeroed slot of the remote seat's size (remote.h). */
static int same(const fgpos *a, const fgpos *b)
{
    return !memcmp(a->at, b->at, sizeof a->at) && a->side == b->side && a->chain == b->chain && a->fox == b->fox &&
           a->geese == b->geese && a->quiet == b->quiet;
}

/* the line s read as the shell reads it: 1 taken; refused: every move of it taken back */
static int take(const char *s)
{
    char slot[REMOTE_MOVE_MAX + 3] = {0};
    if (strlen(s) > REMOTE_MOVE_MAX) return 0;
    memcpy(slot, s, strlen(s));
    int before = fg_turns(&G), made = G.ply;
    if (fg_status(&G) != FS_PLAY) return 0;
    int ok = fg_script(&G, slot), after = fg_turns(&G);
    char m[BOT_MOVE_CAP] = "";
    if (ok && after == before + 1 && fg_turn_text(&G, before, m, sizeof m) && !strcmp(m, s)) return 1;
    while (G.ply > made && fg_undo(&G)) {}
    return 0;
}

/* the bot's writer (foxgeese_bot.c: encode, decode, fgb_write), copied: the turn's moves in the notation */
static int bot_encode(fgmove m) { return m.from | m.to << 6 | (m.over + 1) << 12; }
static fgmove bot_decode(int m) { return (fgmove){(int8_t)(m & 63), (int8_t)(m >> 6 & 63), (int8_t)((m >> 12) - 1)}; }
static void bot_write(const int *moves, int n, char *out, int cap)
{
    int k = 0;
    for (int i = 0; i < n && k + 6 < cap; i++) {
        fgmove x = bot_decode(moves[i]);
        if (!i) k += snprintf(out + k, (size_t)(cap - k), "%c%c", 'a' + fg_x[x.from], '1' + fg_y[x.from]);
        k += snprintf(out + k, (size_t)(cap - k), "%c%c%c", x.over >= 0 ? 'x' : '-',
                      'a' + fg_x[x.to], '1' + fg_y[x.to]);
    }
}

static struct { int turns, chains, longest, mid, ends, bad; } W;

/* the turn begun at ply `start` is over: the side changed, or the game is over (the fifth goose) */
static int over(int start) { return G.ply > start && (pos()->side != G.pos[start].side || pos()->geese < FG_FOX_WINS); }

/* every whole turn from the position at ply `start` (turn count t), a move of the rules at a time (depth first):
 * mid-chain the count is still t; at the turn's end its text is the bot's, and read by take() from the start it
 * reaches the same position with the count t + 1 and every move of it in plies() */
static void walk(int start, int t)
{
    if (over(start)) {
        int k = G.ply - start, mv[FG_GEESE + 1];
        fgmove made[FG_GEESE + 1];
        char text[BOT_MOVE_CAP], bot[BOT_MOVE_CAP] = "";
        for (int j = 0; j < k && j <= FG_GEESE; j++) mv[j] = bot_encode(made[j] = G.move[start + j]);
        bot_write(mv, k, bot, sizeof bot);
        fgpos end = *pos();
        int len = fg_turn_text(&G, t, text, sizeof text);
        W.bad += fg_turns(&G) != t + 1 || len != 2 + 3 * k || strcmp(text, bot);
        for (int j = 0; j < k; j++) W.bad += !fg_undo(&G);
        int good = G.ply == start && take(text) && G.ply == start + k && fg_turns(&G) == t + 1 && same(pos(), &end);
        if (!good && !W.bad) printf("walk: turn %d '%s' (bot '%s') not read back to its position\n", t, text, bot);
        W.bad += !good;
        while (G.ply > start) fg_undo(&G);
        for (int j = 0; j < k && j <= FG_GEESE; j++) fg_play(&G, made[j]);   /* as it came: the caller undoes */
        W.bad += G.ply != start + k || !same(pos(), &end);
        W.turns++;
        W.chains += k > 1;
        W.ends += pos()->geese < FG_FOX_WINS && pos()->chain;   /* the game over with jumps left */
        if (k > W.longest) W.longest = k;
        return;
    }
    if (G.ply - start > FG_GEESE) {             /* (more jumps than geese: never) */
        W.bad++;
        return;
    }
    if (G.ply > start) {
        W.mid++;
        W.bad += fg_turns(&G) != t;             /* a turn half made is not counted */
    }
    fgmove l[FG_MAX_MOVES];
    int n = fg_legal(pos(), l);
    for (int i = 0; i < n; i++) {
        int before = G.ply;
        W.bad += !fg_play(&G, l[i]) || G.ply != before + 1;
        walk(start, t);
        W.bad += !fg_undo(&G) || G.ply != before;
    }
}

/* a fixed game: at each turn's start every whole turn walked; then one played, move (7 * ply + 3) mod the legal
 * count (a jump first when the fox has one), to the game's end */
static int fixed_game(void)
{
    int positions = 0;
    while (fg_status(&G) == FS_PLAY && positions < 400) {
        int t = fg_turns(&G), start = G.ply;
        positions++;
        walk(G.ply, t);
        do {
            fgmove l[FG_MAX_MOVES];
            int n = fg_legal(pos(), l), k = (int)((7u * (unsigned)G.ply + 3u) % (unsigned)n);
            for (int i = 0; i < n; i++)
                if (l[i].over >= 0) k = i;
            fg_play(&G, l[k]);
        } while (!over(start));
        W.bad += fg_turns(&G) != t + 1;
    }
    return positions;
}

static void test_turns_walk(void)
{
    memset(&W, 0, sizeof W);
    fg_new(&G);
    int positions = fixed_game();
    printf("foxgeese turns: %d positions, %d whole turns walked (%d chains), ended %d at ply %d, turn %d; %d bad\n",
           positions, W.turns, W.chains, (int)fg_status(&G), G.ply, fg_turns(&G), W.bad);
    CHECK(!W.bad && positions > 20);
    /* positions of chains, to the game's end: thirteen geese and a chain of three (d7xd5xd3xb3); nine geese, the
     * fifth taken with a jump left (d6xd4) */
    memset(&W, 0, sizeof W);
    setup("d6 d4 c3 a3 g3 a4 g4 a5 g5 c1 e1 c2 e2", "d7", 1);
    positions = fixed_game();
    setup("d5 d3 a3 b3 f3 g3 c1 d1 e1", "d6", 1);
    positions += fixed_game();
    printf("foxgeese turns among the geese: %d positions, %d whole turns walked (%d chains, the longest %d jumps, %d "
           "ended by the game with jumps left), %d half-made turns; %d bad\n", positions, W.turns, W.chains,
           W.longest, W.ends, W.mid, W.bad);
    CHECK(!W.bad && W.chains > 0 && W.longest >= 3 && W.ends > 0 && W.mid > 0);
}

/* the turn's text: whole, or "" when it does not fit; none past the turns made; the fifth goose ends the turn */
static void test_turn_text(void)
{
    char t[16] = "x";
    setup("d5 d3 a3 b3 f3 g3 c1 d1 e1 a5", "d6", 1);
    CHECK(fg_script(&G, "d6xd4") && fg_turns(&G) == 0 && G.ply == 1);   /* half made: not counted */
    CHECK(fg_turn_text(&G, 0, t, sizeof t) == 0 && !t[0]);
    CHECK(fg_script(&G, "d4xd2") && fg_turns(&G) == 1 && G.ply == 2);
    CHECK(fg_turn_text(&G, 0, t, sizeof t) == 8 && !strcmp(t, "d6xd4xd2"));
    t[0] = 'x';
    CHECK(fg_turn_text(&G, 0, t, 8) == 0 && !t[0]);                     /* never cut */
    CHECK(fg_turn_text(&G, 1, t, sizeof t) == 0 && fg_turn_text(&G, -1, t, sizeof t) == 0 && !t[0]);
    CHECK(fg_turn_text(&G, 0, NULL, 8) == 0);
    setup("d5 d3 a3 b3 f3 g3 c1 d1 e1", "d6", 1);   /* the fifth goose: the game over, a jump left, the turn over */
    CHECK(fg_script(&G, "d6xd4") && pos()->chain && pos()->side == 1 && fg_status(&G) == FS_FEW);
    CHECK(fg_turns(&G) == 1 && fg_turn_text(&G, 0, t, sizeof t) == 5 && !strcmp(t, "d6xd4"));
    CHECK(fg_script(&G, "d4xd2") && fg_turns(&G) == 2);   /* a jump after the end: a turn of its own */
    fg_new(&G);
    CHECK(fg_script(&G, "c3-c4 d4-d5 c4-b4") && fg_turns(&G) == 3);
    CHECK(fg_turn_text(&G, 0, t, sizeof t) == 5 && !strcmp(t, "c3-c4"));
    CHECK(fg_turn_text(&G, 1, t, sizeof t) == 5 && !strcmp(t, "d4-d5"));
    CHECK(fg_turn_text(&G, 2, t, sizeof t) == 5 && !strcmp(t, "c4-b4"));
}

/* a refused line leaves nothing: the game as it was, plies() and the count too */
static int refused(const char *s)
{
    fgpos was = *pos();
    int ply = G.ply, turns = fg_turns(&G);
    return !take(s) && G.ply == ply && fg_turns(&G) == turns && same(pos(), &was);
}

/* the reader's lenient forms (fg_script takes each, the round trip refuses it), a word stopping short, a later step
 * not legal, two turns in one, a jump past the game's end, a 63-character word ending mid-point */
static void test_lenient(void)
{
    fg_new(&G);
    CHECK(refused("c3c4") && refused("c3xc4") && refused("c3-c4 ") && refused(" c3-c4"));
    CHECK(refused("c3-c4-c5") && refused("c3-c4 d4-d5") && refused("c3-c4x") && refused("c3-c4-"));
    CHECK(refused("c3-") && refused("c3") && refused("C3-C4") && refused("c3-c5") && refused("d4-d5"));
    CHECK(take("c3-c4") && G.ply == 1 && fg_turns(&G) == 1);
    setup("d5 d3 a3 b3 f3 g3 c1 d1 e1 a5", "d6", 1);
    CHECK(refused("d6-d4") && refused("d6d4") && refused("d6xd4") && refused("d6xd4-d2") && refused("d6d4d2"));
    CHECK(refused("d6-d4-d2") && refused("d6-d4xd2") && refused("d6xd4xd2 ") && refused("d6xd4xd2xd4"));
    CHECK(refused("d6xd4xb4") && refused("d6xd4xd2 a5-a6") && refused("d6xd4xd2a5-a6"));
    CHECK(take("d6xd4xd2") && G.ply == 2 && fg_turns(&G) == 1 && pos()->side == 0);
    setup("d5 d3 a3 b3 f3 g3 c1 d1 e1", "d6", 1);   /* the fifth goose ends it: a jump after it is refused */
    CHECK(refused("d6xd4xd2") && refused("d6d4") && take("d6xd4") && fg_status(&G) == FS_FEW && refused("d4xd2"));
    char word[REMOTE_MOVE_MAX + 1];
    int k = snprintf(word, sizeof word, "d6xd4xd2");
    while (k < REMOTE_MOVE_MAX - 1) k += snprintf(word + k, sizeof word - (size_t)k, "xd4xd6");
    word[REMOTE_MOVE_MAX - 1] = 'x';
    word[REMOTE_MOVE_MAX] = 0;
    setup("d5 d3 a3 b3 f3 g3 c1 d1 e1 a5", "d6", 1);
    CHECK(strlen(word) == REMOTE_MOVE_MAX && refused(word) && G.ply == 0);
}

int main(void)
{
    test_board();
    test_geese();
    test_fox();
    test_ends();
    test_draws();
    test_undo();
    test_turn_text();
    test_turns_walk();
    test_lenient();
    printf("foxgeese: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
