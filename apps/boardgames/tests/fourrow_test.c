/*
 * Four in a row: the rules' test (src/games/fourrow_rules.c). Wins in the four directions and at the edges, a full
 * column, the draw, undo. No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/fourrow.h"

static int checks, failed;

#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

/* plays "4 4 3 5" (columns 1-7) from the start; 0: a move was refused */
static int play(fr_game *g, const char *s)
{
    fr_new(g);
    for (char *end; *s; s = end) {
        long c = strtol(s, &end, 10);
        if (end == s) break;
        if (fr_play(g, (int)c - 1) < 0) return 0;
    }
    return 1;
}

static uint64_t bits(const int (*hole)[2], int n)
{
    uint64_t m = 0;
    for (int i = 0; i < n; i++) m |= FR_BIT(hole[i][0], hole[i][1]);
    return m;
}

/* the board full, nobody four in a row: rows of 0011001 and 1100110, one on the other */
static const char *DRAW =
    "1 3 2 4 5 7 6 1 3 2 4 5 7 6  1 3 2 4 5 7 6 1 3 2 4 5 7 6  1 3 2 4 5 7 6 1 3 2 4 5 7 6";

/* ---- the notation's round trip: a move read from its text by the shell is taken only when reading it plays one move
 * and history() (fourrow.c: fr_move_text of that column) writes the same text back. The shell's two readers, copied
 * from fourrow.c (SDL there): script() (a game's moves at its start) and fourrow_show() (the bot's play: in play). */
static int read_script(fr_game *g, const char *s)
{
    for (char *end; *s; s = end) {
        long c = strtol(s, &end, 10);
        if (end == s) break;
        if (fr_play(g, (int)c - 1) < 0) return 0;
    }
    return 1;
}

static int read_show(fr_game *g, const char *move)
{
    char *end;
    long c = strtol(move, &end, 10);
    if (end == move || c < 1 || c > FR_COLS || fr_status(g) != FR_PLAY || g->height[c - 1] >= FR_ROWS) return 0;
    return fr_play(g, (int)c - 1) >= 0;
}

/* s read on g (show: by fourrow_show, else by script) and judged as the shell does: 1 taken; *played: the moves it
 * played, taken or not (the shell takes a refused text's moves back; the caller here) */
static int trip(fr_game *g, int show, const char *s, int *played)
{
    int before = g->n, ok = show ? read_show(g, s) : read_script(g, s);
    char m[8] = "";
    *played = g->n - before;
    if (ok && *played == 1) fr_move_text(g->move[before], m, sizeof m);
    return ok && *played == 1 && !strcmp(m, s);
}

/* every legal move of every position of the game s: its text read by both readers plays exactly that move and is
 * taken; a full column's text is refused, nothing played. The moves checked, or -1: one failed */
static int round_trips(const char *s)
{
    fr_game full, g;
    int checked = 0;
    if (!play(&full, s)) return -1;
    fr_new(&g);
    for (int k = 0; fr_status(&g) == FR_PLAY; k++) {
        for (int c = 0; c < FR_COLS; c++) {
            char t[8];
            if (fr_move_text(c, t, sizeof t) != 1 || (int)strlen(t) != 1) return -1;
            for (int show = 0; show < 2; show++) {
                fr_game got = g, want = g;
                int played, legal = fr_play(&want, c) >= 0, ok = trip(&got, show, t, &played);
                if (!legal) {
                    if (ok || played) return -1;
                    continue;
                }
                if (!ok || got.n != g.n + 1 || got.move[g.n] != c || memcmp(got.hole, want.hole, sizeof got.hole) ||
                    got.winner != want.winner || got.line != want.line) return -1;
                checked++;
            }
        }
        if (k >= full.n || fr_play(&g, full.move[k]) < 0) return -1;
    }
    return g.n == full.n ? checked : -1;
}

/* a form the readers take (it plays) and the round trip refuses, on a fresh game, by both readers: 1 when it is so
 * and the game is as fresh again once its moves are taken back */
static int refused(const char *s)
{
    int all = 1;
    for (int show = 0; show < 2; show++) {
        fr_game g, fresh;
        int played;
        fr_new(&g);
        fr_new(&fresh);
        all &= !trip(&g, show, s, &played) && played >= 1;
        while (played-- > 0) fr_undo(&g);
        all &= g.n == 0 && !memcmp(g.hole, fresh.hole, sizeof g.hole) &&
               !memcmp(g.height, fresh.height, sizeof g.height);
    }
    return all;
}

int main(void)
{
    fr_game g;

    /* the start */
    fr_new(&g);
    CHECK(fr_status(&g) == FR_PLAY && fr_turn(&g) == 0 && fr_left(&g, 0) == 21 && fr_left(&g, 1) == 21);
    CHECK(fr_play(&g, 3) == 0 && fr_play(&g, 3) == 1 && fr_play(&g, 2) == 0);   /* the row a disc lands in */
    CHECK(fr_turn(&g) == 1 && fr_left(&g, 0) == 19 && fr_left(&g, 1) == 20);
    CHECK(fr_play(&g, -1) < 0 && fr_play(&g, FR_COLS) < 0 && g.n == 3);

    /* across, on the bottom row from the left edge */
    CHECK(play(&g, "1 1 2 2 3 3 4") && fr_status(&g) == FR_WIN0);
    CHECK(g.line == bits((const int[][2]){{0, 0}, {1, 0}, {2, 0}, {3, 0}}, 4));

    /* up, at the right edge */
    CHECK(play(&g, "7 1 7 1 7 1 7") && fr_status(&g) == FR_WIN0);
    CHECK(g.line == bits((const int[][2]){{6, 0}, {6, 1}, {6, 2}, {6, 3}}, 4));

    /* up, to the top of the board */
    CHECK(play(&g, "1 1 1 2 1 2 1 3 1") && fr_status(&g) == FR_WIN0);
    CHECK(g.line == bits((const int[][2]){{0, 2}, {0, 3}, {0, 4}, {0, 5}}, 4));

    /* a slant rising to the right, from the bottom left corner */
    CHECK(play(&g, "1 2 2 3 4 3 3 4 5 4 4") && fr_status(&g) == FR_WIN0);
    CHECK(g.line == bits((const int[][2]){{0, 0}, {1, 1}, {2, 2}, {3, 3}}, 4));

    /* a slant falling to the right, to the bottom right corner: player 1 wins */
    CHECK(play(&g, "1 7 6 6 5 4 5 5 4 3 4 4") && fr_status(&g) == FR_WIN1);
    CHECK(g.line == bits((const int[][2]){{6, 0}, {5, 1}, {4, 2}, {3, 3}}, 4));

    /* five in a row: all five light up; nothing more after a win */
    CHECK(play(&g, "1 1 2 2 4 4 5 5 3") && fr_status(&g) == FR_WIN0);
    CHECK(g.line == bits((const int[][2]){{0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 0}}, 5));
    CHECK(fr_play(&g, 6) < 0 && g.n == 9);

    /* a full column is refused, the turn stays */
    CHECK(play(&g, "1 1 1 1 1 1") && fr_status(&g) == FR_PLAY);
    CHECK(fr_play(&g, 0) < 0 && g.n == 6 && fr_turn(&g) == 0 && fr_play(&g, 1) == 0);
    CHECK(!play(&g, "2 2 2 2 2 2 2"));

    /* the draw: the board full, nobody four in a row */
    CHECK(play(&g, DRAW) && g.n == FR_HOLES && fr_status(&g) == FR_DRAW && !g.line);
    CHECK(fr_left(&g, 0) == 0 && fr_left(&g, 1) == 0 && fr_play(&g, 0) < 0);

    /* undo: the win taken back, then every disc to the start */
    CHECK(play(&g, "1 1 2 2 3 3 4") && fr_undo(&g));
    CHECK(fr_status(&g) == FR_PLAY && !g.line && g.hole[0][3] == -1 && g.height[3] == 0 && fr_turn(&g) == 0);
    CHECK(fr_play(&g, 3) == 0 && fr_status(&g) == FR_WIN0);
    while (fr_undo(&g)) {}
    fr_game fresh;
    fr_new(&fresh);
    CHECK(g.n == 0 && !fr_undo(&g) && fr_status(&g) == FR_PLAY && fr_turn(&g) == 0);
    for (int c = 0; c < FR_COLS; c++) CHECK(g.height[c] == 0);
    for (int r = 0; r < FR_ROWS; r++)
        for (int c = 0; c < FR_COLS; c++) CHECK(g.hole[r][c] == fresh.hole[r][c]);

    /* the notation: a column written "1" to "7"; none for a column off the board or no room */
    {
        char t[4] = "x";
        CHECK(fr_move_text(0, t, sizeof t) == 1 && !strcmp(t, "1"));
        CHECK(fr_move_text(6, t, sizeof t) == 1 && !strcmp(t, "7"));
        CHECK(fr_move_text(-1, t, sizeof t) == 0 && !t[0]);
        CHECK(fr_move_text(FR_COLS, t, sizeof t) == 0 && !t[0]);
        t[0] = 'x';
        CHECK(fr_move_text(3, t, 1) == 0 && !t[0] && fr_move_text(3, NULL, 4) == 0);
    }

    /* the round trip over every legal move of two whole games: to the full board, and to player 1's slant */
    int draw = round_trips(DRAW), slant = round_trips("1 7 6 6 5 4 5 5 4 3 4 4");
    printf("fourrow round trip: %d and %d moves read back\n", draw, slant);
    CHECK(draw > 0 && slant > 0);

    /* the readers' lenient forms (strtol: a leading zero or sign or space, anything after the digits, two columns in
     * one text): each plays, none round-trips. (The match's MOVE refuses "+", " " before any game reads them.) */
    CHECK(refused("04") && refused("004") && refused("4x") && refused("4-") && refused("4:"));
    CHECK(refused("+4") && refused(" 4") && refused("4 ") && refused("4 4"));
    {
        fr_game g;
        int played;
        fr_new(&g);
        CHECK(!trip(&g, 0, "45", &played) && played == 0 && !trip(&g, 1, "0", &played) && played == 0);
        CHECK(!trip(&g, 0, "", &played) && played == 0 && !trip(&g, 1, "", &played) && played == 0);
        CHECK(trip(&g, 1, "4", &played) && played == 1 && trip(&g, 0, "4", &played) && played == 1 && g.n == 2);
    }

    printf("fourrow: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
