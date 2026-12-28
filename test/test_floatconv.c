/*  Regression test for __floatsidf/__floatunsidf (int/unsigned-to-double
 *  conversion), previously entirely missing from this target's libgcc.a --
 *  any plain `double x = some_int;` failed to link.  See DEVLOG.md for the
 *  fixes needed in the submitted implementation: a missing prototype (a
 *  hard error under C99 in gcc 14), the parameter type (`int`/`unsigned
 *  int`, 16 bits, instead of `long`/`unsigned long`, 32 bits -- the actual
 *  SImode libcall ABI GCC uses for *any* integer-to-double conversion,
 *  including from a 16-bit `int`), and the digit decomposition (originally
 *  only 5 decimal digits, enough for the 16-bit range but not a true
 *  32-bit long).
 *
 *  Values are assigned through `volatile` globals so the conversions are
 *  genuine runtime calls, not folded at compile time, and checked against
 *  GCC's own compile-time-correct double literals (via `==`, which
 *  exercises __eqdf2/d_compare independently of these functions).
 */
#include "tap.h"

extern void tireal_ftoa (char *, char *);

static volatile int           vi;
static volatile long          vl;
static volatile unsigned int  vu;
static volatile unsigned long vul;

static void t_floatsidf_int (void)
{
    static const int vals[] =
        {0, 1, -1, 5, -5, 100, -100, 2345, -2345, 12345, -12345,
         32767, -32767, -32768};
    static const double want[] =
        {0.0, 1.0, -1.0, 5.0, -5.0, 100.0, -100.0, 2345.0, -2345.0,
         12345.0, -12345.0, 32767.0, -32767.0, -32768.0};
    int n = sizeof (vals) / sizeof (vals[0]);
    int i, ok = 1;

    for (i = 0; i < n; i++) {
        vi = vals[i];
        double d = vi;
        if (d != want[i]) {
            char s[24] = "****";
            tireal_ftoa ((char *) &d, s);
            dprintf ("# int vi got=%s\n", s);
            ok = 0;
        }
    }
    test_execute (__func__, ok);
}

static void t_floatsidf_long (void)
{
    static const long vals[] =
        {0, 1, -1, 65536, -65536, 100000, -100000, 123456789, -123456789,
         2147483647, -2147483647, -2147483647 - 1};
    static const double want[] =
        {0.0, 1.0, -1.0, 65536.0, -65536.0, 100000.0, -100000.0,
         123456789.0, -123456789.0, 2147483647.0, -2147483647.0,
         -2147483648.0};
    int n = sizeof (vals) / sizeof (vals[0]);
    int i, ok = 1;

    for (i = 0; i < n; i++) {
        vl = vals[i];
        double d = vl;
        if (d != want[i]) {
            char s[24] = "****";
            tireal_ftoa ((char *) &d, s);
            dprintf ("# long vl got=%s\n", s);
            ok = 0;
        }
    }
    test_execute (__func__, ok);
}

static void t_floatunsidf_uint (void)
{
    static const unsigned int vals[] = {0, 1, 5, 100, 2345, 12345, 65535};
    static const double want[] = {0.0, 1.0, 5.0, 100.0, 2345.0, 12345.0, 65535.0};
    int n = sizeof (vals) / sizeof (vals[0]);
    int i, ok = 1;

    for (i = 0; i < n; i++) {
        vu = vals[i];
        double d = vu;
        if (d != want[i]) {
            char s[24] = "****";
            tireal_ftoa ((char *) &d, s);
            dprintf ("# uint vu got=%s\n", s);
            ok = 0;
        }
    }
    test_execute (__func__, ok);
}

static void t_floatunsidf_ulong (void)
{
    static const unsigned long vals[] =
        {0, 1, 100000, 123456789, 4294967295UL, 1234567890UL};
    static const double want[] =
        {0.0, 1.0, 100000.0, 123456789.0, 4294967295.0, 1234567890.0};
    int n = sizeof (vals) / sizeof (vals[0]);
    int i, ok = 1;

    for (i = 0; i < n; i++) {
        vul = vals[i];
        double d = vul;
        if (d != want[i]) {
            char s[24] = "****";
            tireal_ftoa ((char *) &d, s);
            dprintf ("# ulong vul got=%s\n", s);
            ok = 0;
        }
    }
    test_execute (__func__, ok);
}

TESTFUNC tests[] =
{
    t_floatsidf_int,
    t_floatsidf_long,
    t_floatunsidf_uint,
    t_floatunsidf_ulong
};

#define TEST_COUNT (sizeof (tests) / sizeof (TESTFUNC))

int main (void)
{
    test_run (tests, TEST_COUNT);

    return 0;
}
