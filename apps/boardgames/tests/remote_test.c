/*
 * A seat played on another device: the folder's parsers and files (src/remote.c). The shapes of head and in, each
 * refused case by itself, every byte outside the shared set at every place, the caps and one past them, the files
 * never read or written through a link. Then draughts' notation, as a move from in is checked: two capture routes
 * to one square written apart, each read back to itself (the rules and their writer; no SDL, no screen).
 * MIT licence (LICENSE-MIT).
 */
#define _POSIX_C_SOURCE 200809L                 /* mkdtemp, symlink, mkfifo, ftruncate */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "bots.h"
#include "games/draughts.h"
#include "remote.h"

/* draughts_bot.c's two links to the screen (draughts.c): none here */
const dgame *draughts_live(void)
{
    static dgame g;
    return &g;
}
int draughts_show(const char *move)
{
    (void)move;
    return 0;
}

static int checks, failed;

#define HEAD "v 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n"
#define IN2 "1 0 e2e4\n2 1 e7e5\n"

#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
/* a table's row: its text in the message */
#define CHECK_ROW(c, what) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: %s [%s]\n", __FILE__, __LINE__, #c, what); } } while (0)

static remote_line L[REMOTE_LINES_MAX + 1];
static char big[REMOTE_FILE_MAX + 4096];

/* the bytes copied to a block of exactly len (no NUL after them: a read past the end is the sanitizer's to see) */
static int head_n(const char *s, size_t len, remote_head *h)
{
    char *b = malloc(len ? len : 1);
    memcpy(b, s, len);
    int r = remote_parse_head(b, len, h);
    free(b);
    return r;
}

static int in_n(const char *s, size_t len, int seats, int max, int *bad)
{
    char *b = malloc(len ? len : 1);
    memcpy(b, s, len);
    int r = remote_parse_in(b, len, seats, L, max, bad);
    free(b);
    return r;
}

static int head(const char *s)
{
    remote_head h;
    return head_n(s, strlen(s), &h);
}

/* refused, and *h left all zero */
static int head_refused(const char *s, size_t len)
{
    remote_head h, zero;
    memset(&h, 0x5a, sizeof h);
    memset(&zero, 0, sizeof zero);
    return !head_n(s, len, &h) && !memcmp(&h, &zero, sizeof h);
}

static int in(const char *s, int *bad) { return in_n(s, strlen(s), 2, REMOTE_LINES_MAX, bad); }

/* n lines of moves, seats in turn */
static size_t lines(int n)
{
    size_t k = 0;
    for (int i = 0; i < n; i++) k += (size_t)sprintf(big + k, "%d %d e2e4\n", i + 1, i % 2);
    return k;
}

/* n lines of the longest move (63 characters) */
static size_t long_lines(int n)
{
    size_t k = 0;
    for (int i = 0; i < n; i++) {
        k += (size_t)sprintf(big + k, "%d %d ", i + 1, i % 2);
        memset(big + k, 'a', REMOTE_MOVE_MAX);
        k += REMOTE_MOVE_MAX;
        big[k++] = '\n';
    }
    return k;
}

static void put(const char *path, const char *s)
{
    FILE *f = fopen(path, "wb");
    if (f) fputs(s, f), fclose(f);
}

static void put_n(const char *path, const char *s, size_t n)
{
    FILE *f = fopen(path, "wb");
    if (f) fwrite(s, 1, n, f), fclose(f);
}

/* a file of exactly size bytes (sparse: never written) */
static int sized(const char *path, off_t size)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return 0;
    int ok = ftruncate(fd, size) == 0;
    return close(fd) == 0 && ok;
}

static int in_set(int c)
{
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == ':' || c == '-' || c == '@' || c == 'N' ||
           c == 'B' || c == 'R' || c == 'Q' || c == 'P';
}

static int shared(int c) { return (c >= 0x20 && c <= 0x7e) || c == '\n'; }

static void parsers(void)
{
    int bad;
    remote_head h;
    /* the folder's name, the move's shape */
    CHECK(remote_name_ok("0123456789abcdef", 16));
    CHECK(!remote_name_ok("0123456789abcde", 15) && !remote_name_ok("0123456789abcdefa", 17));
    CHECK(!remote_name_ok("0123456789ABCDEF", 16) && !remote_name_ok("0123456789abcde-", 16));
    CHECK(remote_move_ok("e2e4", 4) && remote_move_ok("N@f3", 4) && remote_move_ok("26x37x48", 8));
    CHECK(remote_move_ok("c3:e5:g3", 8) && remote_move_ok("32-28", 5));
    CHECK(!remote_move_ok("@f3", 3) && !remote_move_ok("", 0) && !remote_move_ok("e2 e4", 5));
    CHECK(!remote_move_ok("Ke1", 3) && !remote_move_ok("e2e4\r", 5) && !remote_move_ok("e2\te4", 5));
    memset(big, 'a', 64);
    CHECK(remote_move_ok(big, 63) && !remote_move_ok(big, 64));

    /* head: the six lines, in order, nothing else */
    CHECK(remote_parse_head(HEAD, strlen(HEAD), &h) && !strcmp(h.game, "chess") && h.variant == 0 && h.seats == 2 &&
          h.here == 1 && h.seed == 7);
    CHECK(head("v 1\ngame draughts\nvariant 7\nseats 2\nlocal 0\nseed 4294967295\n"));
    CHECK(!head("v 1\ngame draughts\nvariant 8\nseats 2\nlocal 0\nseed 0\n"));
    CHECK(head("v 1\ngame chess\nvariant 8\nseats 2\nlocal 0\nseed 0\n"));
    CHECK(!head("v 1\ngame chess\nvariant 9\nseats 2\nlocal 0\nseed 0\n"));
    CHECK(!head("v 1\ngame chess\nvariant 0\nseats 2\nlocal 0\nseed 4294967296\n"));
    CHECK(!head("v 1\ngame chess\nvariant 0\nseats 2\nlocal 0\nseed 7"));          /* no final LF */
    CHECK(!head("v 1\ngame chess\nvariant 0\nseats 2\nlocal 0\nseed 7\n\n"));      /* a line more */
    CHECK(!head("v 1\r\ngame chess\nvariant 0\nseats 2\nlocal 0\nseed 7\n"));
    CHECK(!head("v 1\ngame chess\nseats 2\nvariant 0\nlocal 0\nseed 7\n"));       /* out of order */
    CHECK(!head("v 2\ngame chess\nvariant 0\nseats 2\nlocal 0\nseed 7\n"));
    CHECK(!head("v 1\ngame go\nvariant 0\nseats 2\nlocal 0\nseed 7\n"));
    CHECK(!head("v 1\ngame chess\nvariant 00\nseats 2\nlocal 0\nseed 7\n"));
    CHECK(!head("v 1\ngame chess\nvariant +1\nseats 2\nlocal 0\nseed 7\n"));
    CHECK(!head("v 1\ngame chess\nvariant 0\nseats 3\nlocal 0\nseed 7\n"));
    CHECK(!head("v 1\ngame chess\nvariant 0\nseats 2\nlocal 2\nseed 7\n"));
    CHECK(!head("v 1\ngame chess\nvariant  0\nseats 2\nlocal 0\nseed 7\n"));
    CHECK(!head("v 1\ngame chess\nvariant 0 \nseats 2\nlocal 0\nseed 7\n"));
    CHECK(!head("v 1\ngame chess\nvariant 0\nseats 2\nlocal 0\nseed 00000000007\n"));
    CHECK(!remote_parse_head("v 1\0game chess\n", 15, &h) && !h.game[0]);
    memset(big, ' ', 2000);
    memcpy(big, HEAD, strlen(HEAD));
    CHECK(!remote_parse_head(big, REMOTE_HEAD_MAX + 1, &h));

    /* in: n from 1 with no gap, seats in turn, a move's shape, LF-ended lines */
    CHECK(in("", &bad) == 0 && bad == 0);
    CHECK(in("1 0 e2e4\n2 1 e7e5\n3 0 g1f3\n", &bad) == 3 && L[2].n == 3 && L[2].seat == 0 && !strcmp(L[2].move, "g1f3"));
    CHECK(in("1 0 e2e4\n2 1 e7e5", &bad) < 0 && bad == 2);
    CHECK(in("1 0 e2e4\n\n", &bad) < 0 && bad == 2);
    CHECK(in("1 0 e2e4\n3 1 e7e5\n", &bad) < 0 && bad == 2);
    CHECK(in("1 0 e2e4\n1 1 e7e5\n", &bad) < 0 && bad == 2);
    CHECK(in("1 0 e2e4\n2 0 e7e5\n", &bad) < 0 && bad == 2);
    CHECK(in("1 2 e2e4\n", &bad) < 0 && bad == 1);
    CHECK(in("01 0 e2e4\n", &bad) < 0 && in("+1 0 e2e4\n", &bad) < 0 && in("1  0 e2e4\n", &bad) < 0);
    CHECK(in(" 1 0 e2e4\n", &bad) < 0 && in("1 0 e2e4 \n", &bad) < 0 && in("1 0 e2e4\r\n", &bad) < 0);
    CHECK(in("1\t0 e2e4\n", &bad) < 0 && in("1 0 e2\xc3\xa9" "4\n", &bad) < 0 && in("end 1\n", &bad) < 0);
    CHECK(in("1 0 e2e4\nbroken 2\n", &bad) < 0 && bad == 2);
    CHECK(in("00000000001 0 e2e4\n", &bad) < 0 && in("1 0 @f3\n", &bad) < 0);
    CHECK(remote_parse_in("1 0 e2e4\n\0", 10, 2, L, REMOTE_LINES_MAX, &bad) < 0 && bad == 2);
    size_t n = lines(REMOTE_LINES_MAX);
    CHECK(remote_parse_in(big, n, 2, L, REMOTE_LINES_MAX, &bad) == REMOTE_LINES_MAX);
    n = lines(REMOTE_LINES_MAX + 1);
    CHECK(remote_parse_in(big, n, 2, L, REMOTE_LINES_MAX + 1, &bad) < 0 && bad == REMOTE_LINES_MAX + 1);
    CHECK(remote_parse_in(big, REMOTE_FILE_MAX + 1, 2, L, REMOTE_LINES_MAX, &bad) < 0 && bad == 0);
}

/* ---- the hostile table (remote.h's rules): head -------------------------------------------------------------------- */
static const char *const head_bad[] = {
    "",                                                                         /* empty */
    "v 1\n",                                                                    /* not six lines */
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal 1\n",                           /* five: no seed */
    HEAD "x 1\n",                                                               /* seven: a key more */
    HEAD "seed 7\n",                                                            /* seed twice */
    "v 1\nv 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",              /* v twice */
    "game chess\nv 1\nvariant 0\nseats 2\nlocal 1\nseed 7\n",                   /* out of order */
    "v 1\ngame chess\nvariant 0\nseats 2\nseed 7\nlocal 1\n",
    "\nv 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",                 /* an empty line, first */
    "v 1\n\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",                 /* an empty line, inside */
    " v 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",                  /* spaces: leading, trailing, two */
    "v 1\ngame chess \nvariant 0\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame  chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",
    "v  1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame chess\nvariant 0\nseats  2\nlocal 1\nseed 7\n",
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal  1\nseed 7\n",
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed  7\n",
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7 \n",
    "v1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",                   /* no space */
    "V 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",                   /* the keys exactly */
    "v 1\nGame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",
    "v=1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",
    "v:1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame chess\nvariants 0\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame chess\nvariant 0\nseat 2\nlocal 1\nseed 7\n",
    "v 0\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",                  /* the version */
    "v 01\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",
    "v +1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",
    "v 10\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",
    "v \ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame Chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",                  /* the game */
    "v 1\ngame chesss\nvariant 0\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame ches\nvariant 0\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame draught\nvariant 0\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame ../x\nvariant 0\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame \nvariant 0\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame mines\nvariant 0\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame chess\nvariant -1\nseats 2\nlocal 1\nseed 7\n",                /* the variant */
    "v 1\ngame chess\nvariant -0\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame chess\nvariant 01\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame chess\nvariant 10\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame chess\nvariant 00000000000\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame chess\nvariant \nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame chess\nvariant 1.0\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame chess\nvariant 0x1\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame chess\nvariant 1e0\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame draughts\nvariant 8\nseats 2\nlocal 1\nseed 7\n",
    "v 1\ngame chess\nvariant 0\nseats 1\nlocal 0\nseed 7\n",                  /* the seats */
    "v 1\ngame chess\nvariant 0\nseats 0\nlocal 0\nseed 7\n",
    "v 1\ngame chess\nvariant 0\nseats 02\nlocal 1\nseed 7\n",
    "v 1\ngame chess\nvariant 0\nseats +2\nlocal 1\nseed 7\n",
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal -1\nseed 7\n",                 /* the local seat, out of range */
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal 01\nseed 7\n",
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal +0\nseed 7\n",
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal 00\nseed 7\n",
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal \nseed 7\n",
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal 9\nseed 7\n",
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 99999999999\n",       /* the seed: 11 digits */
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 9999999999\n",        /* 10 digits, past 2^32 - 1 */
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed -1\n",
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed +7\n",
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 07\n",
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed \n",
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 0x7\n",
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 1e3\n",
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed\n",
    "v 1\r\ngame chess\r\nvariant 0\r\nseats 2\r\nlocal 1\r\nseed 7\r\n",     /* CR LF */
    "v 1\rgame chess\rvariant 0\rseats 2\rlocal 1\rseed 7\r",                 /* CR only */
    "v 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7",                   /* no final LF */
    "v 1\ngame\tchess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",                /* a tab */
    "v 1\ngame ch\xc3\xa9ss\nvariant 0\nseats 2\nlocal 1\nseed 7\n",           /* UTF-8 */
    "\xef\xbb\xbfv 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n",      /* a byte order mark */
};

static void head_table(void)
{
    char what[96];
    for (size_t i = 0; i < sizeof head_bad / sizeof head_bad[0]; i++) {
        snprintf(what, sizeof what, "head row %zu", i);
        CHECK_ROW(head_refused(head_bad[i], strlen(head_bad[i])), what);
    }
    /* a NUL inside, a byte after the last LF */
    const char nul[] = "v 1\ngame chess\0\nvariant 0\nseats 2\nlocal 1\nseed 7\n";
    CHECK(head_refused(nul, sizeof nul - 1));
    char tail[sizeof HEAD + 1];
    memcpy(tail, HEAD, strlen(HEAD));
    tail[strlen(HEAD)] = 0;
    CHECK(head_refused(tail, strlen(HEAD) + 1));
    tail[strlen(HEAD)] = ' ';
    CHECK(head_refused(tail, strlen(HEAD) + 1));
    /* the accepted edges: each value at its least and most */
    remote_head h;
    const char *edge = "v 1\ngame chess\nvariant 8\nseats 2\nlocal 0\nseed 0\n";
    CHECK(head_n(edge, strlen(edge), &h) && h.variant == 8 && h.here == 0 && h.seed == 0);
    edge = "v 1\ngame draughts\nvariant 0\nseats 2\nlocal 1\nseed 4294967295\n";
    CHECK(head_n(edge, strlen(edge), &h) && !strcmp(h.game, "draughts") && h.variant == 0 && h.here == 1 &&
          h.seed == 4294967295u);
    /* over 1 KiB: refused whatever it holds; a head of exactly 1 KiB is refused for its shape, never cut to it */
    memset(big, 'a', REMOTE_HEAD_MAX + 8);
    memcpy(big, HEAD, strlen(HEAD));
    CHECK(head_refused(big, REMOTE_HEAD_MAX) && head_refused(big, REMOTE_HEAD_MAX + 1));
    CHECK(!remote_parse_head(NULL, 0, &h));

    /* every byte outside 0x20..0x7E and LF, put at every place of a good head (and after its last LF): refused */
    size_t hl = strlen(HEAD);
    char b[sizeof HEAD + 1];
    for (int c = 0; c < 256; c++) {
        if (shared(c)) continue;
        int all = 1;
        for (size_t at = 0; at <= hl; at++) {
            memcpy(b, HEAD, at);
            b[at] = (char)c;
            memcpy(b + at + 1, HEAD + at, hl - at);
            all &= head_refused(b, hl + 1);
        }
        /* and in place of each LF */
        for (size_t at = 0; at < hl; at++) {
            if (HEAD[at] != '\n') continue;
            memcpy(b, HEAD, hl);
            b[at] = (char)c;
            all &= head_refused(b, hl);
        }
        snprintf(what, sizeof what, "head byte 0x%02x", c);
        CHECK_ROW(all, what);
    }
}

/* ---- the head's games: only remote.c's table, each to its highest variant ---------------------------------------- */
static int head_of(const char *game, int variant, remote_head *h)
{
    char b[256];
    int k = snprintf(b, sizeof b, "v 1\ngame %s\nvariant %d\nseats 2\nlocal 0\nseed 7\n", game, variant);
    return k > 0 && (size_t)k < sizeof b && head_n(b, (size_t)k, h);
}

static void head_games(void)
{
    static const struct { const char *id; int highest; } table[] = {
        {"chess", 8}, {"draughts", 7}, {"fourrow", 0}, {"xiangqi", 0}, {"makruk", 0}, {"janggi", 0},
        {"breakthrough", 0}, {"hex", 2}, {"baghchal", 0}, {"jungle", 0}, {"surakarta", 0}, {"tafl", 2},
        {"rithmomachia", 2}, {"spread", 3}, {"konane", 2}, {"ygame", 2}, {"alquerque", 0}, {"foxgeese", 0},
        {"lasca", 0}, {"morris", 2}, {"fanorona", 0}, {"marblepush", 2}, {"halma", 0}, {"nim", 3},
        {"mancala", 0}, {"tictactoe", 0}, {"gomoku", 1}, {"havannah", 3},
    };
    /* games with history() that are not on the table; games without it; ids near one on it; an empty id; 16
     * characters */
    static const char *off[] = {
        "reversi", "backgammon", "hearts", "hanoi", "Fourrow", "fourrow ", " fourrow", "FOURROW", "fourro",
        "fourrows", "Hex", "hex ", "he", "hexx", "breakthroug", "breakthroughs", "chess draughts", "", "go",
        "abcdefghijklmnop", "breakthrough1234", "breakthrough12345", "Tafl", "tafl ", " tafl", "taf",
        "tafls", "hnefatafl", "y", "Ygame", "ygam", "baghcha", "Jungle", "surakart", "rithmomachi",
        "rithmomachias", "spread ", "konane1", "chess960", "Morris", "morris ", "fox", "marble", "Lasca",
        "foxgeese ", "alquerqu", "fanoronas", "marblepush1", "Halma", "halma ", "nim1", "marienbad", "accordion",
        "Mancala", "oware", "kalah", "gomoku ", "ringandfork",
    };
    char what[96];
    remote_head h;
    for (size_t i = 0; i < sizeof table / sizeof table[0]; i++) {
        int all = 1;
        for (int v = 0; v <= table[i].highest; v++)
            all &= head_of(table[i].id, v, &h) && !strcmp(h.game, table[i].id) && h.variant == v;
        all &= !head_of(table[i].id, table[i].highest + 1, &h) && !h.game[0] && !h.variant;
        all &= !head_of(table[i].id, 10, &h);
        snprintf(what, sizeof what, "%s: variants 0..%d taken, %d refused", table[i].id, table[i].highest,
                 table[i].highest + 1);
        CHECK_ROW(all, what);
    }
    for (size_t i = 0; i < sizeof off / sizeof off[0]; i++) {
        snprintf(what, sizeof what, "game '%s' refused", off[i]);
        CHECK_ROW(!head_of(off[i], 0, &h) && !h.game[0], what);
    }
    /* the variants whose moves cannot be sent: Kalah's extra turn, Ultimate's "5.1", six in a row's two stones a turn
     * and renju after it; Ring and Fork's 4, past its last */
    CHECK(!head_of("mancala", 1, &h) && !head_of("tictactoe", 1, &h) && !head_of("gomoku", 2, &h) &&
          !head_of("gomoku", 3, &h) && !head_of("havannah", 4, &h));
    /* an id on the table with a byte after it inside the line, a NUL or a byte outside ASCII */
    const char nul[] = "v 1\ngame hex\0\nvariant 0\nseats 2\nlocal 1\nseed 7\n";
    CHECK(head_refused(nul, sizeof nul - 1));
    CHECK(!head_of("hex\xc3\xa9", 0, &h) && !head_of("fourrow\t", 0, &h));
}

/* ---- the hostile table: in (the first line refused: bad) --------------------------------------------------------- */
static const struct { const char *s; int bad; } in_bad[] = {
    {"\n", 1},                                                  /* an empty line */
    {"1 0 e2e4\n\n2 1 e7e5\n", 2},
    {"1 0 e2e4\n2 1 e7e5", 2},                                  /* no final LF */
    {"1 0 e2e4", 1},
    {"1 0 e2e4\n2 1  e7e5\n", 2},                               /* two spaces */
    {"1 0 e2e4\n2  1 e7e5\n", 2},
    {" 1 0 e2e4\n", 1},                                         /* leading, trailing */
    {"1 0 e2e4 \n", 1},
    {"1 0 e2e4\n+2 1 e7e5\n", 2},                               /* a sign */
    {"1 0 e2e4\n-2 1 e7e5\n", 2},
    {"1 +0 e2e4\n", 1},
    {"1 -0 e2e4\n", 1},
    {"1 0 e2e4\n02 1 e7e5\n", 2},                               /* a leading zero */
    {"1 00 e2e4\n", 1},
    {"1 0 e2e4\n2 01 e7e5\n", 2},
    {"00000000001 0 e2e4\n", 1},                                /* 11 digits */
    {"10000000000 0 e2e4\n", 1},
    {"1 00000000000 e2e4\n", 1},
    {"4294967297 0 e2e4\n", 1},                                 /* 10 digits, past every range */
    {"0 0 e2e4\n", 1},                                          /* n from 1 */
    {"1 0 e2e4\n3 0 g1f3\n", 2},                                /* a gap */
    {"1 0 e2e4\n2 1 e7e5\n4 1 g1f3\n", 3},
    {"1 0 e2e4\n1 0 e2e4\n", 2},                                /* a repeat */
    {"1 0 e2e4\n2 1 e7e5\n2 1 e7e5\n", 3},
    {"2 1 e7e5\n", 1},                                          /* not from 1 */
    {"1 2 e2e4\n", 1},                                          /* a seat out of range */
    {"1 9 e2e4\n", 1},
    {"1 1 e2e4\n", 1},                                          /* a seat not its turn */
    {"1 0 e2e4\n2 0 e7e5\n", 2},
    {"1 a e2e4\n", 1},
    {"a 0 e2e4\n", 1},
    {"1 0\n", 1},                                               /* no move */
    {"1 0 \n", 1},
    {"1\n", 1},
    {"1 0 e2e4 e7e5\n", 1},                                     /* two moves */
    {"1 0 @f3\n", 1},                                           /* @ first */
    {"1 0 @\n", 1},
    {"1 0 E2E4\n", 1},                                          /* outside the move's set */
    {"1 0 Ke1\n", 1},
    {"1 0 e8=Q\n", 1},
    {"1 0 Nf3+\n", 1},
    {"1 0 e2e4#\n", 1},
    {"1 0 e2.e4\n", 1},
    {"1 0 e2_e4\n", 1},
    {"1 0 e2,e4\n", 1},
    {"1 0 e2/e4\n", 1},
    {"1 0 e2\\e4\n", 1},
    {"1 0 \"e2e4\"\n", 1},
    {"1 0 'e2e4'\n", 1},
    {"1 0 e2e4\r\n", 1},                                        /* CR */
    {"1 0 e2e4\r2 1 e7e5\r", 1},
    {"1\t0 e2e4\n", 1},                                         /* tab */
    {"1 0 e2\te4\n", 1},
    {"1 0 e2\xc3\xa9" "4\n", 1},                                /* UTF-8 */
    {"\xef\xbb\xbf" "1 0 e2e4\n", 1},
    {"end 1\n", 1},                                             /* out's lines are not in's */
    {"1 0 e2e4\nend 0\n", 2},
    {"broken 0\n", 1},
    {"1 0 e2e4\nbroken 2\n", 2},
};

static void in_table(void)
{
    char what[128];
    int bad;
    for (size_t i = 0; i < sizeof in_bad / sizeof in_bad[0]; i++) {
        bad = -7;
        int r = in_n(in_bad[i].s, strlen(in_bad[i].s), 2, REMOTE_LINES_MAX, &bad);
        snprintf(what, sizeof what, "in row %zu: bad %d, wanted %d", i, bad, in_bad[i].bad);
        CHECK_ROW(r < 0 && bad == in_bad[i].bad, what);
    }
    /* a NUL inside a move, inside a number, after the last LF */
    const char n1[] = "1 0 e2\0e4\n", n2[] = "1\0 0 e2e4\n", n3[] = "1 0 e2e4\n\0";
    CHECK(in_n(n1, sizeof n1 - 1, 2, REMOTE_LINES_MAX, &bad) < 0 && bad == 1);
    CHECK(in_n(n2, sizeof n2 - 1, 2, REMOTE_LINES_MAX, &bad) < 0 && bad == 1);
    CHECK(in_n(n3, sizeof n3 - 1, 2, REMOTE_LINES_MAX, &bad) < 0 && bad == 2);
    /* the lines before the one refused are filled; nothing after it */
    CHECK(in("1 0 e2e4\n2 1 e7e5\n3 1 g1f3\n", &bad) < 0 && bad == 3 && L[0].n == 1 && !strcmp(L[0].move, "e2e4") &&
          L[1].n == 2 && L[1].seat == 1 && !strcmp(L[1].move, "e7e5"));
    /* the move: 63 characters taken, 64 refused (line 2), @ inside taken */
    size_t k = (size_t)sprintf(big, "1 0 ");
    memset(big + k, 'a', 63);
    k += 63;
    big[k++] = '\n';
    CHECK(in_n(big, k, 2, REMOTE_LINES_MAX, &bad) == 1 && strlen(L[0].move) == 63);
    k += (size_t)sprintf(big + k, "2 1 ");
    memset(big + k, 'b', 64);
    k += 64;
    big[k++] = '\n';
    CHECK(in_n(big, k, 2, REMOTE_LINES_MAX, &bad) < 0 && bad == 2);
    CHECK(in("1 0 P@e4\n2 1 26x37x48\n3 0 c3:e5:g3\n4 1 a7a8Q\n", &bad) == 4 && bad == 0);
    /* the seats: one (every line seat 0), two; none, three refused as a whole */
    CHECK(in_n("1 0 a\n2 0 b\n", 12, 1, REMOTE_LINES_MAX, &bad) == 2);
    CHECK(in_n("1 0 a\n2 1 b\n", 12, 1, REMOTE_LINES_MAX, &bad) < 0 && bad == 2);
    CHECK(in_n("1 0 a\n", 6, 0, REMOTE_LINES_MAX, &bad) < 0 && bad == 0);
    CHECK(in_n("1 0 a\n", 6, 3, REMOTE_LINES_MAX, &bad) < 0 && bad == 0);
    /* the caller's room: one line past it refused at that line */
    CHECK(in_n("1 0 a\n2 1 b\n3 0 c\n", 18, 2, 2, &bad) < 0 && bad == 3);
    CHECK(remote_parse_in(NULL, 0, 2, L, REMOTE_LINES_MAX, &bad) < 0);
    CHECK(remote_parse_in("", 0, 2, L, REMOTE_LINES_MAX, NULL) == 0);   /* (no bad asked for) */

    /* the caps: 2048 lines of the longest move (the largest in: about 145 KB) taken; a 2049th line refused at 2049,
     * as the shell asks (room for 2048); 160 KiB + 1 refused as a whole; 160 KiB is not refused for its size */
    k = long_lines(REMOTE_LINES_MAX);
    CHECK(k <= REMOTE_FILE_MAX && in_n(big, k, 2, REMOTE_LINES_MAX, &bad) == REMOTE_LINES_MAX && bad == 0);
    k = lines(REMOTE_LINES_MAX + 1);
    CHECK(in_n(big, k, 2, REMOTE_LINES_MAX, &bad) < 0 && bad == REMOTE_LINES_MAX + 1);
    k = long_lines(REMOTE_LINES_MAX + 1);
    CHECK(in_n(big, k, 2, REMOTE_LINES_MAX, &bad) < 0 && bad == REMOTE_LINES_MAX + 1);
    k = long_lines(REMOTE_LINES_MAX);
    memset(big + k, 'a', sizeof big - k);
    CHECK(in_n(big, REMOTE_FILE_MAX + 1, 2, REMOTE_LINES_MAX, &bad) < 0 && bad == 0);
    CHECK(in_n(big, REMOTE_FILE_MAX, 2, REMOTE_LINES_MAX, &bad) < 0 && bad == REMOTE_LINES_MAX + 1);

    /* every byte outside 0x20..0x7E and LF, put at every place of a good in: refused at the line it is in */
    const char *base = IN2;
    size_t bl = strlen(base);
    char b[64];
    for (int c = 0; c < 256; c++) {
        if (shared(c)) continue;
        int all = 1;
        for (size_t at = 0; at <= bl; at++) {
            memcpy(b, base, at);
            b[at] = (char)c;
            memcpy(b + at + 1, base + at, bl - at);
            int want = 1;
            for (size_t j = 0; j < at; j++) want += base[j] == '\n';
            all &= in_n(b, bl + 1, 2, REMOTE_LINES_MAX, &bad) < 0 && bad == want;
        }
        snprintf(what, sizeof what, "in byte 0x%02x", c);
        CHECK_ROW(all, what);
    }
}

/* ---- the move's shape and the folder's name: every byte ----------------------------------------------------------- */
static void shapes(void)
{
    char m[4] = "e", what[64];
    int first = 1, later = 1;
    for (int c = 0; c < 256; c++) {
        m[0] = (char)c;
        first &= remote_move_ok(m, 1) == (in_set(c) && c != '@');
        m[0] = 'e';
        m[1] = (char)c;
        later &= remote_move_ok(m, 2) == in_set(c);
    }
    CHECK(first);
    CHECK(later);
    CHECK(!remote_move_ok(NULL, 4));
    char name[17] = "0123456789abcdef";
    int names = 1;
    for (int c = 0; c < 256; c++) {
        name[7] = (char)c;
        names &= remote_name_ok(name, 16) == ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'));
    }
    CHECK(names);
    static const char *const bad_names[] = {
        "", ".", "..", "../x", "0123456789abcde\n", "0123456789abcde/", "/123456789abcdef", "0123456789abcde.",
        "%2e%2e%2e%2e%2e%2e", "0123456789abcd\xc3\xa9", "0123456789abcde ", " 123456789abcdef", "0123456789abcde\\",
        "0123456789abcdeG",
    };
    for (size_t i = 0; i < sizeof bad_names / sizeof bad_names[0]; i++) {
        snprintf(what, sizeof what, "name row %zu", i);
        CHECK_ROW(!remote_name_ok(bad_names[i], strlen(bad_names[i])), what);
    }
    CHECK(!remote_name_ok("0123456\0" "89abcdef", 16) && !remote_name_ok(NULL, 16));
    CHECK(remote_name_ok("zzzzzzzzzzzzzzzz", 16) && remote_name_ok("0000000000000000", 16));
}

/* ---- the files: a folder by its name, never a link; plain files only; never more than the cap -------------------- */
static void files(void)
{
    remote_head h;
    char base[] = "/tmp/remote_test_XXXXXX", dir[96], p[160], q[160];
    CHECK(mkdtemp(base) != NULL);
    snprintf(dir, sizeof dir, "%s/0123456789abcdef", base);
    CHECK(mkdir(dir, 0700) == 0);
    snprintf(p, sizeof p, "%s/0123456789abcdeX", base);
    CHECK(mkdir(p, 0700) == 0 && remote_dir_open(p) < 0);
    snprintf(p, sizeof p, "%s/aaaaaaaaaaaaaaaa", base);
    CHECK(symlink(dir, p) == 0 && remote_dir_open(p) < 0);
    /* the folder: a plain file of a good name, a trailing slash, no path; relative to here */
    snprintf(p, sizeof p, "%s/bbbbbbbbbbbbbbbb", base);
    put(p, "x");
    CHECK(remote_dir_open(p) < 0);
    snprintf(p, sizeof p, "%s/", dir);
    CHECK(remote_dir_open(p) < 0 && remote_dir_open(NULL) < 0 && remote_dir_open("") < 0);
    snprintf(p, sizeof p, "%s/.", dir);
    CHECK(remote_dir_open(p) < 0);
    char here[256];
    if (getcwd(here, sizeof here) && chdir(base) == 0) {
        int r = remote_dir_open("0123456789abcdef");
        CHECK(r >= 0);
        if (r >= 0) close(r);
        CHECK(chdir(here) == 0);
    }
    int d = remote_dir_open(dir);
    CHECK(d >= 0);
    char b[REMOTE_HEAD_MAX + 1];
    CHECK(remote_size(d, "head") == -1 && remote_read(d, "head", b, sizeof b) == -1);
    snprintf(p, sizeof p, "%s/head", dir);
    put(p, HEAD);
    CHECK(remote_size(d, "head") == (long)strlen(HEAD));
    CHECK(remote_read(d, "head", b, sizeof b) == (long)strlen(HEAD) && remote_parse_head(b, strlen(b), &h));
    CHECK(remote_read(d, "head", b, strlen(HEAD)) == -2);                       /* one byte over: refused, not cut */
    CHECK(remote_read(d, "head", b, strlen(HEAD) + 1) == (long)strlen(HEAD));
    snprintf(p, sizeof p, "%s/in", dir);
    CHECK(symlink("head", p) == 0 && remote_size(d, "in") == -2 && remote_read(d, "in", b, sizeof b) == -2);
    snprintf(p, sizeof p, "%s/fifo", dir);
    CHECK(mkfifo(p, 0600) == 0 && remote_read(d, "fifo", b, sizeof b) == -2 && !remote_append(d, "fifo", "1 0 e2e4"));
    CHECK(remote_size(d, "fifo") == -2);
    CHECK(remote_read(d, "../0123456789abcdef/head", b, sizeof b) == -2);
    snprintf(p, sizeof p, "%s/out", dir);
    CHECK(remote_append(d, "out", "2 1 e7e5") && remote_append(d, "out", "end 1"));
    CHECK(remote_read(d, "out", b, sizeof b) == 15 && !strcmp(b, "2 1 e7e5\nend 1\n"));
    CHECK(!remote_append(d, "out", "") && !remote_append(d, "out", "a\nb") && !remote_append(d, "out", "a\tb"));
    CHECK(!remote_append(d, "out", "\xc3\xa9"));
    CHECK(!remote_append(d, "out", "a\x7f") && !remote_append(d, "out", "a\x1f") && !remote_append(d, "out", "a\r"));
    CHECK(!remote_append(d, "out", NULL));
    CHECK(remote_read(d, "out", b, sizeof b) == 15);                            /* the refused lines: nothing */
    memset(big, 'a', REMOTE_LINE_MAX + 1);
    big[REMOTE_LINE_MAX + 1] = 0;
    CHECK(!remote_append(d, "out", big));
    big[REMOTE_LINE_MAX] = 0;
    CHECK(remote_append(d, "out", big));
    put(p, "1 0 e2e4");                                                          /* a last line not whole */
    CHECK(!remote_append(d, "out", "end 0"));
    size_t n = lines(REMOTE_LINES_MAX - 1);
    big[n] = 0;
    put(p, big);
    CHECK(remote_append(d, "out", "end 0") && !remote_append(d, "out", "end 0"));   /* the 2048th line, then none */
    snprintf(p, sizeof p, "%s/link", dir);
    CHECK(symlink("nowhere", p) == 0 && !remote_append(d, "link", "end 0"));
    snprintf(p, sizeof p, "%s/nowhere", dir);
    CHECK(access(p, F_OK) != 0);                                                 /* nothing made through the link */

    /* a link in place of head and of out, to a plain file: never read, never written through; its target unchanged */
    snprintf(q, sizeof q, "%s/target", base);
    put(q, HEAD);
    snprintf(p, sizeof p, "%s/head", dir);
    unlink(p);
    CHECK(symlink(q, p) == 0 && remote_size(d, "head") == -2 && remote_read(d, "head", b, sizeof b) == -2);
    snprintf(p, sizeof p, "%s/out", dir);
    unlink(p);
    CHECK(symlink(q, p) == 0 && remote_size(d, "out") == -2 && !remote_append(d, "out", "2 1 e7e5"));
    FILE *f = fopen(q, "rb");
    size_t got = f ? fread(b, 1, sizeof b - 1, f) : 0;
    if (f) fclose(f);
    b[got] = 0;
    CHECK(!strcmp(b, HEAD));
    unlink(p);
    /* a folder in place of a file */
    snprintf(p, sizeof p, "%s/head", dir);
    unlink(p);
    CHECK(mkdir(p, 0700) == 0 && remote_size(d, "head") == -2 && remote_read(d, "head", b, sizeof b) == -2);
    CHECK(!remote_append(d, "head", "x"));
    rmdir(p);
    /* names: none, the folder itself, its parent, a path */
    CHECK(remote_size(d, "") == -2 && remote_size(d, "a/b") == -2 && remote_size(d, ".") == -2);
    CHECK(remote_size(d, "..") == -2 && remote_size(-1, "in") == -2 && remote_size(d, NULL) == -2);
    CHECK(remote_read(d, "", b, sizeof b) == -2 && remote_read(d, ".", b, sizeof b) == -2);
    CHECK(remote_read(d, "..", b, sizeof b) == -2 && remote_read(-1, "in", b, sizeof b) == -2);
    CHECK(!remote_append(d, "", "x") && !remote_append(d, ".", "x") && !remote_append(d, "..", "x"));
    CHECK(!remote_append(d, "a/b", "x") && !remote_append(-1, "out2", "x"));
    /* the reader's room: none, past the cap + 1, no buffer */
    CHECK(remote_read(d, "fifo", b, 0) == -2 && remote_read(d, "fifo", NULL, 8) == -2);
    static char room[REMOTE_FILE_MAX + 2];
    snprintf(p, sizeof p, "%s/in", dir);
    unlink(p);
    /* head over 1 KiB (as the shell reads it: room for 1 KiB), and exactly 1 KiB */
    snprintf(p, sizeof p, "%s/head", dir);
    memset(big, 'a', REMOTE_HEAD_MAX + 1);
    put_n(p, big, REMOTE_HEAD_MAX + 1);
    CHECK(remote_read(d, "head", b, sizeof b) == -2);
    put_n(p, big, REMOTE_HEAD_MAX);
    CHECK(remote_read(d, "head", b, sizeof b) == REMOTE_HEAD_MAX);
    /* in: 160 KiB read whole; one byte more refused (its size first: never read); a huge sparse file the same */
    snprintf(p, sizeof p, "%s/in", dir);
    CHECK(sized(p, REMOTE_FILE_MAX));
    CHECK(remote_size(d, "in") == REMOTE_FILE_MAX && remote_read(d, "in", room, REMOTE_FILE_MAX + 1) == REMOTE_FILE_MAX);
    CHECK(remote_read(d, "in", room, REMOTE_FILE_MAX + 2) == -2);               /* (no room past the cap + 1) */
    CHECK(sized(p, REMOTE_FILE_MAX + 1));
    CHECK(remote_size(d, "in") == REMOTE_FILE_MAX + 1 && remote_read(d, "in", room, REMOTE_FILE_MAX + 1) == -2);
    CHECK(sized(p, (off_t)1 << 30));
    CHECK(remote_size(d, "in") == REMOTE_FILE_MAX + 1 && remote_read(d, "in", room, REMOTE_FILE_MAX + 1) == -2);
    unlink(p);
    /* out at its byte cap: a line that ends exactly at 160 KiB taken, then none; a file already past it: none */
    snprintf(p, sizeof p, "%s/out", dir);
    n = 0;
    for (int i = 0; i < 1638; i++) memset(big + n, 'a', 99), big[n + 99] = '\n', n += 100;
    memset(big + n, 'a', 33), big[n + 33] = '\n', n += 34;                       /* 160 KiB less "end 0\n" */
    put_n(p, big, n);
    CHECK(n + 6 == REMOTE_FILE_MAX && remote_append(d, "out", "end 0") && remote_size(d, "out") == REMOTE_FILE_MAX);
    CHECK(!remote_append(d, "out", "x") && remote_size(d, "out") == REMOTE_FILE_MAX);
    put_n(p, big, n);
    CHECK(!remote_append(d, "out", "end 00"));                                   /* one byte past */
    CHECK(sized(p, REMOTE_FILE_MAX + 1) && !remote_append(d, "out", "x"));
    close(d);

    const char *gone[] = {"head", "in", "fifo", "out", "link"};
    for (int i = 0; i < 5; i++) snprintf(p, sizeof p, "%s/%s", dir, gone[i]), unlink(p);
    rmdir(dir);
    snprintf(p, sizeof p, "%s/aaaaaaaaaaaaaaaa", base), unlink(p);
    snprintf(p, sizeof p, "%s/bbbbbbbbbbbbbbbb", base), unlink(p);
    snprintf(p, sizeof p, "%s/0123456789abcdeX", base), rmdir(p);
    unlink(q);
    rmdir(base);
}

/* ---- draughts: two routes to one square (history() writes a move by dgb_write(); script() and draughts_show() read
 * it by dr_parse()) ------------------------------------------------------------------------------------------------- */
static dmove DM[DR_MAX_MOVES];

/* the square at x, y in the variant's notation, after s */
static void sq_at(int v, int x, int y, char *s)
{
    int q = y * dr_size(v) + x, k = (int)strlen(s), num = dr_number(v, q);
    if (num > 0) sprintf(s + k, "%s%d", k ? " " : "", num);
    else sprintf(s + k, "%s%c%d", k ? " " : "", 'a' + x, y + 1);
}

/* the legal moves of the position that share their start and their end square with another: each pair written apart,
 * each text a move's shape, read back whole to its own move, written again the same; the start-and-end form read to
 * one of them (the lenient form the shell's round trip refuses: never either text). The pairs, or -1: one failed. */
static int routes(int v, const char *mine, const char *theirs, int *nlegal)
{
    dpos p;
    if (!dr_setup(&p, v, 0, mine, theirs)) return -1;
    int n = dr_legal(&p, v, DM), pairs = 0;
    *nlegal = n;
    char a[BOT_MOVE_CAP], b[BOT_MOVE_CAP], c[BOT_MOVE_CAP], s[BOT_MOVE_CAP];
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++) {
            const dmove *x = &DM[i], *y = &DM[j];
            if (x->from != y->from || x->path[x->n - 1] != y->path[y->n - 1]) continue;
            pairs++;
            dgb_write(v, x, a, sizeof a);
            dgb_write(v, y, b, sizeof b);
            if (!strcmp(a, b)) return -1;
            const char *t[2] = {a, b};
            int at[2] = {i, j};
            for (int k = 0; k < 2; k++) {
                int used = -1, r = dr_parse(DM, n, v, t[k], &used);
                if (!remote_move_ok(t[k], strlen(t[k])) || r != at[k] || used != (int)strlen(t[k])) return -1;
                dgb_write(v, &DM[r], c, sizeof c);
                if (strcmp(c, t[k])) return -1;
            }
            /* "from<sep>end": taken by the reader, never the text written */
            size_t f = strcspn(a, "-x:");
            snprintf(s, sizeof s, "%.*s%c%s", (int)f, a, a[f], strrchr(a, a[f]) + 1);
            int used = -1, r = dr_parse(DM, n, v, s, &used);
            if (r != i && r != j) return -1;
            if (!strcmp(s, a) || !strcmp(s, b)) return -1;
        }
    return pairs;
}

static void draughts_routes(void)
{
    char mine[64], theirs[64];
    int n;
    /* English: a man on (2, 0) takes forward only, two men by either side of a square of four, landing on (2, 4) */
    mine[0] = theirs[0] = 0;
    sq_at(DR_ENGLISH, 2, 0, mine);
    sq_at(DR_ENGLISH, 1, 1, theirs), sq_at(DR_ENGLISH, 3, 1, theirs);
    sq_at(DR_ENGLISH, 1, 3, theirs), sq_at(DR_ENGLISH, 3, 3, theirs);
    int r = routes(DR_ENGLISH, mine, theirs, &n);
    printf("draughts English: '%s' against '%s': %d legal, %d pairs to one square\n", mine, theirs, n, r);
    CHECK(n == 2 && r == 1);
    /* international and Russian: the same square of four, taken backwards too: round it either way, back to the start */
    mine[0] = theirs[0] = 0;
    sq_at(DR_INTERNATIONAL, 2, 0, mine);
    sq_at(DR_INTERNATIONAL, 1, 1, theirs), sq_at(DR_INTERNATIONAL, 3, 1, theirs);
    sq_at(DR_INTERNATIONAL, 1, 3, theirs), sq_at(DR_INTERNATIONAL, 3, 3, theirs);
    r = routes(DR_INTERNATIONAL, mine, theirs, &n);
    printf("draughts international: '%s' against '%s': %d legal, %d pairs to one square\n", mine, theirs, n, r);
    CHECK(n == 2 && r == 1);
    mine[0] = theirs[0] = 0;
    sq_at(DR_RUSSIAN, 2, 0, mine);
    sq_at(DR_RUSSIAN, 1, 1, theirs), sq_at(DR_RUSSIAN, 3, 1, theirs);
    sq_at(DR_RUSSIAN, 1, 3, theirs), sq_at(DR_RUSSIAN, 3, 3, theirs);
    r = routes(DR_RUSSIAN, mine, theirs, &n);
    printf("draughts Russian: '%s' against '%s': %d legal, %d pairs to one square\n", mine, theirs, n, r);
    CHECK(n == 2 && r == 1);
}

/* ---- room after a move's text: a game's reader may look up to two bytes past the terminator (rithmomachia's script()
 * on a text ending in a lone square, spread's one byte); in the line slot those bytes are zeros, whatever the slot
 * held before, at the first slot and the last (the readers' side: tests/rithmomachia_test.c, tests/spread_test.c) */
static int zeros_after(const remote_line *l, const char *text)
{
    size_t n = strlen(text);
    if (strcmp(l->move, text)) return 0;
    for (size_t i = n; i < sizeof l->move; i++)
        if (l->move[i]) return 0;
    return 1;
}

static void room(void)
{
    static const char *const texts[] = {
        "c4d5c13d12f4e5f13e12d5c6d12c11e5f6e12f11c6d7c11d10f6e7d10e11h16",   /* rithmomachia: 12 moves, a square */
        "a1b1a7b7a1a2a7a6a1b2a7b6b1c1b7c7b2c2b6c6c1d1c7d7c2d2c6d6d1e1a1b",   /* spread: 15 moves, a cell, a letter */
        "a1b1a7b7a1a2a7a6a1b2a7b6b1c1b7c7b2c2b6c6c1d1c7d7c2d2c6d6d1e1a1",    /* spread: 15 moves, a cell */
    };
    int bad, last = REMOTE_LINES_MAX - 1;
    CHECK(sizeof L[0].move == (size_t)REMOTE_MOVE_MAX + 3);
    for (size_t i = 0; i < sizeof texts / sizeof texts[0]; i++) {
        CHECK(strlen(texts[i]) + 1 >= (size_t)REMOTE_MOVE_MAX && strlen(texts[i]) <= (size_t)REMOTE_MOVE_MAX);
        CHECK(remote_move_ok(texts[i], strlen(texts[i])));
        memset(L, 0xff, sizeof L);
        size_t k = (size_t)sprintf(big, "1 0 %s\n", texts[i]);
        CHECK(in_n(big, k, 2, REMOTE_LINES_MAX, &bad) == 1 && zeros_after(&L[0], texts[i]));
        memset(L, 0xff, sizeof L);
        k = lines(last);
        k += (size_t)sprintf(big + k, "%d %d %s\n", last + 1, last % 2, texts[i]);
        CHECK(in_n(big, k, 2, REMOTE_LINES_MAX, &bad) == REMOTE_LINES_MAX && zeros_after(&L[last], texts[i]) &&
              zeros_after(&L[0], "e2e4"));
    }
}

int main(void)
{
    parsers();
    head_table();
    head_games();
    in_table();
    shapes();
    files();
    draughts_routes();
    room();
    printf("remote: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
