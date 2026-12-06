/*
 * A seat played on another device: the folder's parsers and files (src/remote.c). The shapes of head and in, each
 * refused case by itself, the caps, the files never read through a link. No SDL, no game.
 * MIT licence (LICENSE-MIT).
 */
#define _POSIX_C_SOURCE 200809L                 /* mkdtemp, symlink, mkfifo */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "remote.h"

static int checks, failed;

#define HEAD "v 1\ngame chess\nvariant 0\nseats 2\nlocal 1\nseed 7\n"

#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static remote_line L[REMOTE_LINES_MAX + 1];
static char big[REMOTE_FILE_MAX + 4096];

static int head(const char *s)
{
    remote_head h;
    return remote_parse_head(s, strlen(s), &h);
}

static int in(const char *s, int *bad) { return remote_parse_in(s, strlen(s), 2, L, REMOTE_LINES_MAX, bad); }

/* n lines of moves, seats in turn */
static size_t lines(int n)
{
    size_t k = 0;
    for (int i = 0; i < n; i++) k += (size_t)sprintf(big + k, "%d %d e2e4\n", i + 1, i % 2);
    return k;
}

static void put(const char *path, const char *s)
{
    FILE *f = fopen(path, "wb");
    if (f) fputs(s, f), fclose(f);
}

int main(void)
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

    /* the files: a folder by its name, never a link; plain files only; never more than the cap */
    char base[] = "/tmp/remote_test_XXXXXX", dir[96], p[160];
    CHECK(mkdtemp(base) != NULL);
    snprintf(dir, sizeof dir, "%s/0123456789abcdef", base);
    CHECK(mkdir(dir, 0700) == 0);
    snprintf(p, sizeof p, "%s/0123456789abcdeX", base);
    CHECK(mkdir(p, 0700) == 0 && remote_dir_open(p) < 0);
    snprintf(p, sizeof p, "%s/aaaaaaaaaaaaaaaa", base);
    CHECK(symlink(dir, p) == 0 && remote_dir_open(p) < 0);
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
    CHECK(remote_read(d, "../0123456789abcdef/head", b, sizeof b) == -2);
    snprintf(p, sizeof p, "%s/out", dir);
    CHECK(remote_append(d, "out", "2 1 e7e5") && remote_append(d, "out", "end 1"));
    CHECK(remote_read(d, "out", b, sizeof b) == 15 && !strcmp(b, "2 1 e7e5\nend 1\n"));
    CHECK(!remote_append(d, "out", "") && !remote_append(d, "out", "a\nb") && !remote_append(d, "out", "a\tb"));
    CHECK(!remote_append(d, "out", "\xc3\xa9"));
    memset(big, 'a', REMOTE_LINE_MAX + 1);
    big[REMOTE_LINE_MAX + 1] = 0;
    CHECK(!remote_append(d, "out", big));
    big[REMOTE_LINE_MAX] = 0;
    CHECK(remote_append(d, "out", big));
    put(p, "1 0 e2e4");                                                          /* a last line not whole */
    CHECK(!remote_append(d, "out", "end 0"));
    n = lines(REMOTE_LINES_MAX - 1);
    big[n] = 0;
    put(p, big);
    CHECK(remote_append(d, "out", "end 0") && !remote_append(d, "out", "end 0"));   /* the 2048th line, then none */
    snprintf(p, sizeof p, "%s/link", dir);
    CHECK(symlink("nowhere", p) == 0 && !remote_append(d, "link", "end 0"));
    snprintf(p, sizeof p, "%s/nowhere", dir);
    CHECK(access(p, F_OK) != 0);                                                 /* nothing made through the link */
    close(d);
    const char *gone[] = {"head", "in", "fifo", "out", "link"};
    for (int i = 0; i < 5; i++) snprintf(p, sizeof p, "%s/%s", dir, gone[i]), unlink(p);
    rmdir(dir);
    snprintf(p, sizeof p, "%s/aaaaaaaaaaaaaaaa", base), unlink(p);
    snprintf(p, sizeof p, "%s/0123456789abcdeX", base), rmdir(p);
    rmdir(base);

    printf("remote: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
