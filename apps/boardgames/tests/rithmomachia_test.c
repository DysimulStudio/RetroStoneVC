/*
 * Rithmomachia: the rules' test (the layout and its numbers, the moves by shape, the four captures, the harmonies, the
 * victories, the draw, undo; whole random games from a seed). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/rithmomachia.h"
#include "remote.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static rhmgame G;

static int sq(const char *s) { return rhm_square(s, NULL); }

/* a position: "id@c4 id@d5" pieces by their id (rhm_piece), the side to move, the variant */
static void setup(const char *list, int side, int variant)
{
    rhm_new(&G, variant);
    rhmpos *p = &G.pos[0];
    memset(p, 0, sizeof *p);
    for (const char *t = list; *t;) {
        if (*t == ' ') { t++; continue; }
        int id = 0, len;
        while (*t >= '0' && *t <= '9') id = id * 10 + *t++ - '0';
        if (*t++ != '@') { printf("bad setup\n"); failed++; return; }
        int s = rhm_square(t, &len);
        if (s < 0) { printf("bad square %s\n", t); failed++; return; }
        p->sq[s] = (uint8_t)(id + 1);
        t += len;
    }
    p->side = (uint8_t)side;
}

static int can(const char *a, const char *b)
{
    rhmmove m[RHM_MAX_MOVES];
    int n = rhm_legal(rhm_pos(&G), m);
    for (int i = 0; i < n; i++)
        if (m[i].from == sq(a) && m[i].to == sq(b)) return 1;
    return 0;
}

static int id_at(const char *s) { return rhm_pos(&G)->sq[sq(s)] - 1; }

/* the numbers: Boethius's families from the bases 2 4 6 8 and 3 5 7 9 */
static void test_layout(void)
{
    for (int side = 0; side < 2; side++) {
        const rhmpiece *k = &rhm_piece[24 * side];
        int shapes[5] = {0};
        for (int i = 0; i < 24; i++) {
            CHECK(k[i].owner == side);
            shapes[k[i].shape]++;
        }
        CHECK(shapes[RHM_ROUND] == 8 && shapes[RHM_TRIANGLE] == 8 && shapes[RHM_SQUARE] == 7 &&
              shapes[RHM_PYRAMID] == 1);
        for (int b = 0; b < 4; b++) {
            int a = side ? 3 + 2 * b : 2 + 2 * b;
            CHECK(k[b].value == a && k[4 + b].value == a * a);
            CHECK(k[8 + 2 * b].value == a + a * a && k[9 + 2 * b].value == (a + 1) * (a + 1));
        }
        int layers = 0;
        for (int i = 0; i < 6; i++) layers += rhm_layers[side][i];
        CHECK(k[23].shape == RHM_PYRAMID && k[23].value == layers && layers == (side ? 190 : 91));
    }
    /* the squares: the two triangles' sum, then (2a + 1) squared */
    static const int sq1[2][4] = {{15, 45, 91, 153}, {28, 66, 120, 190}}, sq2[2][4] = {{25, 81, 169, 289},
                                                                                       {49, 121, 225, 361}};
    for (int side = 0; side < 2; side++)
        for (int b = 0; b < 4; b++) {
            int a = side ? 3 + 2 * b : 2 + 2 * b;
            CHECK(sq1[side][b] == a + a * a + (a + 1) * (a + 1) && sq2[side][b] == (2 * a + 1) * (2 * a + 1));
            int found1 = 0, found2 = 0;
            for (int i = 16; i < 24; i++) {
                found1 |= rhm_piece[24 * side + i].value == sq1[side][b];
                found2 |= rhm_piece[24 * side + i].value == sq2[side][b];
            }
            CHECK(found1 && found2);
        }
    rhm_new(&G, 0);
    const rhmpos *p = rhm_pos(&G);
    int n[2] = {0}, threats = 0;
    for (int s = 0; s < RHM_N; s++)
        if (p->sq[s]) {
            int o = rhm_piece[p->sq[s] - 1].owner;
            n[o]++;
            CHECK(o == 0 ? s / RHM_W < 4 : s / RHM_W >= 12);
            threats += rhm_threat(p, !o, s, NULL) != 0;
        }
    CHECK(n[0] == 24 && n[1] == 24 && threats == 0);
    CHECK(id_at("h1") == 17 && id_at("a1") == 22 && id_at("b2") == 23);   /* 25, 289, the pyramid 91 */
    CHECK(id_at("h16") == 46 && id_at("h15") == 47 && id_at("c13") == 24);   /* 361, the pyramid 190, 3 */
    rhmmove m[RHM_MAX_MOVES];
    CHECK(rhm_legal(p, m) > 0 && rhm_status(&G) == RHM_PLAY && p->side == 0);
}

static void test_moves(void)
{
    setup("0@d4 8@d6 16@a1 23@e10 24@h16", 0, 0);   /* round 2, triangle 6, square 15, the pyramid */
    CHECK(can("d4", "c5") && can("d4", "e3") && !can("d4", "d5") && !can("d4", "b6"));
    CHECK(can("d6", "d8") && can("d6", "f6") && !can("d6", "d7") && !can("d6", "e7") && !can("d6", "d9"));
    CHECK(can("a1", "a4") && can("a1", "d1") && !can("a1", "a3") && !can("a1", "b2"));
    CHECK(can("e10", "d11") && can("e10", "e12") && can("e10", "e13") && can("e10", "b10") && !can("e10", "e11"));
    setup("16@a1 0@a2 8@d6 1@d5", 0, 0);        /* never over a piece */
    CHECK(!can("a1", "a4") && can("a1", "d1"));
    CHECK(!can("d6", "d4") && can("d6", "d8"));
    CHECK(rhm_script(&G, "a1d1") && id_at("d1") == 16 && rhm_pos(&G)->side == 1);
    CHECK(!rhm_script(&G, "d1d4"));             /* not the mover's */
}

static void test_captures(void)
{
    int att[2];
    /* meeting: the round 16 could step onto the triangle 16 */
    setup("5@d5 33@e6 24@h16", 0, 0);
    CHECK(rhm_threat(rhm_pos(&G), 0, sq("e6"), att) == RHM_MEETING && att[0] == sq("d5"));
    CHECK(rhm_threat(rhm_pos(&G), 1, sq("d5"), NULL) == 0);   /* the triangle cannot step diagonally */
    /* assault: the square 15 with two empty squares to the triangle 30 */
    setup("16@a1 34@a4 24@h16", 0, 0);
    CHECK(rhm_threat(rhm_pos(&G), 0, sq("a4"), att) == RHM_ASSAULT && att[0] == sq("a1"));
    setup("16@a1 34@a5 24@h16", 0, 0);
    CHECK(rhm_threat(rhm_pos(&G), 0, sq("a5"), NULL) == 0);   /* three between: 45 */
    setup("1@a1 32@e5 24@h16", 0, 0);           /* the round 4 along its diagonal, three between: 12 */
    CHECK(rhm_threat(rhm_pos(&G), 0, sq("e5"), NULL) == RHM_ASSAULT);
    setup("1@a1 32@a5 24@h16", 0, 0);           /* not along a column: a round's lines are its diagonals */
    CHECK(rhm_threat(rhm_pos(&G), 0, sq("a5"), NULL) == 0);
    setup("1@a1 0@c3 32@e5 24@h16", 0, 0);      /* a piece between */
    CHECK(rhm_threat(rhm_pos(&G), 0, sq("e5"), NULL) == 0);
    /* ambush: the round 16 and the triangle 9, both able to move onto the round 25 */
    setup("5@c4 9@d3 29@d5 24@h16", 0, 0);
    CHECK(rhm_threat(rhm_pos(&G), 0, sq("d5"), att) == RHM_AMBUSH);
    CHECK((att[0] == sq("c4") && att[1] == sq("d3")) || (att[0] == sq("d3") && att[1] == sq("c4")));
    setup("5@c4 9@d2 29@d5 24@h16", 0, 0);      /* the triangle cannot reach it */
    CHECK(rhm_threat(rhm_pos(&G), 0, sq("d5"), NULL) == 0);
    /* siege: four sides, the edge closing one */
    setup("26@d8 0@d7 1@d9 2@c8 3@e8 24@h16", 0, 0);
    CHECK(rhm_threat(rhm_pos(&G), 0, sq("d8"), NULL) == RHM_SIEGE);
    setup("26@d8 0@d7 1@d9 2@c8 24@h16", 0, 0);
    CHECK(rhm_threat(rhm_pos(&G), 0, sq("d8"), NULL) == 0);
    setup("26@a8 0@a7 1@a9 2@b8 24@h16", 0, 0);
    CHECK(rhm_threat(rhm_pos(&G), 0, sq("a8"), NULL) == RHM_SIEGE);
    /* the pyramid: one piece of its whole number: 25 + 66 = 91 */
    setup("23@d5 29@c6 42@d8 6@h1", 0, 0);
    CHECK(rhm_threat(rhm_pos(&G), 1, sq("d5"), NULL) == RHM_AMBUSH);
    setup("23@d5 31@c6 47@e6 6@h1", 0, 0);      /* 81 + 190: no */
    CHECK(rhm_threat(rhm_pos(&G), 1, sq("d5"), NULL) == 0);
    /* one move, two captures at once: the round 36 meets the triangle 36 and closes the siege of h8 */
    setup("6@f7 35@f9 26@h8 0@h7 1@h9 24@a16", 0, 0);
    CHECK(rhm_threat(rhm_pos(&G), 0, sq("f9"), NULL) == 0 && rhm_threat(rhm_pos(&G), 0, sq("h8"), NULL) == 0);
    CHECK(rhm_script(&G, "f7g8"));
    const rhmpos *p = rhm_pos(&G);
    CHECK(p->sq[sq("f9")] == 0 && p->sq[sq("h8")] == 0 && p->taken[0] == 2 && p->sq[sq("g8")] == 6 + 1);
}

static void test_capture_move(void)
{
    /* the white round 16 steps next to the black triangle 16: meeting; and a siege closed by the same move */
    setup("5@c4 33@e6 26@h8 0@h7 1@h9 24@a16", 0, 0);
    CHECK(rhm_script(&G, "c4d5"));
    const rhmpos *p = rhm_pos(&G);
    CHECK(p->sq[sq("e6")] == 0 && p->sq[sq("h8")] == 26 + 1);   /* h8 still has g8 open */
    CHECK(p->taken[0] == 1 && p->quiet == 0 && p->sq[sq("d5")] == 5 + 1);
    setup("5@c4 33@e6 26@h8 0@h7 1@h9 2@f7 24@a16", 0, 0);
    CHECK(rhm_script(&G, "f7g8"));              /* closes the siege of h8; d5 stays empty: no meeting yet */
    p = rhm_pos(&G);
    CHECK(p->sq[sq("h8")] == 0 && p->sq[sq("e6")] == 33 + 1 && p->taken[0] == 1);
    CHECK(rhm_undo(&G) && rhm_pos(&G)->sq[sq("h8")] == 26 + 1);
}

static void test_harmony(void)
{
    CHECK(rhm_harmonic(4, 6, 8) && rhm_harmonic(8, 6, 4) && rhm_harmonic(4, 16, 64) && rhm_harmonic(3, 4, 6));
    CHECK(rhm_harmonic(2, 4, 6) && !rhm_harmonic(6, 4, 8) && !rhm_harmonic(4, 4, 4) && !rhm_harmonic(2, 5, 9));
    CHECK(rhm_harmonic(6, 8, 12) && rhm_harmonic(16, 36, 81) && !rhm_harmonic(16, 36, 80));
    uint8_t h[3];
    setup("1@c10 2@d10 3@e10 24@h1", 0, RHM_PROPER);   /* 4 6 8 in a row, in the odds' half */
    CHECK(rhm_find_harmony(rhm_pos(&G), 0, h) && h[1] == sq("d10"));
    setup("1@c10 2@d10 3@f10 24@h1", 0, RHM_PROPER);   /* not equally spaced */
    CHECK(!rhm_find_harmony(rhm_pos(&G), 0, h));
    setup("1@c10 2@e10 3@g10 24@h1", 0, RHM_PROPER);   /* spaced by two: fine */
    CHECK(rhm_find_harmony(rhm_pos(&G), 0, h));
    setup("1@c8 2@d8 3@e8 24@h1", 0, RHM_PROPER);      /* rank 8: their own half */
    CHECK(!rhm_find_harmony(rhm_pos(&G), 0, h));
    setup("1@c9 5@d10 7@e11 24@h1", 0, RHM_PROPER);    /* 4 16 64 on a diagonal */
    CHECK(rhm_find_harmony(rhm_pos(&G), 0, h));
    setup("2@c10 1@d10 3@e10 24@h1", 0, RHM_PROPER);   /* 6 4 8: not in order */
    CHECK(!rhm_find_harmony(rhm_pos(&G), 0, h));
    /* the move that makes it wins; in the common victory it is nothing */
    setup("1@c10 2@d10 3@f9 24@h1", 0, RHM_PROPER);
    CHECK(rhm_script(&G, "f9e10") && rhm_status(&G) == RHM_WIN0 && rhm_pos(&G)->proper);
    setup("1@c10 2@d10 3@f9 24@h1", 0, RHM_COMMON8);
    CHECK(rhm_script(&G, "f9e10") && rhm_status(&G) == RHM_PLAY);
    setup("24@c5 25@d5 26@f4 0@h16", 1, RHM_PROPER);   /* the odds: 3 5 7 in the evens' half */
    CHECK(rhm_script(&G, "f4e5") && rhm_status(&G) == RHM_WIN1);
}

static void test_end(void)
{
    setup("5@c4 33@e6 24@a16", 0, RHM_COMMON8);
    G.pos[0].taken[0] = 7;
    CHECK(rhm_script(&G, "c4d5") && rhm_status(&G) == RHM_WIN0);
    setup("5@c4 33@e6 24@a16", 0, RHM_COMMON12);
    G.pos[0].taken[0] = 7;
    CHECK(rhm_script(&G, "c4d5") && rhm_status(&G) == RHM_PLAY);
    setup("24@a16 1@b15 0@h1", 1, 0);           /* the odds' round cannot move: they lose */
    CHECK(rhm_status(&G) == RHM_WIN0);
    setup("0@a1 24@h16", 0, 0);
    const char *walk[4] = {"a1b2", "h16g15", "b2a1", "g15h16"};
    int i = 0;
    while (rhm_status(&G) == RHM_PLAY && i < 300) CHECK(rhm_script(&G, walk[i++ % 4]));
    CHECK(i == RHM_QUIET && rhm_status(&G) == RHM_DRAW);
}

static uint32_t rnd;
static int next(int n)
{
    rnd = rnd * 1103515245u + 12345u;
    return (int)((rnd >> 16) % (uint32_t)n);
}

static void test_random(void)
{
    int ends[RHM_VARIANTS][4] = {{0}}, plies = 0, games = 0;
    for (int v = 0; v < RHM_VARIANTS; v++)
        for (int game = 0; game < 60; game++) {
            rnd = (uint32_t)(game * 977 + v * 131 + 5);
            rhm_new(&G, v);
            rhmpos start = *rhm_pos(&G);
            while (rhm_status(&G) == RHM_PLAY) {
                const rhmpos *p = rhm_pos(&G);
                rhmmove m[RHM_MAX_MOVES];
                int n = rhm_legal(p, m), k = next(n), side = p->side;
                CHECK(n > 0);
                /* forwards more often than not, and a capture when one is there: games that end */
                for (int tries = 0; tries < 3; tries++) {
                    int j = next(n), dy = m[j].to / RHM_W - m[j].from / RHM_W;
                    if (side ? dy < 0 : dy > 0) { k = j; break; }
                }
                for (int i = 0; i < n; i++) {
                    rhmpos q = *p;
                    rhm_make(&q, m[i], v);
                    if (q.taken[side] > p->taken[side] && next(3)) { k = i; break; }
                }
                int pieces = 0, before = p->taken[side];
                CHECK(rhm_play(&G, m[k]));
                p = rhm_pos(&G);
                for (int s = 0; s < RHM_N; s++) pieces += p->sq[s] != 0;
                CHECK(pieces == 48 - p->taken[0] - p->taken[1]);
                CHECK(p->taken[side] >= before && p->taken[!side] == rhm_pos(&G)[-1].taken[!side]);
            }
            ends[v][rhm_status(&G)]++;
            plies += G.ply;
            games++;
            while (rhm_undo(&G)) {}
            CHECK(memcmp(rhm_pos(&G), &start, sizeof start) == 0);
        }
    for (int v = 0; v < RHM_VARIANTS; v++)
        printf("variant %d: evens %d, odds %d, draws %d\n", v, ends[v][RHM_WIN0], ends[v][RHM_WIN1],
               ends[v][RHM_DRAW]);
    printf("%d moves a game on average\n", plies / games);
    CHECK(ends[0][RHM_WIN0] + ends[0][RHM_WIN1] > 0);
}

/* ---- the notation's round trip: a move read from its text by the shell is taken only when reading it plays one move
 * and history() (rithmomachia.c: rhm_move_text of that move) writes the same text back. The shell's two readers:
 * script() (a game's moves at its start: rhm_script) and rithmomachia_show() (the bot's play: in play), copied from
 * rithmomachia.c (SDL there). Both read a square's second character before looking at the first: each text is read
 * from a zeroed block, as the shell's MOVE is never shorter than a character. */
static int read_show(rhmgame *g, const char *move)
{
    static rhmmove l[RHM_MAX_MOVES];
    int la, lb = 0, a = rhm_square(move, &la), b = a < 0 ? -1 : rhm_square(move + la, &lb), k = -1;
    int n = rhm_legal(rhm_pos(g), l);
    for (int i = 0; b >= 0 && !move[la + lb] && i < n; i++)
        if (l[i].from == a && l[i].to == b) { k = i; break; }
    if (k < 0) return 0;
    rhm_play(g, (rhmmove){(uint8_t)a, (uint8_t)b});   /* as rithmomachia_show(): not played once the game is over */
    return 1;
}

/* s read on g (show: by rithmomachia_show, else by script) and judged as the shell does: 1 taken; *played: the moves
 * it played, taken or not (the shell takes a refused text's moves back; the caller here) */
static int trip(rhmgame *g, int show, const char *s, int *played)
{
    char in[REMOTE_MOVE_MAX + 3] = {0}, m[8] = "";
    *played = 0;
    if (strlen(s) > REMOTE_MOVE_MAX) return 0;
    memcpy(in, s, strlen(s));
    int before = g->ply, ok = show ? read_show(g, in) : rhm_script(g, in);
    *played = g->ply - before;
    if (ok && *played == 1) rhm_move_text(g->move[before], m, sizeof m);
    return ok && *played == 1 && !strcmp(m, s);
}

static int same(const rhmpos *a, const rhmpos *b) { return !memcmp(a, b, sizeof *a); }

/* g's move m by its text, read by both readers: exactly that move, taken, and taken back after */
static int trips_to(rhmgame *g, rhmmove m, const rhmpos *want)
{
    char t[8];
    int len = rhm_move_text(m, t, sizeof t);
    if (len < 4 || len > 6) return 0;
    for (int show = 0; show < 2; show++) {
        int before = g->ply, played, ok = trip(g, show, t, &played);
        rhmmove got = g->move[before];
        int good = ok && got.from == m.from && got.to == m.to && same(rhm_pos(g), want);
        while (played-- > 0) rhm_undo(g);
        if (!good || g->ply != before) return 0;
    }
    return 1;
}

/* a fixed game of variant v from the start, to its end or `plies`: a capture when there is one, else the first move
 * forwards from (7 * ply + 3) mod the legal count on, else that one; at every position every legal move's text read
 * back by both readers to exactly that move. The moves checked, or -1; *takes: the captures among them, *tens: the
 * moves with a rank of two digits */
static int round_trips(int v, int plies, int *positions, int *takes, int *tens)
{
    static rhmmove m[RHM_MAX_MOVES];
    int checked = 0;
    rhm_new(&G, v);
    *positions = *takes = *tens = 0;
    while (G.ply < plies && rhm_status(&G) == RHM_PLAY) {
        const rhmpos p = *rhm_pos(&G);
        int n = rhm_legal(&p, m), first = (int)((7u * (unsigned)G.ply + 3u) % (unsigned)n), k = -1;
        (*positions)++;
        for (int i = 0; i < n; i++, checked += 2) {
            rhmpos want = p;
            rhm_make(&want, m[i], v);
            if (!trips_to(&G, m[i], &want)) return -1;
            if (want.taken[p.side] > p.taken[p.side]) {
                (*takes)++;
                if (k < 0) k = i;
            }
            *tens += m[i].from >= 9 * RHM_W || m[i].to >= 9 * RHM_W;
        }
        for (int j = 0; k < 0 && j < n; j++) {
            int i = (first + j) % n, dy = m[i].to / RHM_W - m[i].from / RHM_W;
            if (p.side ? dy < 0 : dy > 0) k = i;
        }
        if (!rhm_play(&G, m[k < 0 ? first : k])) return -1;
    }
    return checked;
}

/* a form the readers take, wholly or in part, and the round trip refuses, read by both on the game as it is: 1 when
 * it is so, script() played at least `least` moves of it, and the game is back where it was once they are taken
 * back */
static int refused(const char *s, int least)
{
    int all = 1, ply = G.ply;
    rhmpos was = *rhm_pos(&G);
    for (int show = 0; show < 2; show++) {
        int played;
        all &= !trip(&G, show, s, &played) && (show || played >= least);
        while (played-- > 0) rhm_undo(&G);
        all &= G.ply == ply && same(rhm_pos(&G), &was);
    }
    return all;
}

/* the notation: a move's two squares, a rank in one or two digits; none off the board, no room */
static void test_notation(void)
{
    char t[8] = "x";
    CHECK(rhm_move_text((rhmmove){(uint8_t)sq("c4"), (uint8_t)sq("d5")}, t, sizeof t) == 4 && !strcmp(t, "c4d5"));
    CHECK(rhm_move_text((rhmmove){(uint8_t)sq("b13"), (uint8_t)sq("b11")}, t, 7) == 6 && !strcmp(t, "b13b11"));
    CHECK(rhm_move_text((rhmmove){(uint8_t)sq("h9"), (uint8_t)sq("h10")}, t, 7) == 5 && !strcmp(t, "h9h10"));
    CHECK(rhm_move_text((rhmmove){(uint8_t)sq("a16"), (uint8_t)sq("a1")}, t, 7) == 5 && !strcmp(t, "a16a1"));
    CHECK(rhm_move_text((rhmmove){RHM_N, 0}, t, sizeof t) == 0 && !t[0]);
    CHECK(rhm_move_text((rhmmove){0, RHM_N}, t, sizeof t) == 0 && !t[0]);
    t[0] = 'x';
    CHECK(rhm_move_text((rhmmove){0, 9}, t, 6) == 0 && !t[0] && rhm_move_text((rhmmove){0, 9}, NULL, 8) == 0);

    /* the round trip over every legal move of every position of a fixed game, in each variant */
    for (int v = 0; v < RHM_VARIANTS; v++) {
        int positions, takes, tens, moves = round_trips(v, 400, &positions, &takes, &tens);
        printf("rithmomachia round trip, variant %d: %d positions, %d moves read back, %d captures and %d with a "
               "rank of two digits among them, ended %d at ply %d\n", v, positions, moves, takes, tens,
               rhm_status(&G), G.ply);
        CHECK(moves > 0 && positions > 20 && takes > 0 && tens > 0);
    }

    /* the sent forms, taken by both readers */
    int played;
    rhm_new(&G, 0);
    CHECK(trip(&G, 0, "c4d5", &played) && trip(&G, 1, "c13d12", &played) && G.ply == 2);

    /* the readers' lenient forms: both take a rank written with a leading zero ("c04d5", "c4d05"); script() reads two
     * moves with or without a space between, leaves spaces around a move, and plays a move before failing on what
     * follows it. None round-trips. A move written with a dash or an x is read by neither. */
    rhm_new(&G, 0);
    CHECK(refused("c04d5", 0) && refused("c4d05", 0) && refused("c04d05", 0));
    CHECK(refused("c4d5 ", 1) && refused(" c4d5", 1) && refused("c4d5 c13d12", 2) && refused("c4d5c13d12", 2));
    CHECK(refused("c4d5x", 1) && refused("c4d5 c4d5", 1) && refused("c4d5-", 1));
    CHECK(refused("c4-d5", 0) && refused("c4xd5", 0) && refused("C4D5", 0) && refused("c004d5", 0));
    CHECK(refused("c0d5", 0) && refused("c17c15", 0) && refused("i4h5", 0) && refused("c4d4", 0) && refused("c4", 0));
    CHECK(refused("c4d", 0) && refused("", 0) && refused("c13d12", 0) && refused("c4d6", 0));
    setup("0@a1 24@h16", 0, 0);                 /* the game over (a draw): nothing played */
    G.pos[0].quiet = RHM_QUIET;
    CHECK(rhm_status(&G) == RHM_DRAW && refused("a1b2", 0) && G.ply == 0);
}

/* a move from another device, at the last of the remote seat's line slots (remote.h), filled as remote_parse_in()
 * fills one: 63 characters, twelve legal moves and a lone square, so script() looks for a second square past the
 * terminator. Read clean, refused, nothing of it kept. */
static remote_line slots[REMOTE_LINES_MAX];

static void test_remote_room(void)
{
    static const char text[] = "c4d5c13d12f4e5f13e12d5c6d12c11e5f6e12f11c6d7c11d10f6e7d10e11h16";
    remote_line *l = &slots[REMOTE_LINES_MAX - 1];
    CHECK(strlen(text) == REMOTE_MOVE_MAX && sizeof l->move >= REMOTE_MOVE_MAX + 3);
    memset(l->move, 0, sizeof l->move);
    memcpy(l->move, text, strlen(text));
    rhm_new(&G, 0);
    CHECK(!rhm_script(&G, l->move) && G.ply == 12);   /* the twelve played, then refused at the lone square */
    while (rhm_undo(&G)) {}
    CHECK(!read_show(&G, l->move) && G.ply == 0);
    CHECK(refused(text, 12) && G.ply == 0);
}

int main(void)
{
    test_layout();
    test_moves();
    test_captures();
    test_capture_move();
    test_harmony();
    test_end();
    test_random();
    test_notation();
    test_remote_room();
    printf("rithmomachia: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
