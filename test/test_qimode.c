/*
 *  Tests for QImode (byte) values held in registers.  A byte lives in the
 *  high half of a TMS9900 register, so a byte register must never be
 *  reinterpreted as a word (or a word register as a byte) without moving the
 *  data.  Each case below used to read the wrong half of a register or test
 *  the status bits of the whole word instead of the byte.
 *
 *  All functions are noinline and take their inputs from volatile globals so
 *  that -O2 and -Os cannot fold the arithmetic away.
 */

#include "tap.h"

typedef unsigned char u8;
typedef unsigned short u16;

volatile u8 vb1 = 3;
volatile u8 vb2 = 5;
volatile u8 vb200 = 200;
volatile char vsc = -7;

u8 g1, g2;

/*  Byte value used as a word: 8 - p */
u16 __attribute__ ((noinline)) sub_from_const (u8 p)
{
    return 8 - p;
}

void t_sub_from_const (void)
{
    test_execute (__func__, sub_from_const (vb1) == 5);
}

/*  Byte value used as a shift count */
u16 __attribute__ ((noinline)) shift_by_byte (u16 x, u8 c)
{
    return x << c;
}

void t_shift_by_byte (void)
{
    test_execute (__func__, shift_by_byte (0x0101, vb1) == 0x0808);
}

/*  Shift count computed from a byte, then a second shift by a word */
u16 __attribute__ ((noinline)) mask_shift (u16 a, u8 p)
{
    return (u16) (0xFF00u << (8 - p)) >> a;
}

void t_mask_shift (void)
{
    /* (0xFF00 << 5) = 0xE000, >> 3 = 0x1C00 */
    test_execute (__func__, mask_shift (3, vb1) == 0x1C00);
}

/*  Shift count read from a byte array */
u8 counts[4] = { 1, 2, 3, 4 };

u16 __attribute__ ((noinline)) shift_by_array (u16 x, int i)
{
    return x >> counts[i];
}

void t_shift_by_array (void)
{
    test_execute (__func__, shift_by_array (0x8000, vb1) == 0x0800);
}

/*  Signed char promoted to int */
int __attribute__ ((noinline)) char_plus_one (char c)
{
    return c + 1;
}

void t_char_plus_one (void)
{
    test_execute (__func__, char_plus_one (vsc) == -6);
}

/*  Product of two bytes as an int */
int __attribute__ ((noinline)) byte_product (u8 a, u8 b)
{
    return a * b;
}

void t_byte_product (void)
{
    test_execute (__func__, byte_product (vb200, vb2) == 1000);
}

/*  Byte results stored to memory */
void __attribute__ ((noinline)) store_bytes (u8 c, u8 d)
{
    g1 = c + d;
    g2 = c - d;
}

void t_store_bytes (void)
{
    store_bytes (vb2, vb1);
    test_execute (__func__, g1 == 8 && g2 == 2);
}

/*  Two bytes combined into a word */
u16 __attribute__ ((noinline)) combine (u8 a, u8 b)
{
    return (a << 8) | b;
}

void t_combine (void)
{
    test_execute (__func__, combine (vb2, vb200) == 0x05C8);
}

/*  Byte loop counter: the flags set by the decrement must reflect the byte,
 *  or the loop never reaches zero.  The guard stops a broken loop. */
int __attribute__ ((noinline)) count_down (u8 n)
{
    int iterations = 0;
    do
    {
        iterations++;
        if (iterations > 300)
            break;
    }
    while (--n);
    return iterations;
}

void t_count_down (void)
{
    test_execute (__func__, count_down (vb2) == 5);
}

/*  Byte loop counter that also indexes an array.  This used to mask the
 *  wrong half of the register (andi r3,>7 on a byte held in the high half)
 *  and test the flags of the whole word after the decrement. */
u8 arr[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };

int __attribute__ ((noinline)) count_down_index (u8 n)
{
    int sum = 0;
    u8 i;
    for (i = n; i != 0; i--)
    {
        sum += arr[i & 7];
        if (sum > 3000)
            break;
    }
    return sum;
}

void t_count_down_index (void)
{
    /* arr[5] + arr[4] + arr[3] + arr[2] + arr[1] */
    test_execute (__func__, count_down_index (vb2) == 6 + 5 + 4 + 3 + 2);
}

/*  Byte loop variable used as a word inside the loop */
u16 sums[2];

void __attribute__ ((noinline)) row_sums (void)
{
    u8 r;
    sums[0] = sums[1] = 0;
    for (r = 0; r < 22; r++)
    {
        sums[0] += (u16) r << 8;
        sums[1] += 0x2000 + ((u16) r << 8);
    }
}

void t_row_sums (void)
{
    row_sums ();
    /* sum of r for r=0..21 is 231 */
    test_execute (__func__, sums[0] == (u16) (231u << 8) &&
                  sums[1] == (u16) (22u * 0x2000u + (231u << 8)));
}

TESTFUNC tests[] =
{
    t_sub_from_const,
    t_shift_by_byte,
    t_mask_shift,
    t_shift_by_array,
    t_char_plus_one,
    t_byte_product,
    t_store_bytes,
    t_combine,
    t_count_down,
    t_count_down_index,
    t_row_sums
};

#define TEST_COUNT (sizeof (tests) / sizeof (TESTFUNC))

int main(void)
{
    test_run (tests, TEST_COUNT);

    return 0;
}
