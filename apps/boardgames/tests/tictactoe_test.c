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

    printf("tictactoe: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
