/*  Regression test for a bug reported against the Rogue port: a `switch`
 *  statement's worth of char struct fields, each truncated from a `short`
 *  local and stored at the end of a function, could come back zeroed.
 *
 *  Root cause: tms9900_operand_subreg_offset()'s QImode check for "this
 *  register still holds an uncorrected wide value" relied on
 *  ORIGINAL_REGNO(operand) == REGNO(operand), which also matches the
 *  shared, canonical hard-register rtx reload leaves behind after an
 *  in-place QImode truncation (trunchiqi2, tied "0,0", emits a single
 *  swpb).  That rtx's REG_ATTRS offset is stale -- it describes the byte
 *  position from before the truncation, not after -- so a later read of
 *  the same hard register (eg to store it to a struct field) applied a
 *  second, cancelling swpb, turning the correct byte back into the wrong
 *  one.  See DEVLOG.md for the full diagnosis.
 *
 *  This only reproduces with the right register-allocation pressure, which
 *  two hand-written reductions failed to recreate -- it needed the real
 *  reported function and its actual PRNG (an unrelated, lighter stand-in
 *  for get_rand() happened to allocate registers differently and never
 *  triggered the bug), kept as a standalone (noinline) function the way it
 *  really is in level.c -- inlined into its caller it also stopped
 *  reproducing.  So this file is a close adaptation of the reported
 *  make_room() from mburkley/tms9900-gcc's Rogue port (level.c) and its
 *  get_rand()/rand_percent() (random.c), trimmed of unrelated dependencies
 *  (curses, monsters, messages) but otherwise left alone.  Confirmed to
 *  reproduce the bug (rooms[].left_col always 0) before the fix, and to
 *  produce the correct byte in every field after it, at -O0 and -Os.
 *
 *  Fails at -O2, before and after this fix alike -- identical generated
 *  code either way, so it's a separate, still-open bug: at -O2 GCC merges
 *  adjacent char struct-field stores into a single word store (soc/sla),
 *  and that merge itself produces the wrong byte in one half.  See TODO.md.
 */

#include "tap.h"

/*  ---- random.c, trimmed to get_rand()/rand_percent() and their state ---- */

static long rntb[32] = {
             3, 0x9a319039, 0x32d9c024, 0x9b663182, 0x5da1f342,
    0xde3b81e0, 0xdf0a6fb5, 0xf103bc02, 0x48f340fb, 0x7449e56b,
    0xbeb1dbb0, 0xab5c5918, 0x946554fd, 0x8c2e680f, 0xeb3d799f,
    0xb11ee0b7, 0x2d436b86, 0xda672e2a, 0x1588ca88, 0xe369735d,
    0x904f35f7, 0xd7158fd6, 0x6fa6f051, 0x616e6b96, 0xac94efdc,
    0x36413f93, 0xc622c298, 0xf5a42ab8, 0x8a88d77b, 0xf5ad9d0e,
    0x8999220b, 0x27fb47b9
};

static long *fptr = &rntb[4];
static long *rptr = &rntb[1];
static long *end_ptr = &rntb[32];

static long rrandom (void)
{
    long i;

    *fptr += *rptr;
    i = (*fptr >> 1) & 0x7fffffff;
    if (++fptr >= end_ptr) {
        fptr = rntb;
        ++rptr;
    } else {
        if (++rptr >= end_ptr) {
            rptr = rntb;
        }
    }
    return (i);
}

static int get_rand (x, y)
register int x, y;
{
    register int r, t;
    long lr;

    if (x > y) {
        t = y;
        y = x;
        x = t;
    }
    lr = rrandom ();
    lr &= (long) 0x00007fff;
    r = (int) lr;
    r = (r % ((y - x) + 1)) + x;
    return (r);
}

static int rand_percent (percentage)
register int percentage;
{
    return (get_rand (1, 100) <= percentage);
}

/*  ---- level.c, trimmed to make_room() and its struct/constants ---- */

#define DROWS 24
#define DCOLS 80
#define MAXROOMS 9
#define BIG_ROOM 10
#define R_ROOM ((unsigned short) 02)
#define HORWALL ((unsigned short) 010)
#define VERTWALL ((unsigned short) 020)
#define FLOOR ((unsigned short) 0100)
#define ROW1 7
#define ROW2 15
#define COL1 26
#define COL2 52
#define MIN_ROW 1

struct dr { short oth_room; short oth_row, oth_col; short door_row, door_col; };
typedef struct dr door;

struct rm { char bottom_row, right_col, left_col, top_row; door doors[4]; unsigned short is_room; };
typedef struct rm room;

static room rooms[MAXROOMS];
static unsigned short dungeon[DROWS][DCOLS];

/*  Stashed, untruncated copies of each room's final short locals, so the
 *  test can check the stored char fields exactly rather than guessing
 *  which values the bug happens to turn into zero. */
static short dbg_top[MAXROOMS], dbg_bottom[MAXROOMS];
static short dbg_left[MAXROOMS], dbg_right[MAXROOMS];

static void make_room (short rn, short r1, short r2, short r3) __attribute__((noinline));
static void make_room (rn, r1, r2, r3)
short rn, r1, r2, r3;
{
    short left_col, right_col, top_row, bottom_row;
    short width, height;
    short row_offset, col_offset;
    short i, j;
    short ch;

    switch (rn) {
    case 0:
        left_col = 0;
        right_col = COL1-1;
        top_row = MIN_ROW;
        bottom_row = ROW1-1;
        break;
    case 1:
        left_col = COL1+1;
        right_col = COL2-1;
        top_row = MIN_ROW;
        bottom_row = ROW1-1;
        break;
    case 2:
        left_col = COL2+1;
        right_col = DCOLS-1;
        top_row = MIN_ROW;
        bottom_row = ROW1-1;
        break;
    case 3:
        left_col = 0;
        right_col = COL1-1;
        top_row = ROW1+1;
        bottom_row = ROW2-1;
        break;
    case 4:
        left_col = COL1+1;
        right_col = COL2-1;
        top_row = ROW1+1;
        bottom_row = ROW2-1;
        break;
    case 5:
        left_col = COL2+1;
        right_col = DCOLS-1;
        top_row = ROW1+1;
        bottom_row = ROW2-1;
        break;
    case 6:
        left_col = 0;
        right_col = COL1-1;
        top_row = ROW2+1;
        bottom_row = DROWS - 2;
        break;
    case 7:
        left_col = COL1+1;
        right_col = COL2-1;
        top_row = ROW2+1;
        bottom_row = DROWS - 2;
        break;
    case 8:
        left_col = COL2+1;
        right_col = DCOLS-1;
        top_row = ROW2+1;
        bottom_row = DROWS - 2;
        break;
    case BIG_ROOM:
        top_row = get_rand (MIN_ROW, MIN_ROW+5);
        bottom_row = get_rand (DROWS-7, DROWS-2);
        left_col = get_rand (0, 10);
        right_col = get_rand (DCOLS-11, DCOLS-1);
        rn = 0;
        goto B;
    }
    height = get_rand (4, (bottom_row-top_row+1));
    width = get_rand (7, (right_col-left_col-2));

    row_offset = get_rand (0, ((bottom_row-top_row)-height+1));
    col_offset = get_rand (0, ((right_col-left_col)-width+1));

    top_row += row_offset;
    bottom_row = top_row + height - 1;

    left_col += col_offset;
    right_col = left_col + width - 1;

    if ((rn != r1) && (rn != r2) && (rn != r3) && rand_percent (40)) {
        goto END;
    }
B:
    rooms[rn].is_room = R_ROOM;

    for (i = top_row; i <= bottom_row; i++) {
        for (j = left_col; j <= right_col; j++) {
            if ((i == top_row) || (i == bottom_row)) {
                ch = HORWALL;
            } else if (((i != top_row) && (i != bottom_row)) &&
            ((j == left_col) || (j == right_col))) {
                ch = VERTWALL;
            } else {
                ch = FLOOR;
            }
            dungeon[i][j] = ch;
        }
    }
END:
    dbg_top[rn] = top_row;
    dbg_bottom[rn] = bottom_row;
    dbg_left[rn] = left_col;
    dbg_right[rn] = right_col;

    rooms[rn].top_row = top_row;
    rooms[rn].bottom_row = bottom_row;
    rooms[rn].left_col = left_col;
    rooms[rn].right_col = right_col;
}

/*  Every room the loop below can reach is forced down path B (r1==r2==r3==rn
 *  skips the early-exit roll), so every room's final four fields always get
 *  stored and can be checked against a same-width int cast of the same
 *  short locals the function computed, bypassing the struct entirely. */

void t_subreg_double_swap (void)
{
    short rn;
    int all_ok = 1;

    for (rn = 0; rn < MAXROOMS; rn++) {
        make_room (rn, rn, rn, rn);
    }

    for (rn = 0; rn < MAXROOMS; rn++) {
        if (rooms[rn].top_row != (char) dbg_top[rn]
            || rooms[rn].bottom_row != (char) dbg_bottom[rn]
            || rooms[rn].left_col != (char) dbg_left[rn]
            || rooms[rn].right_col != (char) dbg_right[rn]) {
            all_ok = 0;
        }
    }

    test_execute (__func__, all_ok);
}

TESTFUNC tests[] =
{
    t_subreg_double_swap
};

#define TEST_COUNT (sizeof (tests) / sizeof (TESTFUNC))

int main (void)
{
    test_run (tests, TEST_COUNT);

    return 0;
}
