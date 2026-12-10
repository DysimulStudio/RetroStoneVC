/*
 * Mancala: the rules' test (src/games/mancala_rules.c). Oware: the sowing, the skip of the pit sown, chain captures,
 * the grand slam, the duty to feed, the ends (more than 24, no move, a repeated position). Kalah: the store and the
 * extra turn, the capture opposite, the other's store passed by, the sweep at the end, a draw. No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/mancala.h"

static int checks, failed;
static mc_game g;
static mc_move m;

#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

/* a position to start from: the 12 pits, the 2 stores, the player to move */
static void setup(int variant, const int *seeds, int turn)
{
    mc_new(&g, variant);
    for (int i = 0; i < MC_SLOTS; i++) g.pos[0].seeds[i] = (uint8_t)seeds[i];
    g.pos[0].turn = (uint8_t)turn;
}

/* plays "3 9 4" (pits 1-12) from where the game is; 0: a move was refused */
static int play(const char *s)
{
    for (char *end; *s; s = end) {
        long p = strtol(s, &end, 10);
        if (end == s) break;
        if (!mc_play(&g, (int)p - 1, &m)) return 0;
    }
    return 1;
}

static int at(int slot) { return mc_now(&g)->seeds[slot]; }

/* ---- the notation's round trip: a move read from its text by the shell is taken only when reading it plays one move
 * and history() (mancala.c: mc_move_text of that move) writes the same text back. The shell's two readers, script()
 * (a game's moves at its start) and mancala_show() (the bot's play: in play), history() and the bot's writer
 * (mancala_bot.c), copied from mancala.c and mancala_bot.c (SDL there; the sowing's animation left out). */
static int read_script(mc_game *gm, const char *s)
{
    for (char *end; *s; s = end) {
        long p = strtol(s, &end, 10);
        if (end == s) break;
        if (p < 1 || p > MC_PITS || !mc_legal(gm, (int)p - 1)) return 0;
        mc_play(gm, (int)p - 1, NULL);
    }
    return 1;
}

static int read_show(mc_game *gm, const char *move)
{
    char *end;
    long p = strtol(move, &end, 10);
    if (end == move || *end || p < 1 || p > MC_PITS || !mc_legal(gm, (int)p - 1)) return 0;
    mc_play(gm, (int)p - 1, NULL);
    return 1;
}

static int history_of(const mc_game *gm, int i, char *move, int cap)
{
    if (move && i >= 0 && i < gm->n) mc_move_text(gm, i, move, cap);
    return gm->n;
}

static void bot_text(int pit, char *move, int cap) { snprintf(move, (size_t)cap, "%d", pit + 1); }

static mc_game game, again, was, want, kept;  /* (each some 17 kB: not on the stack) */

/* the same moves from the same start to the same position (what lies past the last move aside) */
static int same_game(const mc_game *a, const mc_game *b)
{
    return a->variant == b->variant && a->n == b->n && !memcmp(a->move, b->move, (size_t)a->n) &&
           !memcmp(a->pos, b->pos, sizeof a->pos[0] * (size_t)(a->n + 1));
}

/* s read on gm (show: by mancala_show, else by script) and judged as the shell does: 1 taken; *played: the moves it
 * played, taken or not (the caller takes them back) */
static int trip(mc_game *gm, int show, const char *s, int *played)
{
    int before = gm->n, took = show ? read_show(gm, s) : read_script(gm, s);
    char t[64] = "";
    *played = gm->n - before;
    if (took && *played == 1) history_of(gm, before, t, sizeof t);
    return took && *played == 1 && history_of(gm, -1, NULL, 0) == before + 1 && !strcmp(t, s);
}

/* the sowing of `pit` by its text, the bot's, read by both readers to exactly that move, then taken back */
static int trips_to(mc_game *gm, int pit)
{
    char t[3], bt[16];
    was = *gm;
    want = *gm;
    if (!mc_play(&want, pit, NULL)) return 0;
    int len = mc_move_text(&want, gm->n, t, sizeof t);   /* (exactly the room it asks for) */
    bot_text(pit, bt, sizeof bt);
    if (len < 1 || len > 2 || len != (int)strlen(t) || strcmp(t, bt)) return 0;
    for (int show = 0; show < 2; show++) {
        int played, took = trip(gm, show, t, &played), good = took && same_game(gm, &want);
        while (played-- > 0) mc_undo(gm);
        if (!good || !same_game(gm, &was)) return 0;
    }
    return 1;
}

/* a form the readers take, wholly or in part, or refuse, read by both on gm: 1 when the round trip refuses it,
 * script() played at least `least` moves of it, and gm is as it was once they are taken back */
static int refused(mc_game *gm, const char *s, int least)
{
    int all = 1;
    kept = *gm;
    for (int show = 0; show < 2; show++) {
        int played;
        all &= !trip(gm, show, s, &played) && (show || played >= least);
        while (played-- > 0) mc_undo(gm);
        all &= same_game(gm, &kept);
    }
    if (!all) printf("mancala: \"%s\" not refused as it should be\n", s);
    return all;
}

/* fixed games of `variant` from seeds 1..seeds, move (7 * n + 3 + 13 * seed) mod the legal count; at every position
 * every pit's text read back by both readers, to its sowing when it may be sown, else refused; then the whole game
 * played again from its texts. The sowings checked, or -1; *seen: the pits written, a bit each */
static int round_trips(int variant, int seeds, int *positions, int *moves, int *seen, int *longest)
{
    int checked = 0;
    for (int seed = 1; seed <= seeds; seed++) {
        mc_new(&game, variant);
        while (mc_status(&game) == MC_PLAY) {
            int legal = 0;
            (*positions)++;
            for (int pit = 0; pit < MC_PITS; pit++) {
                char s[16];
                bot_text(pit, s, sizeof s);
                if (!mc_legal(&game, pit)) {
                    if (!refused(&game, s, 0)) return -1;
                    continue;
                }
                if (!trips_to(&game, pit)) {
                    printf("mancala round trip: variant %d seed %d move %d pit %d\n", variant, seed, game.n, pit + 1);
                    fflush(stdout);
                    return -1;
                }
                legal++;
                checked += 2;
                *seen |= 1 << pit;
                if ((int)strlen(s) > *longest) *longest = (int)strlen(s);
            }
            if (!legal) return -1;              /* (a player with no move has ended the game) */
            int k = (int)((7u * (unsigned)game.n + 3u + 13u * (unsigned)seed) % (unsigned)legal);
            for (int pit = 0; pit < MC_PITS; pit++)
                if (mc_legal(&game, pit) && k-- == 0) {
                    mc_play(&game, pit, NULL);
                    break;
                }
        }
        *moves += game.n;
        /* the whole game sent: every move's text played again from the same start, the two readers in turn */
        mc_new(&again, variant);
        int n = history_of(&game, -1, NULL, 0), ok = n == game.n;
        for (int i = 0; i < n && ok; i++) {
            char t[64] = "";
            int played;
            history_of(&game, i, t, sizeof t);
            ok = trip(&again, i % 2, t, &played);
        }
        if (!ok || !same_game(&again, &game) || mc_status(&again) != mc_status(&game)) return -1;
    }
    return checked;
}

static int text_is(const mc_game *gm, int i, const char *want_text)
{
    char t[3] = "x";
    return mc_move_text(gm, i, t, sizeof t) == (int)strlen(want_text) && !strcmp(t, want_text);
}

static void notation(void)
{
    char t[8] = "x", big[64];

    /* the writer: the pit sown, 1 to 12; nothing for a move that is not there, or with less room than "12" needs */
    mc_new(&game, MC_OWARE);
    CHECK(read_script(&game, "3 9 4 12 1 7") && game.n == 6);
    CHECK(text_is(&game, 0, "3") && text_is(&game, 1, "9") && text_is(&game, 2, "4") && text_is(&game, 3, "12") &&
          text_is(&game, 4, "1") && text_is(&game, 5, "7"));
    t[0] = 'x';
    CHECK(mc_move_text(&game, 0, t, 2) == 0 && !t[0] && mc_move_text(&game, 3, t, 2) == 0 && !t[0]);
    t[0] = 'x';
    CHECK(mc_move_text(&game, 6, t, 3) == 0 && !t[0] && mc_move_text(&game, -1, t, 3) == 0 && !t[0]);
    CHECK(mc_move_text(&game, 0, NULL, 3) == 0 && mc_move_text(&game, 0, t, 0) == 0);
    t[0] = 'x';
    CHECK(mc_move_text(NULL, 0, t, 3) == 0 && !t[0]);
    t[0] = 'x';
    CHECK(history_of(&game, -1, NULL, 0) == 6 && history_of(&game, 6, t, sizeof t) == 6 && t[0] == 'x');
    /* a count or a pit forged past the arrays: nothing read past them */
    game.n = MC_MAX + 5;
    t[0] = 'x';
    CHECK(mc_move_text(&game, MC_MAX, t, 3) == 0 && !t[0] && mc_move_text(&game, MC_MAX - 1, t, 3) > 0);
    game.n = 6;
    game.move[2] = MC_PITS;
    t[0] = 'x';
    CHECK(mc_move_text(&game, 2, t, 3) == 0 && !t[0] && text_is(&game, 3, "12"));

    /* every pit of every position of fixed games, both games, by both readers; the whole games sent */
    for (int v = 0; v < 2; v++) {
        int positions = 0, moves = 0, seen = 0, longest = 0;
        int sowings = round_trips(v, 40, &positions, &moves, &seen, &longest);
        printf("mancala round trip, %s: %d games, %d moves, %d positions, %d sowings read back, the longest %d "
               "characters\n", v ? "Kalah" : "Oware", 40, moves, positions, sowings, longest);
        CHECK(sowings > 0 && positions > 100 && seen == 0xfff && longest == 2);
    }

    /* refused: forms the readers take, wholly or in part, written otherwise; what is not a pit that may be sown */
    mc_new(&game, MC_OWARE);
    CHECK(refused(&game, "03", 1) && refused(&game, "3a", 1) && refused(&game, "3-", 1) && refused(&game, "3:", 1) &&
          refused(&game, "3-4", 1) && refused(&game, "3 9", 2) && refused(&game, " 3", 1) && refused(&game, "+3", 1) &&
          refused(&game, "3 ", 1) && refused(&game, "0003", 1));
    CHECK(refused(&game, "0", 0) && refused(&game, "13", 0) && refused(&game, "-3", 0) && refused(&game, "7", 0) &&
          refused(&game, "", 0) && refused(&game, "-", 0) && refused(&game, "a", 0) && refused(&game, "00", 0) &&
          refused(&game, "4294967299", 0) && refused(&game, "-2147483648", 0) && refused(&game, "2147483648", 0) &&
          refused(&game, "4294967296", 0) && refused(&game, "18446744073709551619", 0));
    big[0] = '9';
    for (int i = 1; i < 62; i++) big[i] = (char)('0' + i % 10);
    big[62] = 0;
    CHECK(refused(&game, big, 0));
    big[0] = '-';
    CHECK(refused(&game, big, 0));
    int played;
    CHECK(trip(&game, 0, "3", &played) && trip(&game, 1, "9", &played) && refused(&game, "3", 0) &&
          refused(&game, "9", 0) && trip(&game, 0, "4", &played) && trip(&game, 1, "12", &played) &&
          text_is(&game, 3, "12") && game.n == 4);
    /* the duty to feed: a pit that does not feed a player with no seed */
    setup(MC_OWARE, (const int[]){2, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 20, 23}, 0);
    CHECK(refused(&g, "1", 0) && trip(&g, 1, "5", &played));
    /* the game over: nothing more sown */
    setup(MC_OWARE, (const int[]){0, 0, 0, 0, 0, 1, 1, 0, 0, 4, 4, 4, 23, 7}, 0);
    CHECK(trip(&g, 0, "6", &played) && mc_status(&g) == MC_WIN0);
    int none = 1;
    for (int pit = 0; pit < MC_PITS; pit++) {
        char s[16];
        bot_text(pit, s, sizeof s);
        none &= refused(&g, s, 0);
    }
    CHECK(none);
}

int main(void)
{
    /* ---- Oware ---- */
    mc_new(&g, MC_OWARE);
    CHECK(mc_turn(&g) == 0 && mc_status(&g) == MC_PLAY && mc_legal(&g, 0) && !mc_legal(&g, 6));
    CHECK(play("1") && at(0) == 0 && at(1) == 5 && at(4) == 5 && at(5) == 4 && mc_turn(&g) == 1);
    CHECK(m.n == 4 && m.to[0] == 1 && m.to[3] == 4 && m.ntake == 0);
    CHECK(!mc_play(&g, 0, NULL) && play("12") && at(0) == 1 && at(3) == 6 && mc_turn(&g) == 0);
    CHECK(mc_undo(&g) && mc_undo(&g) && !mc_undo(&g) && at(0) == 4 && mc_turn(&g) == 0);

    /* 12 seeds or more pass by their pit: the 12th lands in the next one */
    setup(MC_OWARE, (const int[]){12, 1, 1, 1, 1, 1, 4, 4, 4, 4, 4, 4, 3, 4}, 0);
    CHECK(play("1") && at(0) == 0 && m.to[10] == 11 && m.to[11] == 1 && at(1) == 3);

    /* the last seed makes 3, the pits before it 2 and 3: all three taken; a 4 stops the chain */
    setup(MC_OWARE, (const int[]){0, 0, 0, 0, 0, 3, 1, 2, 1, 0, 4, 0, 0, 0}, 0);
    CHECK(play("6") && m.ntake == 3 && m.take[0].pit == 8 && m.take[2].pit == 6 && at(MC_STORE) == 7);
    CHECK(at(6) == 0 && at(7) == 0 && at(8) == 0 && at(10) == 4 && mc_turn(&g) == 1);
    setup(MC_OWARE, (const int[]){0, 0, 0, 0, 0, 3, 1, 3, 1, 0, 4, 0, 0, 0}, 0);
    CHECK(play("6") && m.ntake == 1 && m.take[0].pit == 8 && at(MC_STORE) == 2 && at(7) == 4 && at(6) == 2);

    /* the grand slam: it would take every seed the other player has, so it takes none */
    setup(MC_OWARE, (const int[]){4, 0, 0, 0, 0, 2, 1, 1, 0, 0, 0, 0, 0, 0}, 0);
    CHECK(play("6") && m.grand_slam && m.ntake == 0 && at(6) == 2 && at(7) == 2 && at(MC_STORE) == 0);

    /* the other player has no seed: only a move that gives them some */
    setup(MC_OWARE, (const int[]){2, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 20, 23}, 0);
    CHECK(!mc_legal(&g, 0) && mc_legal(&g, 4) && !play("1") && play("5") && at(6) == 1 && at(7) == 1);

    /* more than 24 wins at once (the seeds left stay on the board) */
    setup(MC_OWARE, (const int[]){0, 0, 0, 0, 0, 1, 1, 0, 0, 4, 4, 4, 23, 7}, 0);
    CHECK(play("6") && mc_status(&g) == MC_WIN0 && at(MC_STORE) == 25 && at(9) == 4 && !mc_any(&g));

    /* no move: the grand slam leaves ivory 2 seeds that cannot reach ebony, each side's seeds go to its player:
     * 24 each, a draw */
    setup(MC_OWARE, (const int[]){1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 22, 24}, 1);
    CHECK(play("12") && m.grand_slam && mc_status(&g) == MC_DRAW && m.ntake == 1 && m.take[0].sweep);
    CHECK(at(0) == 0 && at(MC_STORE) == 24 && at(MC_STORE + 1) == 24);

    /* the same position again: two seeds go once round the board, ebony must feed ivory on the way; then each
     * player takes their side's seed */
    setup(MC_OWARE, (const int[]){0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 22, 24}, 0);
    CHECK(play("6") && !mc_legal(&g, 6) && mc_legal(&g, 11));
    CHECK(play("12 1 7 2 8 3 9 4 10") && mc_status(&g) == MC_PLAY);
    CHECK(play("5 11") && mc_status(&g) == MC_WIN1 && at(MC_STORE) == 23 && at(MC_STORE + 1) == 25 && g.n == 12);
    CHECK(mc_undo(&g) && mc_status(&g) == MC_PLAY && at(10) == 1);

    /* ---- Kalah ---- */
    mc_new(&g, MC_KALAH);
    CHECK(play("3") && m.again && at(MC_STORE) == 1 && at(5) == 5 && mc_turn(&g) == 0);
    CHECK(play("1") && !m.again && at(4) == 6 && mc_turn(&g) == 1);
    CHECK(play("9") && m.to[3] == MC_STORE + 1 && m.again && mc_turn(&g) == 1);

    /* past the other player's store */
    setup(MC_KALAH, (const int[]){1, 1, 0, 0, 0, 9, 4, 4, 4, 4, 4, 4, 5, 9}, 0);
    CHECK(play("6") && m.to[0] == MC_STORE && m.to[6] == 11 && m.to[7] == 0 && m.to[8] == 1);
    CHECK(at(MC_STORE + 1) == 9 && at(0) == 2 && mc_turn(&g) == 1);

    /* the last seed in an empty pit of the sower's: it and the pit opposite to the store; opposite empty: nothing */
    setup(MC_KALAH, (const int[]){1, 0, 2, 0, 0, 0, 3, 3, 3, 3, 5, 3, 10, 12}, 0);
    CHECK(play("1") && m.ntake == 2 && m.take[0].pit == 10 && m.take[1].pit == 1 && at(MC_STORE) == 16);
    CHECK(at(1) == 0 && at(10) == 0 && mc_turn(&g) == 1);
    setup(MC_KALAH, (const int[]){1, 0, 2, 0, 0, 0, 3, 3, 3, 3, 0, 3, 10, 20}, 0);
    CHECK(play("1") && m.ntake == 0 && at(1) == 1 && at(MC_STORE) == 10);

    /* Kalah sows the emptied pit too: 13 seeds go round (12 pits and the store) and the last lands back in it,
     * empty, so it takes the pit opposite */
    setup(MC_KALAH, (const int[]){13, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 0, 28}, 0);
    CHECK(play("1") && m.to[12] == 0 && m.ntake == 2 && m.take[0].pit == 11 && at(MC_STORE) == 1 + 3 + 1);
    CHECK(at(0) == 0 && at(11) == 0 && mc_turn(&g) == 1);

    /* a row empty: the other player takes the rest; here 24 each, a draw */
    setup(MC_KALAH, (const int[]){0, 0, 0, 0, 0, 1, 2, 0, 5, 0, 1, 0, 23, 16}, 0);
    CHECK(play("6") && m.again && m.ntake == 3 && m.take[0].sweep && m.take[0].store == MC_STORE + 1);
    CHECK(mc_status(&g) == MC_DRAW && at(MC_STORE) == 24 && at(MC_STORE + 1) == 24 && !mc_any(&g));
    CHECK(mc_undo(&g) && mc_status(&g) == MC_PLAY && at(5) == 1);

    /* a whole game of first moves, both variants: the seeds are all still there */
    for (int v = 0; v < 2; v++) {
        mc_new(&g, v);
        while (mc_status(&g) == MC_PLAY) {
            int p = 0;
            while (!mc_legal(&g, p)) p++;
            mc_play(&g, p, NULL);
        }
        int sum = 0;
        for (int i = 0; i < MC_SLOTS; i++) sum += at(i);
        CHECK(sum == MC_SEEDS && g.n < MC_MAX);
    }

    notation();

    printf("mancala: %d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
