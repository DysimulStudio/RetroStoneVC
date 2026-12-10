/*
 * A seat played on another device: the folder's files read and written strictly (remote.h). No SDL.
 * MIT licence (LICENSE-MIT).
 */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L                 /* openat, fstatat, O_NOFOLLOW, O_CLOEXEC, fsync */
#endif
#include "remote.h"

#include <string.h>
#ifndef _WIN32
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

/* ---- the parsers: bytes only ------------------------------------------------------------------------------------- */
int remote_name_ok(const char *s, size_t len)
{
    if (!s || len != REMOTE_NAME_LEN) return 0;
    for (size_t i = 0; i < len; i++)
        if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9'))) return 0;
    return 1;
}

int remote_move_ok(const char *s, size_t len)
{
    if (!s || len < 1 || len > REMOTE_MOVE_MAX) return 0;
    for (size_t i = 0; i < len; i++) {
        char c = s[i];
        int ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == ':' || c == '-' || c == 'N' || c == 'B' ||
                 c == 'R' || c == 'Q' || c == 'P' || (c == '@' && i > 0);   /* (never first: a deal's marker) */
        if (!ok) return 0;
    }
    return 1;
}

/* s[0..len) is a number: "0" or [1-9][0-9]*, at most 10 digits, at most max */
static int number(const char *s, size_t len, uint64_t max, uint64_t *v)
{
    uint64_t x = 0;
    if (len < 1 || len > 10 || (len > 1 && s[0] == '0')) return 0;
    for (size_t i = 0; i < len; i++) {
        if (s[i] < '0' || s[i] > '9') return 0;
        x = x * 10 + (uint64_t)(s[i] - '0');
    }
    if (x > max) return 0;
    *v = x;
    return 1;
}

/* the line at *p, up to its LF (which must come before end): "key value", the key exactly and one space; the value's
 * bytes in *val, *vlen (checked by the caller, whole); *p past the LF */
static int field(const char **p, const char *end, const char *key, const char **val, size_t *vlen)
{
    const char *s = *p, *e = s < end ? memchr(s, '\n', (size_t)(end - s)) : NULL;
    size_t k = strlen(key);
    if (!e || (size_t)(e - s) < k + 2 || memcmp(s, key, k) || s[k] != ' ') return 0;
    *val = s + k + 1;
    *vlen = (size_t)(e - *val);
    *p = e + 1;
    return 1;
}

static int field_number(const char **p, const char *end, const char *key, uint64_t max, uint64_t *v)
{
    const char *val;
    size_t n;
    return field(p, end, key, &val, &n) && number(val, n, max, v);
}

/* the games a head may name, each with its highest variant: the only ids taken, byte for byte. One line a game
 * between the two marker lines, kept in this exact shape (a check outside this file reads it). */
static const struct { const char *id; int highest; } remote_games[] = {
/* remote-games-begin */
    {"chess", 8},
    {"draughts", 7},
    {"fourrow", 0},
    {"xiangqi", 0},
    {"makruk", 0},
    {"janggi", 0},
    {"breakthrough", 0},
    {"hex", 2},
    {"baghchal", 0},
    {"jungle", 0},
    {"surakarta", 0},
    {"tafl", 2},
    {"rithmomachia", 2},
    {"spread", 3},
    {"konane", 2},
    {"ygame", 2},
    {"alquerque", 0},
    {"foxgeese", 0},
    {"lasca", 0},
    {"morris", 2},
    {"fanorona", 0},
    {"marblepush", 2},
    {"halma", 0},
    {"nim", 3},
    {"mancala", 0},
    {"tictactoe", 0},
    {"gomoku", 1},
    {"havannah", 3},
/* remote-games-end */
};

/* s[0..n) is a game of the table: its highest variant; -1: not */
static int game_highest(const char *s, size_t n)
{
    for (size_t i = 0; i < sizeof remote_games / sizeof remote_games[0]; i++)
        if (strlen(remote_games[i].id) == n && !memcmp(remote_games[i].id, s, n)) return remote_games[i].highest;
    return -1;
}

int remote_parse_head(const char *buf, size_t len, remote_head *h)
{
    size_t n;
    uint64_t version, variant, seats, here, seed;
    memset(h, 0, sizeof *h);
    if (!buf || len > REMOTE_HEAD_MAX) return 0;
    const char *p = buf, *end = buf + len, *game;
    if (!field_number(&p, end, "v", 1, &version) || version != 1 || !field(&p, end, "game", &game, &n)) return 0;
    int highest = n < sizeof h->game ? game_highest(game, n) : -1;
    if (highest < 0) return 0;
    /* every value is read whole by number(): no other byte (a space, CR, NUL, tab, beyond ASCII) passes */
    if (!field_number(&p, end, "variant", (uint64_t)highest, &variant) || !field_number(&p, end, "seats", 2, &seats) ||
        seats != 2 || !field_number(&p, end, "local", seats - 1, &here) ||
        !field_number(&p, end, "seed", UINT32_MAX, &seed) || p != end) return 0;
    memcpy(h->game, game, n);
    h->variant = (int)variant;
    h->seats = (int)seats;
    h->here = (int)here;
    h->seed = (uint32_t)seed;
    return 1;
}

int remote_parse_in(const char *buf, size_t len, int seats, remote_line *lines, int max, int *bad)
{
    int k = 0, unused;
    if (!bad) bad = &unused;
    *bad = 0;
    if (len > REMOTE_FILE_MAX || !buf || seats < 1 || seats > 2) return -1;
    const char *p = buf, *end = buf + len;
    while (p < end) {
        /* "<n> <seat> <move>\n": a space anywhere else (two, leading, trailing) makes a field fail as a whole */
        const char *e = memchr(p, '\n', (size_t)(end - p)), *s1, *s2;
        uint64_t n, seat;
        *bad = k + 1;
        if (!e || k >= max || k >= REMOTE_LINES_MAX) return -1;   /* (no final LF; one line too many) */
        if (!(s1 = memchr(p, ' ', (size_t)(e - p))) || !(s2 = memchr(s1 + 1, ' ', (size_t)(e - s1 - 1)))) return -1;
        size_t ml = (size_t)(e - s2 - 1);
        if (!number(p, (size_t)(s1 - p), REMOTE_LINES_MAX, &n) || n != (uint64_t)k + 1 ||
            !number(s1 + 1, (size_t)(s2 - s1 - 1), (uint64_t)seats - 1, &seat) || seat != (uint64_t)(k % seats) ||
            !remote_move_ok(s2 + 1, ml)) return -1;
        lines[k].n = (int)n;
        lines[k].seat = (int)seat;
        memset(lines[k].move, 0, sizeof lines[k].move);   /* the bytes past the terminator too (remote.h) */
        memcpy(lines[k].move, s2 + 1, ml);
        k++;
        p = e + 1;
    }
    *bad = 0;
    return k;
}

/* ---- the files: never through a link, plain files only, never more than a cap read ------------------------------ */
#ifdef _WIN32
int remote_dir_open(const char *path) { (void)path; return -1; }
long remote_size(int dir, const char *name) { (void)dir; (void)name; return -2; }
long remote_read(int dir, const char *name, char *buf, size_t size)
{
    (void)dir, (void)name, (void)buf, (void)size;
    return -2;
}
int remote_append(int dir, const char *name, const char *line)
{
    (void)dir, (void)name, (void)line;
    return 0;
}
#else
int remote_dir_open(const char *path)
{
    const char *base = path ? strrchr(path, '/') : NULL;
    base = base ? base + 1 : path;
    if (!path || !remote_name_ok(base, strlen(base))) return -1;
    int fd;
    do fd = open(path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    while (fd < 0 && errno == EINTR);
    if (fd < 0) return -1;
    struct stat st;
    if (fstat(fd, &st) || !S_ISDIR(st.st_mode)) {
        close(fd);
        return -1;
    }
    return fd;
}

/* a name inside the folder: one part, no slash */
static int name_ok(int dir, const char *name) { return dir >= 0 && name && name[0] && !strchr(name, '/'); }

/* name in the folder dir opened with flags, never through a link (O_NOFOLLOW), never waiting (O_NONBLOCK: a FIFO), and
 * a plain file by fstat: the descriptor, *st; -1: none; -2: refused */
static int open_plain(int dir, const char *name, int flags, struct stat *st)
{
    int fd;
    if (!name_ok(dir, name)) return -2;
    do fd = openat(dir, name, flags | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC, 0600);
    while (fd < 0 && errno == EINTR);
    if (fd < 0) return errno == ENOENT ? -1 : -2;
    if (fstat(fd, st) || !S_ISREG(st->st_mode) || st->st_size < 0) {
        close(fd);
        return -2;
    }
    return fd;
}

long remote_size(int dir, const char *name)
{
    struct stat st;
    if (!name_ok(dir, name)) return -2;
    if (fstatat(dir, name, &st, AT_SYMLINK_NOFOLLOW)) return errno == ENOENT ? -1 : -2;
    if (!S_ISREG(st.st_mode) || st.st_size < 0) return -2;
    return (uint64_t)st.st_size > REMOTE_FILE_MAX ? REMOTE_FILE_MAX + 1L : (long)st.st_size;
}

long remote_read(int dir, const char *name, char *buf, size_t size)
{
    struct stat st;
    if (!buf || size < 1 || size > REMOTE_FILE_MAX + 1u) return -2;
    int fd = open_plain(dir, name, O_RDONLY, &st);
    if (fd < 0) return fd;
    size_t got = 0;
    int ok = (uint64_t)st.st_size < size;      /* (its size first: over the cap, nothing read) */
    while (ok && got < size) {                  /* at most size bytes: one more than accepted */
        ssize_t r = read(fd, buf + got, size - got);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) {
            ok = r == 0;
            break;
        }
        got += (size_t)r;
    }
    close(fd);
    if (!ok || got >= size) return -2;          /* (grown past the cap since: refused, never cut) */
    buf[got] = 0;
    return (long)got;
}

int remote_append(int dir, const char *name, const char *line)
{
    char b[REMOTE_LINE_MAX + 1], chunk[4096];
    size_t len = 0;
    if (!line) return 0;
    for (; line[len] && len <= REMOTE_LINE_MAX; len++)
        if (line[len] < 0x20 || line[len] > 0x7e) return 0;
    if (len < 1 || len > REMOTE_LINE_MAX) return 0;
    struct stat st;
    int fd = open_plain(dir, name, O_RDWR | O_APPEND | O_CREAT, &st);
    if (fd < 0) return 0;
    /* the lines there now, counted (never more than the cap read); the last one whole */
    size_t seen = 0, lines = 0;
    char last = '\n';
    int ok = (uint64_t)st.st_size + len + 1 <= REMOTE_FILE_MAX;
    while (ok) {
        ssize_t r = read(fd, chunk, sizeof chunk);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) {
            ok = r == 0;
            break;
        }
        seen += (size_t)r;
        if (seen > REMOTE_FILE_MAX) ok = 0;
        for (ssize_t i = 0; i < r; i++) lines += chunk[i] == '\n';
        last = chunk[r - 1];
    }
    ok = ok && last == '\n' && lines < REMOTE_LINES_MAX && seen + len + 1 <= REMOTE_FILE_MAX;
    memcpy(b, line, len);
    b[len] = '\n';
    for (size_t done = 0; ok && done < len + 1;) {   /* (O_APPEND: at the end, whatever was read) */
        ssize_t w = write(fd, b + done, len + 1 - done);
        if (w < 0 && errno == EINTR) continue;
        if (w <= 0) ok = 0;
        else done += (size_t)w;
    }
    ok = ok && fsync(fd) == 0;                  /* on the disk before anything that follows it (the stats) */
    return close(fd) == 0 && ok;
}
#endif
