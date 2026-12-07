/*
 * Janggi's rules test (src/games/janggi_rules.c, no SDL): each piece's moves (the palaces' diagonals for the general,
 * the guards, the chariot, the cannon and the soldiers; the horse's leg and the elephant's two blocking points; the
 * cannon's screen, never a cannon), the generals facing, check and its answers, the pass (never in check), mate, the
 * position with no move but a pass, the repetition draw (four passes too), undo.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/janggi.h"

static int fails, checks;
static jpos P;
static jmove M[JN_MAX_MOVES];
static int N;

#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

/* a position (player `side` to move) and its legal moves in M[0..N) */
static void pos(int side, const char *pieces0, const char *pieces1)
{
    if (!jn_setup(&P, side, pieces0, pieces1)) printf("bad setup %s / %s\n", pieces0, pieces1);
    N = jn_legal(&P, M);
}

static int has(const char *move) { return jn_parse(M, N, move) >= 0; }

/* the moves of the piece on `from`, written in s: exactly these ("b0a2 b0c2") */
static int only(const char *from, const char *moves)
{
    int f = jn_point(from), count = 0, want = 0;
    for (int i = 0; i < N; i++) count += M[i].from == f;
    for (const char *s = moves; *s;) {
        if (*s == ' ') { s++; continue; }
        if (!has(s)) return 0;
        want++;
        s += 4;
    }
    return count == want;
}

static jgame G;

/* plays the moves ("pass" a pass) on a fresh game; 0: one of them is not legal */
static int game(const char *moves)
{
    jn_new(&G);
    for (const char *s = moves; *s;) {
        if (*s == ' ') { s++; continue; }
        if (!strncmp(s, "pass", 4)) {
            if (!jn_can_pass(jn_pos(&G))) return 0;
            jn_play(&G, (jmove){JN_PASS, JN_PASS, 0});
            s += 4;
            continue;
        }
        jmove m[JN_MAX_MOVES];
        int k = jn_parse(m, jn_legal(jn_pos(&G), m), s);
        if (k < 0) return 0;
        jn_play(&G, m[k]);
        s += 4;
    }
    return 1;
}

/* ---- the notation's round trip: a move read from its text by the shell is taken only when reading it plays one move
 * and history() (janggi.c: jn_move_text of that move) writes the same text back. The shell's two readers, copied
 * from janggi.c (SDL there): script() (a game's moves at its start) and janggi_show() (the bot's play: in play); the
 * pass: can_pass(), the game on and its player not in check. */
static const jmove PASS = {JN_PASS, JN_PASS, 0};

static int can_pass(const jgame *g) { return jn_status(g) == JN_PLAY && jn_can_pass(jn_pos(g)); }

static int read_script(jgame *g, const char *s)
{
    while (*s) {
        if (*s == ' ') { s++; continue; }
        if (!strncmp(s, "pass", 4)) {
            if (!can_pass(g)) return 0;
            jn_play(g, PASS);
            s += 4;
            continue;
        }
        jmove m[JN_MAX_MOVES];
        int k = jn_parse(m, jn_legal(jn_pos(g), m), s);
        if (k < 0) return 0;
        jn_play(g, m[k]);
        s += 4;
    }
    return 1;
}

static int read_show(jgame *g, const char *move)
{
    if (!move || jn_status(g) != JN_PLAY) return 0;
    if (!strcmp(move, "pass")) {
        if (!can_pass(g)) return 0;
        jn_play(g, PASS);
        return 1;
    }
    jmove m[JN_MAX_MOVES];
    int k = strlen(move) == 4 ? jn_parse(m, jn_legal(jn_pos(g), m), move) : -1;
    if (k < 0) return 0;
    jn_play(g, m[k]);
    return 1;
}

/* s read on g (show: by janggi_show, else by script) and judged as the shell does: 1 taken; *played: the moves it
 * played, taken or not (the shell takes a refused text's moves back; the caller here) */
static int trip(jgame *g, int show, const char *s, int *played)
{
    int before = g->ply, ok = show ? read_show(g, s) : read_script(g, s);
    char m[8] = "";
    *played = g->ply - before;
    if (ok && *played == 1) jn_move_text(g->move[before], m, sizeof m);
    return ok && *played == 1 && !strcmp(m, s);
}

static int same(const jpos *a, const jpos *b)
{
    return !memcmp(a->sq, b->sq, sizeof a->sq) && a->side == b->side && a->quiet == b->quiet;
}

/* g's move m (or the pass) by its text, read by both readers: exactly that move, taken, and taken back after */
static int trips_to(jgame *g, jmove m)
{
    char t[8];
    jpos want = *jn_pos(g);
    jn_make(&want, m);
    if (jn_move_text(m, t, sizeof t) != 4) return 0;
    for (int show = 0; show < 2; show++) {
        int before = g->ply, played, ok = trip(g, show, t, &played);
        jmove got = g->move[before];
        int good = ok && got.from == m.from && got.to == m.to && got.cap == m.cap && same(jn_pos(g), &want);
        while (played-- > 0) jn_undo(g);
        if (!good || g->ply != before) return 0;
    }
    return 1;
}

/* a fixed game from the start, move (7 * ply + 3) mod the legal count and the pass (the last one, when it may be
 * played), to its end or `plies`; at every position every legal move's text and the pass's (when it may be played)
 * read back by both readers to exactly that move, and the pass refused in check. The moves checked, or -1 */
static int round_trips(int plies, int *positions, int *passes)
{
    int checked = 0;
    jn_new(&G);
    *positions = *passes = 0;
    while (G.ply < plies && jn_status(&G) == JN_PLAY) {
        jmove m[JN_MAX_MOVES];
        int n = jn_legal(jn_pos(&G), m), pass = jn_can_pass(jn_pos(&G)), played;
        (*positions)++;
        for (int i = 0; i < n; i++, checked += 2)
            if (!trips_to(&G, m[i])) return -1;
        if (pass && !trips_to(&G, PASS)) return -1;
        if (!pass && (trip(&G, 0, "pass", &played) || played || trip(&G, 1, "pass", &played) || played)) return -1;
        checked += 2 * pass;
        int k = (int)((7u * (unsigned)G.ply + 3u) % (unsigned)(n + pass));
        *passes += k == n;
        jn_play(&G, k == n ? PASS : m[k]);
    }
    return checked;
}

/* a form the readers take, wholly or in part, and the round trip refuses, read from the start by both: 1 when it is
 * so, script() played at least `least` moves of it, and the game is back at the start once they are taken back */
static int refused(const char *s, int least)
{
    jpos start;
    int all = 1;
    jn_start(&start);
    for (int show = 0; show < 2; show++) {
        int played;
        jn_new(&G);
        all &= !trip(&G, show, s, &played) && (show || played >= least);
        while (played-- > 0) jn_undo(&G);
        all &= G.ply == 0 && same(jn_pos(&G), &start);
    }
    return all;
}

int main(void)
{
    /* the start: the generals in their palaces' middles, Cho's 31 first moves (the cannons have no screen yet) */
    jn_start(&P);
    N = jn_legal(&P, M);
    CHECK(jn_general(&P, 0) == jn_point("e1") && jn_general(&P, 1) == jn_point("e8"));
    CHECK(P.sq[jn_point("b0")] == JN_PC(0, JN_HORSE) && P.sq[jn_point("c9")] == JN_PC(1, JN_ELEPHANT));
    CHECK(N == 31 && jn_can_pass(&P));
    CHECK(only("b2", "") && only("c0", "") && only("e1", "e1d1 e1f1 e1e0 e1e2 e1d2 e1f2"));

    /* the general and the guards: one point along the palace's lines, its diagonals only through the middle */
    pos(0, "Kd0 Ae1", "Kf9");
    CHECK(only("d0", "d0d1 d0e0") && only("e1", "e1d1 e1f1 e1e0 e1e2 e1d2 e1f2 e1f0"));
    pos(0, "Kf0 Ad1", "Kd9");
    CHECK(only("d1", "d1d0 d1d2 d1e1"));        /* no diagonal from the side of the palace */

    /* the horse: one point straight, then one diagonally outward; blocked by a piece on its leg */
    pos(0, "Ke1 He4 Pe5", "Kf8");
    CHECK(only("e4", "e4g5 e4g3 e4c5 e4c3 e4d2 e4f2"));

    /* the elephant: one point straight, then two diagonally; blocked on either point it passes */
    pos(0, "Ke1 Ee4", "Kf8");
    CHECK(only("e4", "e4h6 e4h2 e4b6 e4b2 e4g7 e4c7 e4g1 e4c1"));
    pos(0, "Ke1 Ee4", "Kf8 Pg5");               /* the second point (g5) on the way to h6 */
    CHECK(!has("e4h6") && has("e4h2") && has("e4g7") && N > 0);
    pos(0, "Ke1 Ee4 Pf4", "Kf8");               /* the first point (f4): both h6 and h2 */
    CHECK(!has("e4h6") && !has("e4h2") && has("e4g7") && has("e4g1"));

    /* the chariot: along the lines, and along a palace's diagonal through its middle */
    pos(0, "Ke0 Rd2", "Kf8");
    CHECK(has("d2e1") && has("d2f0") && has("d2d9") && has("d2a2") && !has("d2c1") && !has("d2c3"));
    pos(0, "Ke0 Rd2 Pe1", "Kf8");
    CHECK(!has("d2e1") && !has("d2f0"));
    pos(0, "Kd0 Rd8", "Kf9");                   /* d8: the side of Han's palace, no diagonal */
    CHECK(!has("d8e9") && !has("d8e7") && has("d8e8"));
    pos(1, "Kd0 Rf9", "Ke8");                   /* check along the diagonal */
    CHECK(jn_in_check(&P, 1));

    /* the cannon: moves and takes over exactly one piece, never a cannon, never takes a cannon */
    pos(0, "Ke1 Ca0 Pa2", "Kf8 Ra5");
    CHECK(only("a0", "a0a3 a0a4 a0a5"));        /* not a1: no move without a screen */
    pos(0, "Ke1 Ca0 Ca2", "Kf8 Ra5");
    CHECK(only("a0", "") && has("a2a6") && has("a2a9") && !has("a2a5"));
    pos(0, "Ke1 Ca0 Pa2", "Kf8 Ca5");
    CHECK(only("a0", "a0a3 a0a4"));             /* the cannon on a5 cannot be taken */
    pos(0, "Ke0 Cd0 Pe1", "Kf8 Rf2");           /* along the diagonal, over the middle */
    CHECK(has("d0f2"));
    pos(0, "Ke0 Cd0", "Kf8 Rf2");
    CHECK(!has("d0f2") && !has("d0e1"));
    pos(0, "Kd1 Cd2 Pe1", "Kf8");
    CHECK(has("d2f0"));
    pos(1, "Kd0 Cf9 Pe9", "Ke8");               /* no check: the screen must be between */
    CHECK(!jn_in_check(&P, 1));
    pos(1, "Kd0 Ce5 Pe6", "Ke8");               /* check over a soldier */
    CHECK(jn_in_check(&P, 1));
    pos(1, "Kd0 Ce5 Ce6", "Ke8");               /* no check over a cannon */
    CHECK(!jn_in_check(&P, 1));

    /* the soldiers: forward or sideways, never back; forward along the diagonals of the other palace */
    pos(0, "Ke0 Pc4", "Kf8");
    CHECK(only("c4", "c4c5 c4b4 c4d4"));
    pos(1, "Ke0", "Kf8 Pc4");
    CHECK(only("c4", "c4c3 c4b4 c4d4"));
    pos(0, "Kd0 Pd7", "Kf9");
    CHECK(only("d7", "d7d8 d7c7 d7e7 d7e8"));
    pos(0, "Kd0 Pe8", "Kf9");
    CHECK(only("e8", "e8e9 e8d8 e8f8 e8d9 e8f9"));
    pos(0, "Kd0 Pd8", "Kf9");
    CHECK(only("d8", "d8d9 d8c8 d8e8"));
    pos(1, "Kd0", "Kf9 Pf2");                   /* Han's soldier in Cho's palace, towards the middle */
    CHECK(only("f2", "f2f1 f2e2 f2g2 f2e1"));

    /* the generals may not be left facing each other on an open file */
    pos(0, "Ke1 Re4", "Ke8");
    CHECK(has("e4e5") && has("e4e7") && !has("e4d4") && has("e1d1"));
    pos(0, "Kd1", "Ke8");
    CHECK(!has("d1e1") && has("d1d0"));

    /* check: every legal move answers it, and no pass */
    pos(0, "Ke1 Rh0", "Kf8 Re5");
    CHECK(jn_in_check(&P, 0) && !jn_can_pass(&P) && N > 0);
    {
        int all = 1;
        for (int i = 0; i < N; i++) {
            jpos q = P;
            jn_make(&q, M[i]);
            all &= !jn_in_check(&q, 0);
        }
        CHECK(all && has("e1d1") && has("e1d2") && !has("e1f1") && !has("h0h1") && !has("e1e2"));   /* f1: facing */
    }

    /* mate: the side to move lost */
    pos(1, "Kd0 Ra9 Rb8", "Ke9");
    CHECK(N == 0 && jn_in_check(&P, 1) && !jn_can_pass(&P));
    jn_new(&G);
    G.pos[0] = P;
    CHECK(jn_status(&G) == JN_MATE);
    /* no move but not in check: the player passes, the game goes on */
    pos(1, "Kd0 Rb8 Rh8 Pd8 Pf8", "Ke9");
    CHECK(N == 0 && !jn_in_check(&P, 1) && jn_can_pass(&P));
    G.pos[0] = P;
    CHECK(jn_status(&G) == JN_PLAY);
    jn_play(&G, (jmove){JN_PASS, JN_PASS, 0});
    CHECK(jn_pos(&G)->side == 0 && !memcmp(jn_pos(&G)->sq, P.sq, sizeof P.sq));

    /* a few moves and a pass, then undo all the way */
    CHECK(game("e3f3 c6d6 pass i6i5"));
    CHECK(jn_status(&G) == JN_PLAY && G.move[2].from == JN_PASS && jn_pos(&G)->side == 0);
    {
        jpos start;
        jn_start(&start);
        int n = 0;
        while (jn_undo(&G)) n++;
        CHECK(n == 4 && !memcmp(jn_pos(&G), &start, sizeof start) && !jn_undo(&G));
    }
    CHECK(!game("e3e4 e6e5 e4e5 pass e5e6 e8e7"));   /* the soldier takes, Han passes; e7: guarded by it */
    CHECK(G.ply == 5 && G.move[2].cap == JN_PC(1, JN_SOLDIER));

    /* the same position a third time: a draw; four passes in a row bring it back too */
    CHECK(game("a0a1 a9a8 a1a0 a8a9 a0a1 a9a8 a1a0"));
    CHECK(jn_status(&G) == JN_PLAY);
    CHECK(game("a0a1 a9a8 a1a0 a8a9 a0a1 a9a8 a1a0 a8a9"));
    CHECK(jn_status(&G) == JN_REPETITION);
    jn_undo(&G);
    CHECK(jn_status(&G) == JN_PLAY);
    CHECK(game("pass pass pass") && jn_status(&G) == JN_PLAY);
    CHECK(game("pass pass pass pass") && jn_status(&G) == JN_REPETITION);

    /* the notation: a move's two points, the pass "pass"; none for a point off the board or no room */
    {
        char t[8] = "x";
        CHECK(jn_move_text((jmove){(uint8_t)jn_point("e3"), (uint8_t)jn_point("f3"), 0}, t, sizeof t) == 4 &&
              !strcmp(t, "e3f3"));
        CHECK(jn_move_text((jmove){(uint8_t)jn_point("a0"), (uint8_t)jn_point("i9"), 0}, t, 5) == 4 &&
              !strcmp(t, "a0i9"));
        CHECK(jn_move_text(PASS, t, 5) == 4 && !strcmp(t, "pass"));
        CHECK(jn_move_text((jmove){JN_PTS, 0, 0}, t, sizeof t) == 0 && !t[0]);
        CHECK(jn_move_text((jmove){JN_PASS, 0, 0}, t, sizeof t) == 0 && !t[0]);
        CHECK(jn_move_text((jmove){0, JN_PASS, 0}, t, sizeof t) == 0 && !t[0]);
        t[0] = 'x';
        CHECK(jn_move_text(PASS, t, 4) == 0 && !t[0] && jn_move_text((jmove){0, 1, 0}, NULL, 8) == 0);
    }

    /* the round trip over every legal move and the pass of every position of a fixed game */
    {
        int positions, passes, moves = round_trips(400, &positions, &passes);
        printf("janggi round trip: %d positions, %d moves read back, %d passes played\n", positions, moves, passes);
        CHECK(moves > 0 && positions > 20 && passes > 0);
    }

    /* the pass: taken while not in check (no legal move but the pass too); refused in check, by both readers */
    {
        int played;
        jn_new(&G);
        CHECK(trip(&G, 0, "pass", &played) && played == 1 && trip(&G, 1, "pass", &played) && played == 1);
        CHECK(G.ply == 2 && G.move[0].from == JN_PASS && G.move[1].from == JN_PASS);
        jn_new(&G);
        jn_setup(&G.pos[0], 0, "Ke1 Rh0", "Kf8 Re5");          /* Cho in check */
        CHECK(jn_in_check(jn_pos(&G), 0) && jn_status(&G) == JN_PLAY);
        CHECK(!trip(&G, 0, "pass", &played) && played == 0 && !trip(&G, 1, "pass", &played) && played == 0);
        CHECK(trip(&G, 1, "e1d1", &played) && played == 1 && G.ply == 1);   /* an answer to the check is taken */
        jn_new(&G);
        jn_setup(&G.pos[0], 1, "Kd0 Rb8 Rh8 Pd8 Pf8", "Ke9");   /* Han: no move but the pass */
        CHECK(trip(&G, 1, "pass", &played) && played == 1 && jn_undo(&G) && trip(&G, 0, "pass", &played));
        jn_new(&G);
        jn_setup(&G.pos[0], 1, "Kd0 Ra9 Rb8", "Ke9");            /* mated: the game over, no pass */
        CHECK(jn_status(&G) == JN_MATE && !trip(&G, 0, "pass", &played) && played == 0);
        CHECK(!trip(&G, 1, "pass", &played) && played == 0);
    }

    /* the readers' lenient forms: script() plays a move or a pass before failing on what follows it, reads two moves
     * with no space between, and leaves spaces around a move; janggi_show() takes "pass" or four characters only.
     * None round-trips. */
    CHECK(refused("e3f3zz", 1) && refused("e3f3-", 1) && refused("passzz", 1) && refused("pass-", 1));
    CHECK(refused("e3f3pass", 2) && refused("passc6d6", 2) && refused("passpass", 2) && refused("e3f3c6d6", 2));
    CHECK(refused("e3f3 ", 1) && refused(" e3f3", 1) && refused("pass ", 1) && refused(" pass", 1));
    CHECK(refused("e3-f3", 0) && refused("PASS", 0) && refused("pas", 0) && refused("E3F3", 0) && refused("", 0));

    printf("%s: %d checks, %d failed\n", fails ? "FAIL" : "ok", checks, fails);
    return fails != 0;
}
