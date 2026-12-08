/*
 * A seat played on another device: one game between two devices, through three files in one folder (--remote DIR).
 * No SDL: the parsers are pure functions over bytes (a test calls them on bytes in memory), the file helpers plain
 * POSIX. Every byte read is treated as hostile.
 * MIT licence (LICENSE-MIT).
 *
 * The folder: its name exactly 16 of a-z 0-9. Inside:
 *   head  the game, written once before the start, at most REMOTE_HEAD_MAX bytes, exactly these six lines in order:
 *           v 1
 *           game <id>           a game of remote.c's table, byte for byte: chess, draughts, fourrow, xiangqi,
 *                               makruk, janggi, breakthrough, hex
 *           variant <n>         0..the game's highest on that table: chess 8, draughts 7, hex 2, the others 0
 *           seats 2
 *           local <n>           the seat played on this device, 0..seats - 1
 *           seed <n>            0..4294967295
 *   in    every move so far, from either seat, written whole and renamed into place by the other side; it only grows.
 *         May be empty. Each line "<n> <seat> <move>": n counts up from 1 with no gap, seat is (n - 1) % seats.
 *   out   this device's moves, appended one line at a time ("<n> <seat> <move>"), then at most one "end <0|1|draw>" or
 *         "broken <n>" as the last line.
 * Shared rules: every byte 0x20..0x7E or LF, a file that is not empty ends with LF, no empty line, one space between
 * fields and none around them. A number is "0" or [1-9][0-9]*, at most 10 digits, checked against its range. A move:
 * 1 to REMOTE_MOVE_MAX of a-z 0-9 : - @ N B R Q P, never starting with @. in and out: at most REMOTE_LINES_MAX lines
 * and REMOTE_FILE_MAX bytes. More than a cap is refused, never cut.
 *
 * The files are opened without following a link (O_NOFOLLOW) and must be plain files (fstat before reading); at most
 * cap + 1 bytes are read. Not on Windows: there every file helper refuses.
 */
#ifndef REMOTE_H
#define REMOTE_H

#include <stddef.h>
#include <stdint.h>

#define REMOTE_NAME_LEN  16                     /* the folder's name */
#define REMOTE_HEAD_MAX  1024                   /* head, bytes */
#define REMOTE_FILE_MAX  (160 * 1024)           /* in and out, bytes */
#define REMOTE_LINES_MAX 2048                   /* in and out, lines; a move's number at most this */
#define REMOTE_MOVE_MAX  63                     /* a move's characters */
#define REMOTE_LINE_MAX  127                    /* a line given to remote_append, without its LF */

typedef struct {
    char game[16];                              /* an id of remote.c's table */
    int variant, seats, here;                   /* here: the seat played on this device (head's "local") */
    uint32_t seed;
} remote_head;

typedef struct {
    int n, seat;
    char move[REMOTE_MOVE_MAX + 3];             /* NUL-terminated; a game's reader may look 2 bytes past it */
} remote_line;

/* 1: s[0..len) is a folder's name (exactly 16 of a-z 0-9) */
int  remote_name_ok(const char *s, size_t len);
/* 1: s[0..len) is a move's shape (1 to 63 characters of the set, not starting with @) */
int  remote_move_ok(const char *s, size_t len);
/* head's len bytes: 1 and *h filled, or 0 (refused: *h zeroed) */
int  remote_parse_head(const char *buf, size_t len, remote_head *h);
/* in's len bytes, for a game of `seats` (1 or 2): the count of lines, each in lines[] (at most max), or -1 (refused;
 * *bad: the number of the first line refused, 1..REMOTE_LINES_MAX + 1, or 0 for the file as a whole: over
 * REMOTE_FILE_MAX bytes); lines[] before the refused one are filled */
int  remote_parse_in(const char *buf, size_t len, int seats, remote_line *lines, int max, int *bad);

/* the folder at path (its last part a folder's name, not a link): an open descriptor, or -1 */
int  remote_dir_open(const char *path);
/* the size of the plain file name in the folder dir (not followed if a link): bytes (REMOTE_FILE_MAX + 1 for any
 * size over REMOTE_FILE_MAX); -1: none; -2: not a plain file */
long remote_size(int dir, const char *name);
/* the plain file name in the folder dir, whole, into buf (size bytes: at most size - 1 accepted, NUL-terminated): its
 * bytes; -1: none; -2: refused (a link, not a plain file, longer than size - 1, a read error) */
long remote_read(int dir, const char *name, char *buf, size_t size);
/* line and an LF appended to the file name in the folder dir (made if missing, never through a link), in one write,
 * then synced: 1; 0: refused (line empty, longer than REMOTE_LINE_MAX, a byte outside 0x20..0x7E; the file not plain,
 * or it would pass REMOTE_LINES_MAX lines or REMOTE_FILE_MAX bytes; a write error) */
int  remote_append(int dir, const char *name, const char *line);

#endif
