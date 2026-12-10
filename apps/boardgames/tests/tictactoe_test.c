/*
 * Tic-tac-toe: the rules' test (src/games/tictactoe_rules.c). Classic: a win in every line, the draw. Ultimate: the
 * board a move sends to, the free choice when it is decided, a small board claimed, a small board full and nobody's,
 * the big win, the big draw, undo. No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/tictactoe.h"

static int checks, failed;

#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

/* plays the moves from the start; 0: one was refused */
static int play(tt_game *g, int ultimate, const char *s)
{
    tt_new(g, ultimate);
    return tt_script(g, s);
}

static int cell(int board, int square) { return (board - 1) * 9 + square - 1; }   /* "5.1": board 5, square 1 */

/* the shortest games found by random play: a full small board (board 4, nobody's), a big win (boards 1, 4 and 7 for
 * player 0), a draw with a board still open (no line of boards left for anyone) */
static const char *FULL = "4.1 1.8 8.8 8.3 3.4 4.9 9.1 1.4 4.3 3.8 8.7 7.5 5.8 8.4 4.5 5.4 4.8 8.1 1.6 6.4 4.4 4.2 2.4 "
                          "4.7 7.4 4.6";
static const char *WIN = "1.3 3.7 7.1 1.4 4.5 5.1 1.5 5.7 7.9 9.8 8.1 1.9 9.7 7.7 7.5 5.4 4.9 9.1 1.7 6.5 4.1";
static const char *DRAW = "8.7 7.1 1.9 9.5 5.2 2.3 3.3 3.6 6.5 5.3 3.2 2.1 1.7 7.4 4.3 3.4 4.7 7.5 5.9 9.1 1.2 2.7 "
                          "7.3 3.5 5.7 7.6 6.7 9.9 1.5 5.6 6.3 5.1 1.3 4.8 8.3 8.8 8.6 2.5 5.5 5.8 8.5 5.4";

/* ---- the square read bounded: a number past the board refused before it is used, never cast past int ----------- */
/* tt_script as it read before the bound (a copy): fed numbers of 9 digits at most (8 in Ultimate) here, where it
 * cannot overflow */
static int old_script(tt_game *g, const char *s)
{
    for (char *end; *s; s = end) {
        long a = strtol(s, &end, 10), b = 0;
        if (end == s) break;
        if (g->ultimate) {
            if (*end != '.') return 0;
            s = end + 1;
            b = strtol(s, &end, 10);
            if (end == s) return 0;
        }
        int sq = g->ultimate ? (int)(a - 1) * 9 + (int)(b - 1) : (int)a - 1;   /* (named cell there) */
        if (a < 1 || a > 9 || (g->ultimate && (b < 1 || b > 9)) || !tt_play(g, sq)) return 0;
    }
    return 1;
}

static int same_game(const tt_game *a, const tt_game *b)
{
    int same = a->ultimate == b->ultimate && a->n == b->n && a->winner == b->winner && a->line == b->line &&
               !memcmp(a->cell, b->cell, sizeof a->cell) && !memcmp(a->board, b->board, sizeof a->board);
    for (int i = 0; i < a->n && same; i++) same &= a->move[i] == b->move[i];
    return same;
}

/* s read by both on copies of g: the same answer, the same game after */
static int reads_alike(const tt_game *g, const char *s)
{
    tt_game a = *g, b = *g;
    return tt_script(&a, s) == old_script(&b, s) && same_game(&a, &b);
}

/* k in `digits` digits (1 to 9), zeros first */
static const char *padded(int digits, int k, char out[10])
{
    for (int i = digits - 1; i >= 0; i--, k /= 10) out[i] = (char)('0' + k % 10);
    out[digits] = 0;
    return out;
}

static int bounded_alike(void)
{
    static const char *const BEFORE[] = {"", "-", "+", " "};
    static const char *const AFTER[] = {"", " 3", "a", "-1", " 1 2", ".", ":"};
    static const char *const LONG[] = {"123456789", "999999999", "100000000", "000000005", "00000009", "0000001",
                                       "10000", "1000", "0005", "-99999999", "214748364"};
    tt_game pos[4];
    char s[80], num[10];
    int alike = 1, tried = 0;
    play(&pos[0], 0, "");
    play(&pos[1], 0, "1 5");
    play(&pos[2], 0, "1 5 2 6 3");                  /* won: nothing more */
    play(&pos[3], 0, "1 5 9 2 8 7 3 6");            /* one square left */
    for (int p = 0; p < 4; p++)
        for (int x = 0; x < (int)(sizeof AFTER / sizeof AFTER[0]); x++)
            for (int w = 0; w < (int)(sizeof BEFORE / sizeof BEFORE[0]); w++) {
                for (int v = 0; v < 1110; v++) {      /* every number of 1 to 3 digits, leading zeros too */
                    int digits = v < 10 ? 1 : v < 110 ? 2 : 3, k = v < 10 ? v : v < 110 ? v - 10 : v - 110;
                    snprintf(s, sizeof s, "%s%s%s", BEFORE[w], padded(digits, k, num), AFTER[x]);
                    alike &= reads_alike(&pos[p], s);
                    tried++;
                }
                for (int i = 0; i < (int)(sizeof LONG / sizeof LONG[0]); i++, tried++) {
                    snprintf(s, sizeof s, "%s%s%s", BEFORE[w], LONG[i], AFTER[x]);
                    alike &= reads_alike(&pos[p], s);
                }
            }

    /* Ultimate: board.square, each part 0 to 12 in 1 to 3 digits, signed, or of 8 digits */
    static const char *const PART[] = {"-1", "-9", "+5", " 5", "-0", "00000005", "99999999", "10000000", "-9999999"};
    static const char *const UAFTER[] = {"", " 1.1", "x", ".3", " 5"};
    char part[64][10];
    int parts = 0;
    for (int k = 0; k <= 12; k++)
        for (int digits = 1; digits <= 3; digits++)
            if (k < 10 || digits > 1) padded(digits, k, part[parts++]);
    for (int i = 0; i < (int)(sizeof PART / sizeof PART[0]); i++) strcpy(part[parts++], PART[i]);
    tt_game upos[3];
    play(&upos[0], 1, "");
    play(&upos[1], 1, "5.1 1.5");
    play(&upos[2], 1, WIN);                         /* won: nothing more */
    for (int p = 0; p < 3; p++)
        for (int x = 0; x < (int)(sizeof UAFTER / sizeof UAFTER[0]); x++) {
            for (int i = 0; i < parts; i++)
                for (int j = 0; j < parts; j++, tried++) {
                    snprintf(s, sizeof s, "%.9s.%.9s%s", part[i], part[j], UAFTER[x]);
                    alike &= reads_alike(&upos[p], s);
                }
            for (int i = 0; i < parts; i++, tried++) {  /* no square after it */
                snprintf(s, sizeof s, "%.9s%s", part[i], UAFTER[x]);
                alike &= reads_alike(&upos[p], s);
            }
        }
    printf("tictactoe bounded square: %d texts read alike before and after the bound\n", tried);
    return alike;
}

/* s refused with nothing played; after a move before it, that one alone played, as before */
static int refused(int ultimate, const char *s)
{
    char two[160];
    tt_game g, fresh;
    tt_new(&fresh, ultimate);
    int ok = !play(&g, ultimate, s) && same_game(&g, &fresh);
    snprintf(two, sizeof two, "%s %s", ultimate ? "5.1" : "5", s);
    ok &= !play(&g, ultimate, two) && g.n == 1 && g.move[0] == (ultimate ? 36 : 4);
    if (!ok) printf("tictactoe: \"%s\" not refused as it should be\n", s);
    return ok;
}

static int bounded_refused(void)
{
    static const char *const BIG[] = {"-2147483648", "2147483648", "6442450944", "4294967299", "4294967301",
                                      "-4294967291", "9223372036854775807", "9223372036854775808",
                                      "-9223372036854775809", "18446744073709551621", "12345678901234567890"};
    char s[80], u[160];
    int ok = 1, tried = 0;
    for (int i = 0; i < (int)(sizeof BIG / sizeof BIG[0]); i++, tried += 6) {
        ok &= refused(0, BIG[i]);
        snprintf(u, sizeof u, "%s.5", BIG[i]);
        ok &= refused(1, u);
        snprintf(u, sizeof u, "5.%s", BIG[i]);
        ok &= refused(1, u);
        snprintf(u, sizeof u, "%s.%s", BIG[i], BIG[i]);
        ok &= refused(1, u);
        snprintf(u, sizeof u, "%s 5", BIG[i]);
        ok &= refused(0, u);
        ok &= refused(1, BIG[i]);
    }
    for (int digits = 10; digits <= 62; digits++)   /* 10 to 62 digits, the first not a zero */
        for (int f = 0; f < 3; f++, tried += 3) {
            int at = f == 2;                        /* a sign first */
            if (at) s[0] = '-';
            s[at] = f == 1 ? '1' : '9';
            for (int i = 1; i < digits; i++) s[at + i] = f == 1 ? '0' : '9';
            s[at + digits] = 0;
            ok &= refused(0, s);
            snprintf(u, sizeof u, "%s.1", s);
            ok &= refused(1, u);
            snprintf(u, sizeof u, "1.%s", s);
            ok &= refused(1, u);
        }
    printf("tictactoe bounded square: %d long numbers refused with nothing played\n", tried);
    return ok;
}

/* ---- the notation's round trip: a move read from its text by the shell is taken only when reading it plays one move
 * and history() (tictactoe.c: tt_move_text of that move) writes the same text back. The shell's two readers, script()
 * (a game's moves at its start: tt_script) and tictactoe_show() (the bot's play: in play), history() and the bot's
 * writer (tictactoe_bot.c), copied from tictactoe.c and tictactoe_bot.c (SDL there; the mark's animation left out). */
static int read_show(tt_game *gm, const char *move)
{
    tt_game t = *gm;
    if (tt_status(gm) != TT_PLAY || !tt_script(&t, move) || t.n != gm->n + 1) return 0;
    tt_play(gm, t.move[gm->n]);
    return 1;
}

static int history_of(const tt_game *gm, int i, char *move, int cap)
{
    if (move && i >= 0 && i < gm->n) tt_move_text(gm, i, move, cap);
    return gm->n;
}

static void bot_text(const tt_game *gm, int c, char *move, int cap)
{
    if (gm->ultimate) snprintf(move, (size_t)cap, "%d.%d", c / 9 + 1, c % 9 + 1);
    else snprintf(move, (size_t)cap, "%d", c + 1);
}

/* s read on gm (show: by tictactoe_show, else by script) and judged as the shell does: 1 taken; *played: the moves it
 * played, taken or not (the caller takes them back) */
static int trip(tt_game *gm, int show, const char *s, int *played)
{
    int before = gm->n, took = show ? read_show(gm, s) : tt_script(gm, s);
    char t[64] = "";
    *played = gm->n - before;
    if (took && *played == 1) history_of(gm, before, t, sizeof t);
    return took && *played == 1 && history_of(gm, -1, NULL, 0) == before + 1 && !strcmp(t, s);
}

/* the mark on cell c by its text, the bot's, read by both readers to exactly that move, then taken back */
static int trips_to(tt_game *gm, int c)
{
    char t[4], bt[32];
    tt_game was = *gm, want = *gm;
    if (!tt_play(&want, c)) return 0;
    int len = tt_move_text(&want, gm->n, t, sizeof t);   /* (exactly the room it asks for) */
    bot_text(gm, c, bt, sizeof bt);
    if (len != (gm->ultimate ? 3 : 1) || len != (int)strlen(t) || strcmp(t, bt)) return 0;
    for (int show = 0; show < 2; show++) {
        int played, took = trip(gm, show, t, &played), good = took && same_game(gm, &want);
        while (played-- > 0) tt_undo(gm);
        if (!good || !same_game(gm, &was)) return 0;
    }
    return 1;
}

/* a form the readers take, wholly or in part, or refuse, read by both on gm: 1 when the round trip refuses it,
 * script() played at least `least` moves of it, and gm is as it was once they are taken back */
static int not_taken(tt_game *gm, const char *s, int least)
{
    int all = 1;
    tt_game kept = *gm;
    for (int show = 0; show < 2; show++) {
        int played;
        all &= !trip(gm, show, s, &played) && (show || played >= least);
        while (played-- > 0) tt_undo(gm);
        all &= same_game(gm, &kept);
    }
    if (!all) printf("tictactoe: \"%s\" taken where it should not be\n", s);
    return all;
}

/* at gm, every cell's text read back by both readers: to its mark when it may be made, else refused. 0: one was not */
static int every_cell(tt_game *gm, int *marks)
{
    for (int c = 0; c < tt_cells(gm); c++) {
        char s[32];
        bot_text(gm, c, s, sizeof s);
        if (!tt_legal(gm, c) ? !not_taken(gm, s, 0) : !trips_to(gm, c)) {
            printf("tictactoe round trip: %s move %d cell %d\n", gm->ultimate ? "Ultimate" : "classic", gm->n, c);
            fflush(stdout);
            return 0;
        }
        *marks += tt_legal(gm, c);
    }
    return 1;
}

/* the whole game sent: every move's text played again from the same start, the two readers in turn */
static int sent_whole(const tt_game *gm)
{
    tt_game again;
    tt_new(&again, gm->ultimate);
    int n = history_of(gm, -1, NULL, 0), ok = n == gm->n;
    for (int i = 0; i < n && ok; i++) {
        char t[64] = "";
        int played;
        history_of(gm, i, t, sizeof t);
        ok = trip(&again, i % 2, t, &played);
    }
    return ok && same_game(&again, gm) && tt_status(&again) == tt_status(gm);
}

/* classic: every game there is, from gm on; at every position every cell, at every end the whole game */
static int walk(tt_game *gm, int *positions, int *games, int *marks)
{
    int ok = every_cell(gm, marks);
    (*positions)++;
    if (tt_status(gm) != TT_PLAY) {
        (*games)++;
        return ok && sent_whole(gm);
    }
    for (int c = 0; c < 9 && ok; c++)
        if (tt_play(gm, c)) {
            ok = walk(gm, positions, games, marks);
            tt_undo(gm);
        }
    return ok;
}

static int text_is(const tt_game *gm, int i, const char *want)
{
    char t[4] = "x";
    return tt_move_text(gm, i, t, sizeof t) == (int)strlen(want) && !strcmp(t, want);
}

static void notation(void)
{
    tt_game g;
    char t[8] = "x", big[64];
    int played;

    /* the writer: the square 1 to 9, Ultimate board.square; nothing for a move that is not there, or with less room
     * than "5.1" needs */
    CHECK(play(&g, 0, "5 1 9") && text_is(&g, 0, "5") && text_is(&g, 1, "1") && text_is(&g, 2, "9"));
    t[0] = 'x';
    CHECK(tt_move_text(&g, 0, t, 3) == 0 && !t[0] && tt_move_text(&g, 0, t, 4) == 1 && !strcmp(t, "5"));
    t[0] = 'x';
    CHECK(tt_move_text(&g, 3, t, 4) == 0 && !t[0] && tt_move_text(&g, -1, t, 4) == 0 && !t[0]);
    CHECK(tt_move_text(&g, 0, NULL, 4) == 0 && tt_move_text(&g, 0, t, 0) == 0);
    t[0] = 'x';
    CHECK(tt_move_text(NULL, 0, t, 4) == 0 && !t[0]);
    t[0] = 'x';
    CHECK(history_of(&g, -1, NULL, 0) == 3 && history_of(&g, 3, t, sizeof t) == 3 && t[0] == 'x');
    CHECK(play(&g, 1, "5.1 1.5 5.9") && text_is(&g, 0, "5.1") && text_is(&g, 1, "1.5") && text_is(&g, 2, "5.9"));
    t[0] = 'x';
    CHECK(tt_move_text(&g, 0, t, 3) == 0 && !t[0] && tt_move_text(&g, 2, t, 4) == 3 && !strcmp(t, "5.9"));
    /* a count or a cell forged past the arrays or the board: nothing read past them */
    g.n = TT_CELLS + 3;
    t[0] = 'x';
    CHECK(tt_move_text(&g, TT_CELLS, t, 4) == 0 && !t[0] && tt_move_text(&g, TT_CELLS - 1, t, 4) == 3);
    CHECK(play(&g, 0, "5 1"));
    g.move[1] = 9;
    t[0] = 'x';
    CHECK(tt_move_text(&g, 1, t, 4) == 0 && !t[0] && text_is(&g, 0, "5"));

    /* classic: every game there is, every cell of every position, by both readers; each whole game sent */
    int positions = 0, games = 0, marks = 0;
    tt_new(&g, 0);
    CHECK(walk(&g, &positions, &games, &marks) && g.n == 0);
    printf("tictactoe round trip, classic: %d positions, %d games sent whole, %d marks read back\n", positions, games,
           marks);
    CHECK(positions == 549946 && games == 255168 && marks == positions - 1);

    /* Ultimate (never sent, written all the same): fixed games, every cell of every position */
    const char *fixed[3] = {FULL, WIN, DRAW};  /* the games above; then move (7 n + 3 + 13 k) mod legal */
    int upos = 0, umarks = 0, ugames = 0, uok = 1;
    for (int k = 0; k < 23 && uok; k++, ugames++) {
        tt_game end;
        tt_new(&end, 1);
        if (k < 3) uok = tt_script(&end, fixed[k]);
        tt_new(&g, 1);
        while (uok && (k < 3 ? g.n < end.n : tt_status(&g) == TT_PLAY)) {
            int legal = 0;
            uok = every_cell(&g, &umarks);
            upos++;
            if (k < 3) {
                uok &= tt_play(&g, end.move[g.n]);
                continue;
            }
            for (int c = 0; c < TT_CELLS; c++) legal += tt_legal(&g, c);
            if (!legal) break;                  /* (cannot be: the game goes on only with an open square) */
            int pick = (int)((7u * (unsigned)g.n + 3u + 13u * (unsigned)k) % (unsigned)legal);
            for (int c = 0; c < TT_CELLS; c++)
                if (tt_legal(&g, c) && pick-- == 0) {
                    tt_play(&g, c);
                    break;
                }
        }
        uok = uok && every_cell(&g, &umarks) && sent_whole(&g) && (k >= 3 || same_game(&g, &end));
        upos++;
    }
    printf("tictactoe round trip, Ultimate: %d games, %d positions, %d marks read back\n", ugames, upos, umarks);
    CHECK(uok && ugames == 23 && upos > 23 * 20);

    /* refused: forms the readers take, wholly or in part, written otherwise; what is not a square to mark */
    tt_new(&g, 0);
    CHECK(not_taken(&g, "05", 1) && not_taken(&g, "5a", 1) && not_taken(&g, "5-", 1) && not_taken(&g, "5:", 1) &&
          not_taken(&g, "5-1", 1) && not_taken(&g, "5 1", 2) && not_taken(&g, " 5", 1) && not_taken(&g, "+5", 1) &&
          not_taken(&g, "5 ", 1) && not_taken(&g, "0005", 1) && not_taken(&g, "5.1", 1));
    CHECK(not_taken(&g, "0", 0) && not_taken(&g, "10", 0) && not_taken(&g, "-5", 0) && not_taken(&g, "", 0) &&
          not_taken(&g, "-", 0) && not_taken(&g, "a", 0) && not_taken(&g, "00", 0) && not_taken(&g, "4294967301", 0) &&
          not_taken(&g, "-2147483648", 0) && not_taken(&g, "2147483648", 0) &&
          not_taken(&g, "18446744073709551621", 0));
    big[0] = '9';
    for (int i = 1; i < 62; i++) big[i] = (char)('0' + i % 10);
    big[62] = 0;
    CHECK(not_taken(&g, big, 0));
    big[0] = '-';
    CHECK(not_taken(&g, big, 0));
    CHECK(trip(&g, 0, "5", &played) && not_taken(&g, "5", 0) && trip(&g, 1, "1", &played) && not_taken(&g, "1", 0) &&
          g.n == 2);
    /* the game over: nothing more marked */
    CHECK(play(&g, 0, "1 5 2 6 3") && tt_status(&g) == TT_WIN0);
    int none = 1;
    for (int c = 0; c < 9; c++) {
        char s[32];
        bot_text(&g, c, s, sizeof s);
        none &= not_taken(&g, s, 0);
    }
    CHECK(none);
    /* Ultimate: the same, board.square */
    tt_new(&g, 1);
    CHECK(not_taken(&g, "05.1", 1) && not_taken(&g, "5.01", 1) && not_taken(&g, "5.1x", 1) &&
          not_taken(&g, "5.1 1.5", 2) && not_taken(&g, "5", 0) && not_taken(&g, "5.", 0) && not_taken(&g, "5.0", 0) &&
          not_taken(&g, "5.10", 0) && not_taken(&g, "51", 0) && not_taken(&g, ".1", 0));
    CHECK(trip(&g, 1, "5.1", &played) && not_taken(&g, "2.5", 0) && trip(&g, 0, "1.5", &played) && g.n == 2);
}

int main(void)
{
    tt_game g;

    /* classic: every line wins, for either player; nothing more after a win */
    for (int i = 0; i < 8; i++) {
        const int8_t *l = tt_lines[i];
        uint16_t on = (uint16_t)(1 << l[0] | 1 << l[1] | 1 << l[2]);
        int other[3], k = 0;
        for (int s = 0; s < 9 && k < 3; s++) {  /* the other player's three squares, off the line and not a line */
            if (on >> s & 1) continue;
            int line = 0;
            for (int j = 0; k == 2 && j < 8; j++) {
                uint16_t m = (uint16_t)(1 << tt_lines[j][0] | 1 << tt_lines[j][1] | 1 << tt_lines[j][2]);
                line |= m == (1 << other[0] | 1 << other[1] | 1 << s);
            }
            if (!line) other[k++] = s;
        }
        for (int who = 0; who < 2; who++) {     /* player 1's line: player 0 plays off it first */
            tt_new(&g, 0);
            int ok = !who || tt_play(&g, other[2]);
            for (int j = 0; j < 3; j++) ok &= tt_play(&g, l[j]) && (j == 2 || tt_play(&g, other[j]));
            CHECK(ok && tt_status(&g) == (who ? TT_WIN1 : TT_WIN0) && g.line == on);
            for (int s = 0; s < 9; s++) CHECK(!tt_play(&g, s));
        }
    }
    CHECK(play(&g, 0, "1 5 2 6 3") && tt_status(&g) == TT_WIN0 && g.line == 0x7);
    CHECK(play(&g, 0, "1 2 3 5 9 8") && tt_status(&g) == TT_WIN1 && g.line == (1 << 1 | 1 << 4 | 1 << 7));
    /* two lines at once: both light up */
    CHECK(play(&g, 0, "1 2 3 4 9 6 7 8 5") && tt_status(&g) == TT_WIN0);
    CHECK(g.line == (1 << 0 | 1 << 4 | 1 << 8 | 1 << 2 | 1 << 6));

    /* classic: a taken square, a square off the board; the full board without a line is a draw */
    CHECK(play(&g, 0, "5") && !tt_play(&g, 4) && !tt_play(&g, 9) && !tt_play(&g, -1) && tt_turn(&g) == 1);
    CHECK(play(&g, 0, "1 5 9 2 8 7 3 6 4") && tt_status(&g) == TT_DRAW && !g.line && !tt_play(&g, 0));
    CHECK(!play(&g, 0, "1 1") && !play(&g, 0, "0") && !play(&g, 0, "10"));

    /* the square read bounded: a number past the board refused with nothing played, never cast past int; every
     * number of the board read as before, "05" as 5; whole games read as before */
    tt_game h;
    CHECK(!play(&g, 0, "-2147483648") && g.n == 0 && !play(&g, 0, "2147483648") && g.n == 0);
    CHECK(!play(&g, 0, "12345678901234567890") && g.n == 0 && tt_status(&g) == TT_PLAY);
    CHECK(play(&g, 0, "05") && play(&h, 0, "5") && same_game(&g, &h) && g.n == 1 && g.cell[4] == 0);
    CHECK(play(&g, 1, "05.001") && play(&h, 1, "5.1") && same_game(&g, &h) && g.n == 1 && g.cell[cell(5, 1)] == 0);
    tt_new(&h, 0);
    CHECK(play(&g, 0, "1 5 9 2 8 7 3 6 4") && tt_play(&h, 0) && tt_play(&h, 4) && tt_play(&h, 8) && tt_play(&h, 1));
    CHECK(tt_play(&h, 7) && tt_play(&h, 6) && tt_play(&h, 2) && tt_play(&h, 5) && tt_play(&h, 3) && same_game(&g, &h));
    tt_new(&h, 0);
    CHECK(reads_alike(&h, "1 5 9 2 8 7 3 6 4") && reads_alike(&h, "1 2 3 5 9 8") && reads_alike(&h, "5 1 9"));
    tt_new(&h, 1);
    CHECK(reads_alike(&h, FULL) && reads_alike(&h, WIN) && reads_alike(&h, DRAW));
    CHECK(bounded_alike());
    CHECK(bounded_refused());

    /* Ultimate: the first mark anywhere; then the square sends the other player to the board in the same place */
    tt_new(&g, 1);
    CHECK(tt_target(&g) == -1 && tt_legal(&g, cell(1, 1)) && tt_legal(&g, cell(9, 9)));
    CHECK(tt_play(&g, cell(5, 1)) && tt_target(&g) == 0);
    CHECK(!tt_legal(&g, cell(2, 1)) && !tt_legal(&g, cell(5, 2)));
    CHECK(tt_legal(&g, cell(1, 1)) && tt_legal(&g, cell(1, 9)));
    CHECK(!tt_play(&g, cell(5, 5)) && tt_turn(&g) == 1 && tt_play(&g, cell(1, 5)) && tt_target(&g) == 4);
    CHECK(!play(&g, 1, "5.1 2.5") && !play(&g, 1, "5") && !play(&g, 1, "5.") && !play(&g, 1, "5.0"));

    /* a small board claimed: three in a row in board 5 (its top row); then nobody plays in it */
    CHECK(play(&g, 1, "5.1 1.5 5.2 2.5 5.3") && g.board[4] == 0 && tt_claimed(&g, 0) == 1 && tt_claimed(&g, 1) == 0);
    CHECK(tt_status(&g) == TT_PLAY && !g.line && tt_target(&g) == 2);
    /* sent to the claimed board 5: a free choice of the open boards, but not board 5 */
    CHECK(tt_play(&g, cell(3, 5)) && tt_target(&g) == -1);
    CHECK(!tt_legal(&g, cell(5, 5)) && !tt_legal(&g, cell(5, 9)));
    CHECK(tt_legal(&g, cell(9, 9)) && tt_legal(&g, cell(1, 1)));
    CHECK(tt_play(&g, cell(7, 3)) && tt_target(&g) == 2);

    /* a small board full without a line: nobody's, closed; a move sending there gives a free choice */
    CHECK(play(&g, 1, FULL) && g.board[3] == TT_FULL && tt_claimed(&g, 0) == 0 && tt_claimed(&g, 1) == 0);
    CHECK(tt_status(&g) == TT_PLAY && tt_target(&g) == 5);
    CHECK(tt_play(&g, cell(6, 9)) && tt_target(&g) == 8 && tt_play(&g, cell(9, 4)) && tt_target(&g) == -1);
    CHECK(!tt_legal(&g, cell(4, 1)) && tt_legal(&g, cell(2, 1)) && tt_legal(&g, cell(7, 1)));

    /* the big win: boards 1, 4 and 7 for player 0 (ebony has board 5) */
    CHECK(play(&g, 1, WIN) && tt_status(&g) == TT_WIN0 && g.line == (1 << 0 | 1 << 3 | 1 << 6));
    CHECK(g.board[0] == 0 && g.board[3] == 0 && g.board[6] == 0 && tt_claimed(&g, 0) == 3 && tt_claimed(&g, 1) == 1);
    for (int c = 0; c < TT_CELLS; c++) CHECK(!tt_legal(&g, c));

    /* the big draw: a board still open, but every line of boards has both players' or a full one */
    CHECK(play(&g, 1, DRAW) && tt_status(&g) == TT_DRAW && !g.line);
    int open = 0;
    for (int b = 0; b < 9; b++) open += g.board[b] == TT_OPEN;
    CHECK(open == 1);
    for (int c = 0; c < TT_CELLS; c++) CHECK(!tt_legal(&g, c));
    CHECK(tt_undo(&g) && tt_status(&g) == TT_PLAY);

    /* undo: the win taken back (the board reopens, the line goes), then every mark to the start */
    CHECK(play(&g, 1, WIN) && tt_undo(&g) && tt_status(&g) == TT_PLAY && !g.line && g.board[3] == TT_OPEN);
    CHECK(g.cell[cell(4, 1)] == -1 && tt_turn(&g) == 0 && tt_target(&g) == -1 && tt_play(&g, cell(4, 1)));
    CHECK(tt_status(&g) == TT_WIN0);
    CHECK(play(&g, 1, FULL) && tt_undo(&g) && g.board[3] == TT_OPEN && tt_target(&g) == 3);
    CHECK(play(&g, 1, "5.1 1.5 5.2 2.5 5.3 3.5") && tt_target(&g) == -1 && tt_undo(&g) && tt_target(&g) == 2);
    CHECK(tt_undo(&g) && g.board[4] == TT_OPEN && tt_target(&g) == 4);
    while (tt_undo(&g)) {}
    tt_game fresh;
    tt_new(&fresh, 1);
    CHECK(g.n == 0 && !tt_undo(&g) && tt_target(&g) == -1 && tt_turn(&g) == 0);
    CHECK(!memcmp(g.cell, fresh.cell, sizeof g.cell) && !memcmp(g.board, fresh.board, sizeof g.board));
    CHECK(play(&g, 0, "1 5 9 2 8 7 3 6 4") && tt_undo(&g) && tt_status(&g) == TT_PLAY && tt_play(&g, 3));

    notation();

    printf("tictactoe: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
