/*
 * Spread: the rules' test (the start and the boards, clones and jumps, the pieces turned, the end: a full board, no
 * move and the empty cells to the other player, the idle count; undo; whole random games from a seed). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/spread.h"
#include "remote.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static spdgame G;

static int at(const char *s) { return spd_pos(&G)->c[spd_cell(s)]; }

/* a position: "a1 b2" player 0's pieces, then player 1's, "#" blocked cells; side to move */
static void setup(const char *p0, const char *p1, const char *blocks, int side)
{
    spd_new(&G, 0);
    spdpos *p = &G.pos[0];
    memset(p, 0, sizeof *p);
    const char *l[3] = {p0, p1, blocks};
    for (int k = 0; k < 3; k++)
        for (const char *t = l[k]; *t; t++) {
            if (*t == ' ') continue;
            p->c[spd_cell(t)] = (uint8_t)(k == 2 ? SPD_BLOCK : SPD_P0 + k);
            t++;
        }
    p->side = (uint8_t)side;
}

static void test_start(void)
{
    for (int b = 0; b < SPD_BOARDS; b++) {
        spd_new(&G, b);
        const spdpos *p = spd_pos(&G);
        CHECK(at("a1") == SPD_P0 && at("g7") == SPD_P0 && at("a7") == SPD_P1 && at("g1") == SPD_P1);
        CHECK(spd_count(p, 0) == 2 && spd_count(p, 1) == 2 && p->side == 0);
        int blocks = 0;
        for (int c = 0; c < SPD_CELLS; c++) {
            blocks += p->c[c] == SPD_BLOCK;
            /* symmetric: turned round, and mirrored with the players swapped */
            int x = c % SPD_N, y = c / SPD_N, r = SPD_AT(6 - x, 6 - y), m = SPD_AT(6 - x, y);
            CHECK((p->c[c] == SPD_BLOCK) == (p->c[r] == SPD_BLOCK) && (p->c[c] == SPD_BLOCK) == (p->c[m] == SPD_BLOCK));
        }
        CHECK(b == 0 ? blocks == 0 : blocks >= 4);
    }
    spd_new(&G, 0);
    spdmove m[SPD_MAX_MOVES];
    CHECK(spd_legal(spd_pos(&G), m) == 16);     /* each corner: 3 clones, 5 jumps */
}

static void test_moves(void)
{
    spd_new(&G, 0);
    CHECK(spd_script(&G, "a1b2"));              /* a clone: a1 stays */
    CHECK(at("a1") == SPD_P0 && at("b2") == SPD_P0 && spd_pos(&G)->idle == 0 && spd_pos(&G)->side == 1);
    CHECK(spd_script(&G, "a7a5"));              /* a jump: a7 is left */
    CHECK(at("a7") == SPD_EMPTY && at("a5") == SPD_P1 && spd_pos(&G)->idle == 1);
    CHECK(!spd_script(&G, "a1a4"));             /* three away */
    CHECK(!spd_script(&G, "b2a1"));             /* onto a piece */
    CHECK(!spd_script(&G, "a5a4"));             /* not the mover's */
    /* the turns: every enemy piece next to the cell reached */
    setup("d4", "c5 d5 e5 c3 e3 f6 b4", "", 0);
    CHECK(spd_script(&G, "d4c4"));              /* c4's neighbours: b4 c5 d5 c3, not e5 e3 f6 */
    CHECK(at("b4") == SPD_P0 && at("c5") == SPD_P0 && at("d5") == SPD_P0 && at("c3") == SPD_P0);
    CHECK(at("e5") == SPD_P1 && at("e3") == SPD_P1 && at("f6") == SPD_P1);
    CHECK(spd_count(spd_pos(&G), 0) == 6 && spd_count(spd_pos(&G), 1) == 3);
    setup("a1", "b2", "a2 b1", 0);
    CHECK(!spd_script(&G, "a1a2"));             /* blocked */
    CHECK(spd_script(&G, "a1c1"));              /* jumps over a block */
    CHECK(at("b2") == SPD_P0);
}

static void test_end(void)
{
    /* player 1 has no move: player 0 takes the empty cells */
    setup("a1 b1 c1 a2 c2 a3 b3 c3", "b2", "", 1);
    CHECK(spd_status(&G) == SPD_PLAY);          /* b2 can jump out */
    setup("a1 b1 c1 d1 e1 a2 c2 e2 a3 b3 c3 d3 e3 a4 b4 c4 d4 e4 a5 b5 c5 d5 e5 d2", "b2", "", 1);
    CHECK(spd_status(&G) == SPD_WIN0 && spd_filler(&G) == 0);   /* hemmed in: no move */
    setup("d4", "", "", 1);                     /* no pieces: no move */
    CHECK(spd_status(&G) == SPD_WIN0 && spd_filler(&G) == 0 && spd_score(&G, 0) == 49 && spd_score(&G, 1) == 0);
    /* a full board */
    setup("", "", "", 0);
    for (int c = 0; c < SPD_CELLS; c++) G.pos[0].c[c] = (uint8_t)(c < 24 ? SPD_P0 : SPD_P1);
    CHECK(spd_status(&G) == SPD_WIN1 && spd_filler(&G) == -1);
    for (int c = 0; c < SPD_CELLS; c++) G.pos[0].c[c] = (uint8_t)(c == 48 ? SPD_BLOCK : c < 24 ? SPD_P0 : SPD_P1);
    CHECK(spd_status(&G) == SPD_DRAW);
    /* 50 jumps in a row: counted */
    setup("a1", "g7", "", 0);
    const char *walk[4] = {"a1a3", "g7g5", "a3a1", "g5g7"};
    int i = 0;
    while (spd_status(&G) == SPD_PLAY && i < 100) CHECK(spd_script(&G, walk[i++ % 4]));
    CHECK(i == SPD_IDLE && spd_status(&G) == SPD_DRAW && spd_filler(&G) == -1);
}

static uint32_t rnd;
static int next(int n)
{
    rnd = rnd * 1103515245u + 12345u;
    return (int)((rnd >> 16) % (uint32_t)n);
}

static void test_random(void)
{
    int ends[4] = {0}, longest = 0;
    static spdmove m[SPD_MAX_MOVES];
    for (int game = 0; game < 400; game++) {
        rnd = (uint32_t)game * 2654435761u + 7;
        spd_new(&G, game % SPD_BOARDS);
        spdpos start = *spd_pos(&G);
        int blocks = 0;
        for (int c = 0; c < SPD_CELLS; c++) blocks += start.c[c] == SPD_BLOCK;
        while (spd_status(&G) == SPD_PLAY) {
            const spdpos *p = spd_pos(&G);
            int n = spd_legal(p, m), k = next(n);
            CHECK(n > 0 && n <= SPD_MAX_MOVES);
            if (next(3)) {                      /* clones more often than jumps: games fill up */
                for (int i = 0; i < n; i++)
                    if (spd_dist(m[i].from, m[i].to) == 1 && next(2)) { k = i; break; }
            }
            int before = spd_count(p, 0) + spd_count(p, 1), clone = spd_dist(m[k].from, m[k].to) == 1;
            CHECK(spd_play(&G, m[k]));
            p = spd_pos(&G);
            CHECK(spd_count(p, 0) + spd_count(p, 1) == before + clone);
            int b = 0;
            for (int c = 0; c < SPD_CELLS; c++) b += p->c[c] == SPD_BLOCK;
            CHECK(b == blocks);
            CHECK(G.ply <= SPD_MAX_PLY);
        }
        int s0 = spd_score(&G, 0), s1 = spd_score(&G, 1), st = spd_status(&G);
        CHECK(st == (s0 > s1 ? SPD_WIN0 : s1 > s0 ? SPD_WIN1 : SPD_DRAW));
        if (spd_filler(&G) >= 0) CHECK(s0 + s1 + blocks == SPD_CELLS);
        ends[st]++;
        if (G.ply > longest) longest = G.ply;
        while (spd_undo(&G)) {}
        CHECK(memcmp(spd_pos(&G), &start, sizeof start) == 0);
    }
    CHECK(ends[SPD_WIN0] > 0 && ends[SPD_WIN1] > 0);
    printf("random games: %d / %d / draws %d, the longest %d moves\n", ends[SPD_WIN0], ends[SPD_WIN1],
           ends[SPD_DRAW], longest);
}

/* ---- the notation's round trip: a move read from its text by the shell is taken only when reading it plays one move
 * and history() (spread.c: spd_move_text of that move) writes the same text back. The shell's two readers: script()
 * (a game's moves at its start: spd_script) and spread_show() (the bot's play: in play), copied from spread.c (SDL
 * there). Both read a cell's two characters before looking at the first: each text is read from a zeroed block, as
 * the shell's MOVE is never shorter than a character. */
static int read_show(spdgame *g, const char *move)
{
    static spdmove l[SPD_MAX_MOVES];
    int n = spd_legal(spd_pos(g), l), a = spd_cell(move), b = a < 0 || !move[1] ? -1 : spd_cell(move + 2), k = -1;
    for (int i = 0; b >= 0 && !move[4] && i < n; i++)
        if (l[i].from == a && l[i].to == b) { k = i; break; }
    if (k < 0) return 0;
    spd_play(g, (spdmove){(uint8_t)a, (uint8_t)b});   /* as spread_show(): not played once the game is over */
    return 1;
}

/* s read on g (show: by spread_show, else by script) and judged as the shell does: 1 taken; *played: the moves it
 * played, taken or not (the shell takes a refused text's moves back; the caller here) */
static int trip(spdgame *g, int show, const char *s, int *played)
{
    char in[REMOTE_MOVE_MAX + 3] = {0}, m[8] = "";
    *played = 0;
    if (strlen(s) > REMOTE_MOVE_MAX) return 0;
    memcpy(in, s, strlen(s));
    int before = g->ply, ok = show ? read_show(g, in) : spd_script(g, in);
    *played = g->ply - before;
    if (ok && *played == 1) spd_move_text(g->move[before], m, sizeof m);
    return ok && *played == 1 && !strcmp(m, s);
}

static int same(const spdpos *a, const spdpos *b)
{
    return !memcmp(a->c, b->c, sizeof a->c) && a->side == b->side && a->idle == b->idle;
}

/* g's move m by its text, read by both readers: exactly that move, taken, and taken back after */
static int trips_to(spdgame *g, spdmove m)
{
    char t[8];
    spdpos want = *spd_pos(g);
    spd_make(&want, m);
    if (spd_move_text(m, t, sizeof t) != 4) return 0;
    for (int show = 0; show < 2; show++) {
        int before = g->ply, played, ok = trip(g, show, t, &played);
        spdmove got = g->move[before];
        int good = ok && got.from == m.from && got.to == m.to && same(spd_pos(g), &want);
        while (played-- > 0) spd_undo(g);
        if (!good || g->ply != before) return 0;
    }
    return 1;
}

/* a fixed game on board b from the start, move (7 * ply + 3) mod the legal count, to its end; at every position every
 * legal move's text read back by both readers to exactly that move. The moves checked, or -1; *jumps: the jumps
 * among them */
static int round_trips(int b, int *positions, int *jumps)
{
    static spdmove m[SPD_MAX_MOVES];
    int checked = 0;
    spd_new(&G, b);
    *positions = *jumps = 0;
    while (spd_status(&G) == SPD_PLAY) {
        int n = spd_legal(spd_pos(&G), m);
        (*positions)++;
        for (int i = 0; i < n; i++, checked += 2) {
            if (!trips_to(&G, m[i])) return -1;
            *jumps += spd_dist(m[i].from, m[i].to) == 2;
        }
        if (!spd_play(&G, m[(7u * (unsigned)G.ply + 3u) % (unsigned)n])) return -1;
    }
    return checked;
}

/* a form the readers take, wholly or in part, and the round trip refuses, read by both on the game as it is: 1 when
 * it is so, script() played at least `least` moves of it, and the game is back where it was once they are taken
 * back */
static int refused(const char *s, int least)
{
    int all = 1, ply = G.ply;
    spdpos was = *spd_pos(&G);
    for (int show = 0; show < 2; show++) {
        int played;
        all &= !trip(&G, show, s, &played) && (show || played >= least);
        while (played-- > 0) spd_undo(&G);
        all &= G.ply == ply && same(spd_pos(&G), &was);
    }
    return all;
}

/* the notation: a move's two cells; none off the board, no room */
static void test_notation(void)
{
    char t[8] = "x";
    CHECK(spd_move_text((spdmove){(uint8_t)spd_cell("a1"), (uint8_t)spd_cell("b2")}, t, sizeof t) == 4 &&
          !strcmp(t, "a1b2"));
    CHECK(spd_move_text((spdmove){(uint8_t)spd_cell("g7"), (uint8_t)spd_cell("e5")}, t, 5) == 4 && !strcmp(t, "g7e5"));
    CHECK(spd_move_text((spdmove){SPD_CELLS, 0}, t, sizeof t) == 0 && !t[0]);
    CHECK(spd_move_text((spdmove){0, SPD_CELLS}, t, sizeof t) == 0 && !t[0]);
    t[0] = 'x';
    CHECK(spd_move_text((spdmove){0, 8}, t, 4) == 0 && !t[0] && spd_move_text((spdmove){0, 8}, NULL, 8) == 0);

    /* the round trip over every legal move of every position of a fixed game, on each board */
    for (int b = 0; b < SPD_BOARDS; b++) {
        int positions, jumps, moves = round_trips(b, &positions, &jumps);
        printf("spread round trip, board %d: %d positions, %d moves read back, %d jumps among them, ended %d at "
               "ply %d\n", b, positions, moves, jumps, spd_status(&G), G.ply);
        CHECK(moves > 0 && positions > 20 && jumps > 0);
    }

    /* the sent forms, taken by both readers: a clone, a jump; a clone written from either of two pieces of the mover
     * is two moves, each read back as itself */
    int played;
    spd_new(&G, 0);
    CHECK(trip(&G, 0, "a1b2", &played) && trip(&G, 1, "g1e3", &played) && G.ply == 2);
    CHECK(trip(&G, 1, "b2c3", &played) && G.move[2].from == spd_cell("b2") && spd_undo(&G));
    CHECK(trip(&G, 0, "a1c3", &played) && G.move[2].from == spd_cell("a1") && at("a1") == SPD_EMPTY && spd_undo(&G));

    /* the readers' lenient forms: script() reads two moves with or without a space between, leaves spaces around a
     * move, and plays a move before failing on what follows it; spread_show() takes four characters only. None
     * round-trips. A move written with a dash or an x ("a1-b2", "a1xb2") is read by neither. */
    spd_new(&G, 0);
    CHECK(refused("a1b2 ", 1) && refused(" a1b2", 1) && refused("a1b2 g1f2", 2) && refused("a1b2g1f2", 2));
    CHECK(refused("a1b2x", 1) && refused("a1b2c", 1) && refused("a1b2 a1b2", 1) && refused("a1b2-", 1));
    CHECK(refused("a1-b2", 0) && refused("a1xb2", 0) && refused("A1B2", 0) && refused("a0b1", 0));
    CHECK(refused("h1g1", 0) && refused("a1a4", 0) && refused("a1", 0) && refused("a1b", 0) && refused("", 0));
    CHECK(refused("g1f2", 0) && refused("a1a1", 0) && refused("b2c3", 0) && refused("a1g7", 0));
    setup("a1", "g7", "", 0);                   /* the idle count reached: the game over, nothing played */
    G.pos[0].idle = SPD_IDLE;
    CHECK(spd_status(&G) != SPD_PLAY && refused("a1b2", 0) && refused("a1c3", 0) && G.ply == 0);
}

/* a move from another device, at the last of the remote seat's line slots (remote.h), filled as remote_parse_in()
 * fills one: fifteen legal moves and a lone cell (62 characters: script() looks one byte past the terminator for a
 * second cell), or a cell and a letter (63). Read clean, refused, nothing of it kept. */
static remote_line slots[REMOTE_LINES_MAX];

static void test_remote_room(void)
{
    static const char *const text[2] = {
        "a1b1a7b7a1a2a7a6a1b2a7b6b1c1b7c7b2c2b6c6c1d1c7d7c2d2c6d6d1e1a1",
        "a1b1a7b7a1a2a7a6a1b2a7b6b1c1b7c7b2c2b6c6c1d1c7d7c2d2c6d6d1e1a1b",
    };
    remote_line *l = &slots[REMOTE_LINES_MAX - 1];
    CHECK(sizeof l->move >= REMOTE_MOVE_MAX + 3);
    for (int i = 0; i < 2; i++) {
        CHECK(strlen(text[i]) == (size_t)REMOTE_MOVE_MAX - 1 + (size_t)i);
        memset(l->move, 0, sizeof l->move);
        memcpy(l->move, text[i], strlen(text[i]));
        spd_new(&G, 0);
        CHECK(!spd_script(&G, l->move) && G.ply == 15);   /* the fifteen played, then refused at the end */
        while (spd_undo(&G)) {}
        CHECK(!read_show(&G, l->move) && G.ply == 0);
        CHECK(refused(text[i], 15) && G.ply == 0);
    }
}

int main(void)
{
    test_start();
    test_moves();
    test_end();
    test_random();
    test_notation();
    test_remote_room();
    printf("spread: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
