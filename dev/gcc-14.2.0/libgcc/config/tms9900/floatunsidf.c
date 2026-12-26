/* floatunsidf.c
   Converts an unsigned 32-bit integer to a double (this target's radix-100
   TI real format).  Decomposes k into decimal digits and then follows the
   same digit-pairing/exponent-biasing scheme as atof.c's ASCII->TI real
   conversion (already known-correct).

   __floatunsidf/__floatsidf are libcalls GCC emits for any integer-to-double
   conversion, after widening the source value to SImode (32 bits) -- on
   this target that's `long`, not `int` (`int` is 16 bits here).  A plain
   `double d = some_int;` widens the 16-bit int to 32 bits and calls this
   same function, so it must handle the full 32-bit range correctly.

   Deliberately avoids zero-initializing `digits[]` and avoids any
   shift/copy of its contents: gcc's `-Os` loop-idiom pass turns a
   zero-fill loop into a `memset` call and a shift loop into `memmove`,
   and neither symbol exists on this freestanding target -- libgcc.a built
   fine but failed to *link* downstream the moment anything called this
   function.  Padding is handled by a bounds check at the read side
   instead, so no slot the caller doesn't explicitly write ever needs to
   be touched. */

static const unsigned long pow10[] = {
    1000000000UL, 100000000UL, 10000000UL, 1000000UL, 100000UL,
    10000UL, 1000UL, 100UL, 10UL, 1UL
};

double __floatunsidf (unsigned long k)
{
    double d;
    char *w = (char *) &d;
    int digits[10];
    int nd = 0;
    int offset;
    int exp;
    int i;

    if (k == 0) {
        d = 0.0;
        return d;
    }

    for (i = 0; i < 10; i++) {
        int digit = (int) (k / pow10[i]);
        k -= (unsigned long) digit * pow10[i];
        if (digit || nd) {
            digits[nd] = digit;
            nd++;
        }
    }

    offset = (nd % 2) ? 1 : 0;
    exp = 0x3F + nd / 2;
    if (nd % 2) {
        exp++;
    }

    *w = (char) exp;
    w++;

    for (i = 0; i < 7; i++) {
        int idx_hi = 2 * i - offset;
        int idx_lo = idx_hi + 1;
        int hi = (idx_hi >= 0 && idx_hi < nd) ? digits[idx_hi] : 0;
        int lo = (idx_lo >= 0 && idx_lo < nd) ? digits[idx_lo] : 0;
        *w = (char) (hi * 10 + lo);
        w++;
    }

    return d;
}
