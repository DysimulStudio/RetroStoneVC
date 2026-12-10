/*
 * Gomoku's rules test (src/games/gomoku_rules.c, no SDL): five in each direction, at the edges, the overline in both
 * variants, a full board's draw, undo.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/gomoku.h"

static gkgame G;
static int fails, checks;

#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static int at(const char *name)
{
    int len;
    return gk_point(G.n ? G.n : GK_N, name, &len);
}

static int fresh(int variant, const char *moves)
{
    gk_new(&G, variant);
    int ok = gk_script(&G, moves);
    if (!ok) printf("bad script: %s\n", moves);
    return ok;
}

static int lit(void)
{
    uint8_t line[GK_MAXPTS];
    return gk_line(&G, line);
}

/* a renju position set down at once (no opening rule): the stones listed, ebony's and ivory's in turn; the player to
 * move follows from their counts */
static void stones(const char *ebony, const char *ivory)
{
    const char *list[2] = {ebony, ivory};
    int pts[2][64], n[2] = {0, 0};
    gk_new(&G, GK_RENJU);
    for (int c = 0; c < 2; c++)
        for (const char *s = list[c]; *s;) {
            int len, p = gk_point(GK_N, s, &len);
            if (p < 0) { printf("bad point %s\n", s); return; }
            pts[c][n[c]++] = p;
            s += len;
            while (*s == ' ') s++;
        }
    for (int i = 0; i < n[0] || i < n[1]; i++)
        for (int c = 0; c < 2; c++)
            if (i < n[c]) {
                G.pt[pts[c][i]] = (uint8_t)(c + 1);
                G.move[G.nmoves++] = pts[c][i];
            }
}

/* renju: the classic opening, ebony's forbidden points (three-three, four-four, overline; a false three; a five
 * first), ivory's overline, whole random games */
static void renju(void)
{
    gk_new(&G, GK_RENJU);
    CHECK(G.n == 15 && !gk_play(&G, at("a1")) && !gk_play(&G, at("g7")) && gk_play(&G, at("h8")));
    CHECK(!gk_play(&G, at("j10")) && !gk_play(&G, at("h10")) && gk_play(&G, at("i9")));
    CHECK(!gk_play(&G, at("k11")) && !gk_play(&G, at("h11")) && gk_play(&G, at("j10")) && gk_play(&G, at("a1")));

    stones("g8 h8 i6 i7", "a1 a3 a5 a15");
    CHECK(gk_side(&G) == 0 && gk_forbidden(&G, at("i8")) && !gk_play(&G, at("i8")));   /* two open threes */
    CHECK(!gk_forbidden(&G, at("j8")) && !gk_forbidden(&G, at("f8")));               /* one three */
    stones("g8 h8 i6 i7", "a1 a3 a5 f8");                                            /* the row's three closed */
    CHECK(!gk_forbidden(&G, at("i8")));
    stones("e8 f8 g8 h5 h6 h7", "a1 a3 a5 a7 a9 a11");
    CHECK(gk_forbidden(&G, at("h8")));                                               /* four-four */
    stones("c8 d8 e8 i8 j8 k8", "a1 a3 a5 a7 a9 a11");
    CHECK(gk_forbidden(&G, at("g8")));                                               /* four-four in one row */
    stones("b8 c8 d8 e8 g8 h8", "a1 a3 a5 a7 a9 a11");
    CHECK(gk_forbidden(&G, at("f8")) && !gk_play(&G, at("f8")));                     /* overline */
    stones("d8 e8 f8 g8 h5 h6 h7", "a1 a3 a5 a7 a9 a11 a13");
    CHECK(!gk_forbidden(&G, at("h8")) && gk_play(&G, at("h8")) && gk_status(&G) == GK_WIN0 && lit() == 5);
    /* the row's three is false: each way to a straight four ends in an overline (b8, j8) */
    stones("b8 j8 e8 f8 g6 g7", "a1 a3 a5 a7 a9 a11");
    CHECK(!gk_forbidden(&G, at("g8")));
    stones("e8 f8 g6 g7", "a1 a3 a5 a7");
    CHECK(gk_forbidden(&G, at("g8")));
    /* ivory: no point forbidden, an overline wins */
    stones("a1 a3 a5 a7 a9 a11 a13", "b8 c8 d8 e8 g8 h8");
    CHECK(gk_side(&G) == 1 && !gk_forbidden(&G, at("f8")) && gk_play(&G, at("f8")) && gk_status(&G) == GK_WIN1 &&
          lit() == 7);
    /* ebony to move with its only empty point forbidden (an overline): a draw */
    gk_new(&G, GK_RENJU);
    memset(G.pt, GK_IVORY, GK_PTS);
    const char *row[] = {"b8", "c8", "d8", "e8", "g8", "h8"};
    for (int i = 0; i < 6; i++) G.pt[at(row[i])] = GK_EBONY;
    G.pt[at("f8")] = GK_EMPTY;
    G.nmoves = GK_PTS - 1;
    G.move[G.nmoves - 1] = at("b8");
    CHECK(gk_side(&G) == 0 && gk_forbidden(&G, at("f8")) && gk_status(&G) == GK_DRAW && !gk_play(&G, at("f8")));

    /* whole random games (a seed each): ebony never on a forbidden point, a win by the colour's own rule */
    int bad = 0, won = 0;
    unsigned seed = 99;
    for (int k = 0; k < 30; k++) {
        gk_new(&G, GK_RENJU);
        while (gk_status(&G) == GK_PLAY) {
            int p, tries = 0;
            do {
                seed = seed * 1103515245u + 12345u;
                p = (int)((seed >> 8) % GK_PTS);
                if (G.nmoves < 3) p = at("h8") + (int)(seed >> 20) % 3 - 1 + GK_N * ((int)(seed >> 24) % 3 - 1);
            } while (!gk_allowed(&G, p) && ++tries < 5000);
            int forbid = gk_side(&G) == 0 && gk_forbidden(&G, p);
            if (forbid || !gk_play(&G, p)) { bad++; break; }
        }
        int st = gk_status(&G);
        uint8_t line[GK_MAXPTS];
        int lights = gk_line(&G, line);
        if (st == GK_WIN0 && lights != 5) bad++;
        if (st == GK_WIN1 && lights < 5) bad++;
        won += st == GK_WIN0 || st == GK_WIN1;
    }
    CHECK(!bad && won > 25);
    printf("gomoku: 30 random renju games, %d won, %d bad\n", won, bad);
}

/* ---- the notation's round trip: a stone read from its text by the shell is taken only when reading it plays one
 * stone and history() (gomoku.c: gk_move_text of that stone) writes the same text back. The shell's two readers,
 * script() (a game's moves at its start: gk_script) and gomoku_show() (the bot's play: in play), history() and the
 * bot's writer (gomoku_bot.c), copied from gomoku.c and gomoku_bot.c (SDL there; the stone's animation and renju's
 * marks left out: freestyle and standard, the variants a match may be). */
static int read_show(gkgame *g, const char *move)
{
    int len, pt = gk_point(g->n, move, &len);
    if (pt < 0 || move[len] || gk_status(g) != GK_PLAY || g->pt[pt] != GK_EMPTY) return 0;
    gk_play(g, pt);
    return 1;
}

static int history_of(const gkgame *g, int i, char *move, int cap)
{
    if (move && i >= 0 && i < g->nmoves) gk_move_text(g, i, move, cap);
    return g->nmoves;
}

static void bot_text(const gkgame *g, int p, char *move, int cap)
{
    snprintf(move, (size_t)cap, "%c%d", 'a' + p % g->n, p / g->n + 1);
}

static int same(const gkgame *a, const gkgame *b)
{
    return a->variant == b->variant && a->n == b->n && a->nmoves == b->nmoves && !memcmp(a->pt, b->pt, sizeof a->pt) &&
           !memcmp(a->move, b->move, sizeof(int) * (size_t)a->nmoves);
}

/* s read on g (show: by gomoku_show, else by script) and judged as the shell does: 1 taken; *played: the stones it
 * played, taken or not (the caller takes them back) */
static int trip(gkgame *g, int show, const char *s, int *played)
{
    int before = g->nmoves, took = show ? read_show(g, s) : gk_script(g, s);
    char t[64] = "";
    *played = g->nmoves - before;
    if (took && *played == 1) history_of(g, before, t, sizeof t);
    return took && *played == 1 && history_of(g, -1, NULL, 0) == before + 1 && !strcmp(t, s);
}

/* the stone on point p by its text, the bot's, read by both readers to exactly that stone, then taken back */
static int trips_to(gkgame *g, int p)
{
    char t[4], bt[32];
    gkgame was = *g, want = *g;
    if (!gk_play(&want, p)) return 0;
    int len = gk_move_text(&want, g->nmoves, t, sizeof t);   /* (exactly the room it asks for) */
    bot_text(g, p, bt, sizeof bt);
    if (len < 2 || len > 3 || len != (int)strlen(t) || strcmp(t, bt)) return 0;
    for (int show = 0; show < 2; show++) {
        int played, took = trip(g, show, t, &played), good = took && same(g, &want);
        while (played-- > 0) gk_undo(g);
        if (!good || !same(g, &was)) return 0;
    }
    return 1;
}

/* a form the readers take, wholly or in part, or refuse, read by both on g: 1 when the round trip refuses it, script()
 * played at least `least` stones of it, and g is as it was once they are taken back */
static int not_taken(gkgame *g, const char *s, int least)
{
    int all = 1;
    gkgame kept = *g;
    for (int show = 0; show < 2; show++) {
        int played;
        all &= !trip(g, show, s, &played) && (show || played >= least);
        while (played-- > 0) gk_undo(g);
        all &= same(g, &kept);
    }
    if (!all) printf("gomoku: \"%s\" taken where it should not be\n", s);
    return all;
}

/* at g, every point's text read back by both readers: to its stone when it may be played, else refused. 0: one was
 * not */
static int every_point(gkgame *g, int *marks)
{
    int open = gk_status(g) == GK_PLAY;
    for (int p = 0; p < g->n * g->n; p++) {
        char s[32];
        int can = open && g->pt[p] == GK_EMPTY;
        bot_text(g, p, s, sizeof s);
        if (can ? !trips_to(g, p) : !not_taken(g, s, 0)) {
            printf("gomoku round trip: variant %d stone %d point %d\n", g->variant, g->nmoves, p);
            fflush(stdout);
            return 0;
        }
        *marks += can;
    }
    return 1;
}

/* the whole game sent: every stone's text played again from the same start, the two readers in turn */
static int sent_whole(const gkgame *g)
{
    static gkgame again;
    gk_new(&again, g->variant);
    int n = history_of(g, -1, NULL, 0), ok = n == g->nmoves;
    for (int i = 0; i < n && ok; i++) {
        char t[64] = "";
        int played;
        history_of(g, i, t, sizeof t);
        ok = trip(&again, i % 2, t, &played);
    }
    return ok && same(&again, g) && gk_status(&again) == gk_status(g);
}

/* a game of the variant from the start on G: the fixed stones (m of them), else to its end each stone the point
 * (seed) mod the empty ones; at every position every point by both readers, at the end the whole game sent */
static int round_trip(int variant, const int *fixed, int m, unsigned seed, int *positions, int *marks)
{
    int ok = 1;
    gk_new(&G, variant);
    while (ok && (fixed ? G.nmoves < m : gk_status(&G) == GK_PLAY)) {
        ok = every_point(&G, marks);
        (*positions)++;
        int p = fixed ? fixed[G.nmoves] : -1;
        if (!fixed) {
            int empty[GK_PTS], k = 0;
            for (int q = 0; q < GK_PTS; q++)
                if (G.pt[q] == GK_EMPTY) empty[k++] = q;
            seed = seed * 1103515245u + 12345u;
            p = k ? empty[(seed >> 8) % (unsigned)k] : -1;
        }
        ok = ok && gk_play(&G, p);
    }
    ok = ok && every_point(&G, marks) && sent_whole(&G);
    (*positions)++;
    return ok;
}

static int text_is(const gkgame *g, int i, const char *want)
{
    char t[4] = "x";
    return gk_move_text(g, i, t, sizeof t) == (int)strlen(want) && !strcmp(t, want);
}

static void notation(void)
{
    static gkgame g, end;
    char t[8] = "x";
    int played;

    /* the writer: the point, a letter and the row from the bottom; nothing for a stone that is not there, or with less
     * room than "o15" needs */
    gk_new(&g, GK_FREESTYLE);
    CHECK(gk_script(&g, "a1 o15 h8 a10 o1 i9 b15") && text_is(&g, 0, "a1") && text_is(&g, 1, "o15") &&
          text_is(&g, 2, "h8") && text_is(&g, 3, "a10") && text_is(&g, 4, "o1") && text_is(&g, 5, "i9") &&
          text_is(&g, 6, "b15"));
    t[0] = 'x';
    CHECK(gk_move_text(&g, 1, t, 3) == 0 && !t[0] && gk_move_text(&g, 1, t, 4) == 3 && !strcmp(t, "o15"));
    t[0] = 'x';
    CHECK(gk_move_text(&g, 7, t, 4) == 0 && !t[0] && gk_move_text(&g, -1, t, 4) == 0 && !t[0]);
    CHECK(gk_move_text(&g, 0, NULL, 4) == 0 && gk_move_text(&g, 0, t, 0) == 0);
    t[0] = 'x';
    CHECK(gk_move_text(NULL, 0, t, 4) == 0 && !t[0]);
    t[0] = 'x';
    CHECK(history_of(&g, -1, NULL, 0) == 7 && history_of(&g, 7, t, sizeof t) == 7 && t[0] == 'x');
    /* six in a row's board (never sent, written all the same) */
    gk_new(&g, GK_SIX);
    CHECK(gk_script(&g, "s19 a1 j10") && text_is(&g, 0, "s19") && text_is(&g, 1, "a1") && text_is(&g, 2, "j10"));
    /* a count, a point or a side forged past the arrays or the board: nothing read past them */
    g.nmoves = GK_MAXPTS + 3;
    t[0] = 'x';
    CHECK(gk_move_text(&g, GK_MAXPTS, t, 4) == 0 && !t[0] && text_is(&g, 0, "s19"));
    g.nmoves = 3;
    g.move[1] = GK_MAXPTS;
    t[0] = 'x';
    CHECK(gk_move_text(&g, 1, t, 4) == 0 && !t[0]);
    g.move[1] = -1;
    t[0] = 'x';
    CHECK(gk_move_text(&g, 1, t, 4) == 0 && !t[0]);
    g.n = GK_MAX + 1;
    t[0] = 'x';
    CHECK(gk_move_text(&g, 0, t, 4) == 0 && !t[0]);
    g.n = 0;
    t[0] = 'x';
    CHECK(gk_move_text(&g, 0, t, 4) == 0 && !t[0]);

    /* played games, freestyle and standard: every point of every position by both readers; each whole game sent.
     * Fixed ones: a full board's draw; six in a row, freestyle's win, and standard's overline that only fails to win
     * and the five after it; won at the edges. Then games of points drawn from a seed, to their end. */
    int ebony[GK_PTS], ivory[GK_PTS], ne = 0, ni = 0, draw[GK_PTS];
    for (int p = 0; p < GK_PTS; p++) {
        if ((p % GK_N + 2 * (p / GK_N)) % 4 < 2) ebony[ne++] = p;
        else ivory[ni++] = p;
    }
    for (int k = 0; k < GK_PTS; k++) draw[k] = k & 1 ? ivory[k / 2] : ebony[k / 2];
    static const char *const FIXED[2][4] = {
        {"c8 a1 d8 c1 e8 e1 f8 g1 h8 i1 g8", "k15 a1 l15 a2 m15 a3 n15 a4 o15", "a15 o1 b14 n2 c13 m3 d12 l4 e11",
         "h8 a1 h9 b2 h10 c3 g9 d4 j10 e5"},
        {"c8 a1 d8 c1 e8 e1 f8 g1 h8 i1 g8 a15 g7 b15 g6 c15 g5 d15 g4", "k15 a1 l15 a2 m15 a3 n15 a4 o15",
         "a15 o1 b14 n2 c13 m3 d12 l4 e11", "h8 a1 h9 b2 h10 c3 g9 d4 j10 e5"},
    };
    for (int v = GK_FREESTYLE; v <= GK_STANDARD; v++) {
        int positions = 0, marks = 0, won = 0, draws = 0, ok = 1, games = 0;
        ok &= round_trip(v, draw, GK_PTS, 0, &positions, &marks) && gk_status(&G) == GK_DRAW;
        draws += gk_status(&G) == GK_DRAW;
        games++;
        for (int k = 0; k < 4 && ok; k++, games++) {
            gk_new(&end, v);
            ok = gk_script(&end, FIXED[v][k]) &&
                 round_trip(v, end.move, end.nmoves, 0, &positions, &marks) && same(&G, &end);
            won += gk_status(&G) == GK_WIN0 || gk_status(&G) == GK_WIN1;
        }
        for (unsigned k = 0; k < 4 && ok; k++, games++) {
            ok = round_trip(v, NULL, 0, 7u + 31u * k + 1000u * (unsigned)v, &positions, &marks);
            won += gk_status(&G) == GK_WIN0 || gk_status(&G) == GK_WIN1;
            draws += gk_status(&G) == GK_DRAW;
        }
        printf("gomoku round trip, %s: %d games sent whole (%d won, %d drawn), %d positions, %d stones read back\n",
               v == GK_FREESTYLE ? "freestyle" : "standard", games, won, draws, positions, marks);
        CHECK(ok && games == 9 && won >= 4 && draws >= 1 && positions > 225 + 9);
    }

    /* refused: forms the readers take, wholly or in part, written otherwise; what is not a point to play */
    gk_new(&g, GK_FREESTYLE);
    CHECK(not_taken(&g, " h8", 1) && not_taken(&g, "h8 ", 1) && not_taken(&g, "h8 i9", 2) &&
          not_taken(&g, "h8  i9", 2));
    CHECK(not_taken(&g, "h0", 0) && not_taken(&g, "h08", 0) && not_taken(&g, "p1", 0) && not_taken(&g, "h16", 0) &&
          not_taken(&g, "a99", 0) && not_taken(&g, "a100", 0) && not_taken(&g, "h8i9", 0) && not_taken(&g, "h8-", 0) &&
          not_taken(&g, "H8", 0) && not_taken(&g, "", 0) && not_taken(&g, "h", 0) && not_taken(&g, "8h", 0) &&
          not_taken(&g, "-h8", 0) && not_taken(&g, "h8.", 0) && not_taken(&g, "h-8", 0));
    CHECK(trip(&g, 0, "h8", &played) && not_taken(&g, "h8", 0) && trip(&g, 1, "i9", &played) &&
          not_taken(&g, "i9", 0) && g.nmoves == 2);
    /* the game over: nothing more played, in either variant */
    for (int v = GK_FREESTYLE; v <= GK_STANDARD; v++) {
        gk_new(&g, v);
        int none = gk_script(&g, "d8 d1 e8 e1 f8 f1 g8 g1 h8") && gk_status(&g) == GK_WIN0;
        for (int p = 0; p < GK_PTS && none; p++) {
            char s[32];
            bot_text(&g, p, s, sizeof s);
            none = not_taken(&g, s, 0);
        }
        CHECK(none);
    }
}

int main(void)
{
    /* notation: a..o (the i too), numbers from the bottom */
    CHECK(at("a1") == 0 && at("o15") == GK_PTS - 1 && at("h8") == 7 + 7 * GK_N && at("i1") == 8);
    CHECK(at("p1") < 0 && at("a16") < 0 && at("a0") < 0 && at("") < 0);

    /* five in each direction; four is not enough */
    fresh(GK_FREESTYLE, "d8 d1 e8 e1 f8 f1 g8 g1");
    CHECK(gk_status(&G) == GK_PLAY && lit() == 0);
    gk_play(&G, at("h8"));
    CHECK(gk_status(&G) == GK_WIN0 && lit() == 5);
    fresh(GK_FREESTYLE, "a1 h4 a2 h5 a3 h6 a4 h7 b9 h8");
    CHECK(gk_status(&G) == GK_WIN1 && lit() == 5);
    fresh(GK_FREESTYLE, "c3 a15 d4 b15 f6 c15 g7 d15 e5");
    CHECK(gk_status(&G) == GK_WIN0);
    fresh(GK_FREESTYLE, "k5 a1 j6 a2 i7 a3 h8 a4 g9");
    CHECK(gk_status(&G) == GK_WIN0);

    /* at the edges and in the corners */
    fresh(GK_STANDARD, "k15 a1 l15 a2 m15 a3 n15 a4 o15");
    CHECK(gk_status(&G) == GK_WIN0);
    fresh(GK_STANDARD, "o1 a3 o2 a5 o3 a7 o4 a9 o5");
    CHECK(gk_status(&G) == GK_WIN0);
    fresh(GK_STANDARD, "h8 a1 h9 b2 h10 c3 g9 d4 j10 e5");
    CHECK(gk_status(&G) == GK_WIN1 && lit() == 5);
    fresh(GK_STANDARD, "a15 o1 b14 n2 c13 m3 d12 l4 e11");
    CHECK(gk_status(&G) == GK_WIN0);

    /* the game is over: no more stones; a taken point is refused */
    CHECK(!gk_play(&G, at("h8")));
    fresh(GK_FREESTYLE, "h8");
    CHECK(!gk_play(&G, at("h8")) && !gk_play(&G, -1) && !gk_play(&G, GK_PTS) && G.nmoves == 1);

    /* six in a row (the last stone joins a four and a one): freestyle wins with all six, standard does not */
    const char *six = "c8 a1 d8 c1 e8 e1 f8 g1 h8 i1";
    fresh(GK_FREESTYLE, six);
    CHECK(gk_status(&G) == GK_PLAY);
    gk_play(&G, at("g8"));
    CHECK(gk_status(&G) == GK_WIN0 && lit() == 6);
    fresh(GK_STANDARD, six);
    gk_play(&G, at("g8"));
    CHECK(gk_status(&G) == GK_PLAY && lit() == 0 && gk_side(&G) == 1);
    /* standard: the overline stays, an exact five elsewhere still wins (here through the overline's own stone) */
    CHECK(gk_script(&G, "a15 g7 b15 g6 c15 g5 d15 g4"));
    CHECK(gk_status(&G) == GK_WIN0 && lit() == 5);
    /* standard: one stone makes an overline and a five at once: the five wins, only it lights */
    fresh(GK_STANDARD, "c8 a1 d8 a2 e8 a3 f8 a4 h8 a6 g4 b6 g5 c6 g6 d6 g7 e9");
    gk_play(&G, at("g8"));
    uint8_t line[GK_MAXPTS];
    CHECK(gk_status(&G) == GK_WIN0 && gk_line(&G, line) == 5 && line[at("g4")] && !line[at("c8")]);

    /* a full board with no five: a draw (the pattern (x + 2y) mod 4 < 2 has no three alike in any line) */
    gk_new(&G, GK_STANDARD);
    int ebony[GK_PTS], ivory[GK_PTS], ne = 0, ni = 0;
    for (int p = 0; p < GK_PTS; p++) {
        int x = p % GK_N, y = p / GK_N;
        if ((x + 2 * y) % 4 < 2) ebony[ne++] = p;
        else ivory[ni++] = p;
    }
    CHECK(ne == 113 && ni == 112);
    int ok = 1;
    for (int k = 0; k < GK_PTS && ok; k++) {
        ok = gk_play(&G, k & 1 ? ivory[k / 2] : ebony[k / 2]);
        if (k < GK_PTS - 1 && gk_status(&G) != GK_PLAY) ok = 0;
    }
    CHECK(ok && G.nmoves == GK_PTS && gk_status(&G) == GK_DRAW);
    gk_new(&G, GK_FREESTYLE);
    for (int k = 0; k < GK_PTS && ok; k++) ok = gk_play(&G, k & 1 ? ivory[k / 2] : ebony[k / 2]);
    CHECK(ok && gk_status(&G) == GK_DRAW);

    /* undo: from the win back to play, then all the way to the empty board */
    fresh(GK_FREESTYLE, "d8 d1 e8 e1 f8 f1 g8 g1 h8");
    CHECK(gk_status(&G) == GK_WIN0);
    CHECK(gk_undo(&G) && gk_status(&G) == GK_PLAY && gk_side(&G) == 0 && G.pt[at("h8")] == GK_EMPTY);
    CHECK(gk_last(&G) == at("g1"));
    while (gk_undo(&G)) {}
    uint8_t empty[GK_PTS] = {0};
    CHECK(G.nmoves == 0 && !memcmp(G.pt, empty, GK_PTS) && gk_last(&G) == -1 && gk_side(&G) == 0);
    CHECK(!gk_undo(&G));

    /* bad scripts */
    gk_new(&G, GK_FREESTYLE);
    CHECK(!gk_script(&G, "h8 h8") && !gk_script(&G, "z1") && !gk_script(&G, "h16"));

    /* six in a row: 19 x 19, ebony one stone, then two stones a turn each */
    gk_new(&G, GK_SIX);
    CHECK(G.n == 19 && gk_size(GK_SIX) == 19 && gk_size(GK_STANDARD) == 15);
    CHECK(at("a1") == 0 && at("s19") == GK_MAXPTS - 1 && at("j10") == 9 + 9 * 19 && at("t1") < 0 && at("a20") < 0);
    int sides[7], lefts[7], starts[7];
    for (int k = 0; k < 7; k++) {
        sides[k] = gk_side(&G);
        lefts[k] = gk_left(&G);
        starts[k] = gk_turn_start(&G, k);
        gk_play(&G, k);                         /* along the bottom row: no six of one colour */
    }
    CHECK(sides[0] == 0 && sides[1] == 1 && sides[2] == 1 && sides[3] == 0 && sides[4] == 0 && sides[5] == 1 &&
          sides[6] == 1);
    CHECK(lefts[0] == 1 && lefts[1] == 2 && lefts[2] == 1 && lefts[3] == 2 && lefts[4] == 1 && lefts[5] == 2);
    CHECK(starts[0] == 0 && starts[1] == 1 && starts[2] == 1 && starts[3] == 3 && starts[4] == 3 && starts[5] == 5);
    CHECK(G.pt[0] == GK_EBONY && G.pt[1] == GK_IVORY && G.pt[2] == GK_IVORY && G.pt[3] == GK_EBONY &&
          G.pt[4] == GK_EBONY && G.pt[5] == GK_IVORY && gk_status(&G) == GK_PLAY);

    /* five is not enough, six wins; a seven (an overline) wins too */
    fresh(GK_SIX, "j10 a1 a2 k10 l10 a3 a4 m10 n10 b1 b2");
    CHECK(gk_status(&G) == GK_PLAY && lit() == 0 && gk_side(&G) == 0 && gk_left(&G) == 2);
    CHECK(gk_play(&G, at("o10")) && gk_status(&G) == GK_WIN0 && lit() == 6);
    CHECK(!gk_play(&G, at("p10")));             /* won with the first stone of the pair: the game is over */
    fresh(GK_SIX, "j10 a1 a2 k10 l10 a3 a4 n10 o10 b1 b2");
    CHECK(gk_status(&G) == GK_PLAY && gk_play(&G, at("p10")) && gk_status(&G) == GK_PLAY);
    CHECK(gk_play(&G, at("m10")) && gk_status(&G) == GK_WIN0 && lit() == 7);
    /* ivory wins with the second stone of its pair, up a column */
    fresh(GK_SIX, "j10 c3 c4 a1 a2 c5 c6 a3 a4 c7");
    CHECK(gk_status(&G) == GK_PLAY && gk_side(&G) == 1 && gk_left(&G) == 1);
    CHECK(gk_play(&G, at("c8")) && gk_status(&G) == GK_WIN1 && lit() == 6);

    /* undo: one stone at a time, the turn follows */
    CHECK(gk_undo(&G) && gk_status(&G) == GK_PLAY && gk_side(&G) == 1 && gk_left(&G) == 1);
    CHECK(gk_undo(&G) && gk_side(&G) == 1 && gk_left(&G) == 2 && gk_last(&G) == at("a4"));
    CHECK(gk_undo(&G) && gk_side(&G) == 0 && gk_left(&G) == 1);

    /* a full 19 x 19 board with no six: a draw (the same pattern: no three alike in any line) */
    gk_new(&G, GK_SIX);
    int eb[GK_MAXPTS], iv[GK_MAXPTS], ke = 0, ki = 0;
    ne = ni = 0;
    for (int p = 0; p < GK_MAXPTS; p++) {
        int x = p % GK_MAX, y = p / GK_MAX;
        if ((x + 2 * y) % 4 < 2) eb[ne++] = p;
        else iv[ni++] = p;
    }
    CHECK(ne == 181 && ni == 180);
    ok = 1;
    for (int k = 0; k < GK_MAXPTS && ok; k++) {
        ok = gk_play(&G, gk_side(&G) ? iv[ki++] : eb[ke++]);
        if (k < GK_MAXPTS - 1 && gk_status(&G) != GK_PLAY) ok = 0;
    }
    CHECK(ok && G.nmoves == GK_MAXPTS && gk_status(&G) == GK_DRAW);
    gk_new(&G, GK_SIX);
    CHECK(!gk_script(&G, "t5") && gk_script(&G, "s19 a1"));

    renju();
    notation();

    printf("gomoku: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
