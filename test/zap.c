/* Compile-only regression check (not linked/run -- the executable form of
 * this pattern needs int<->double conversion, eg __floatsidf, which isn't
 * implemented for gcc-14 yet).  Verify with:
 *
 *   tms9900-gcc -c -Os zap.c -o /dev/null
 *
 * This used to ICE: "(double)(a/b) >= 1.0" crashed GCC's own
 * can_represent_integral_type_p (real.cc), which asserted no real C
 * double is ever decimal-based -- not true for this target.  Fixed in
 * gcc-14.2.0-tms9900-2.2.patch. */

volatile short a;
volatile short b;

int test() {
    double ratio = a / b;
    if (ratio >= 1.0)
        return 1;
    else
        return 0;
}
