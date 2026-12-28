/* floatsidf.c
   Converts a signed 32-bit integer to a double.  See floatunsidf.c for why
   the parameter must be `long` (32-bit, SImode) rather than `int` (16-bit
   on this target) -- GCC's int-to-double libcall always passes a 32-bit
   value, even when the C source value started out as a 16-bit int.

   Negating a negative result's exponent and first mantissa byte in place
   (below) is mis-optimized at -O1 for this specific function shape (a
   global function returning a local `double` assigned from a call, two of
   its bytes then rewritten through a char pointer): the backend's
   byte-store-to-word-op combine picks the wrong byte out of a swpb'd
   register for the exponent half of the result.  Confirmed by tracing the
   generated -O1 asm for __floatsidf(-5): byte 1 (mantissa) comes out
   correct but byte 0 (exponent) comes out as the bitwise complement of the
   wrong half of the word.  Passes at -O0, -Os and -O2.  libgcc always
   builds this file at -Os (LIBGCC2_CFLAGS in t-tms9900), so this doesn't
   reach the shipped library, but the attribute below is cheap insurance
   against that changing later. */

extern double __floatunsidf (unsigned long k);

double __floatsidf (long k) __attribute__((optimize("Os")));

double __floatsidf (long k)
{
    int neg_pos = 1;

    if (k < 0) {
        neg_pos = -1;
        k = -k;
    }

    double d = __floatunsidf ((unsigned long) k);

    if (neg_pos == -1) {
        char *p = (char *) &d;
        *p = -(*p) - 1;
        p++;
        *p = -(*p);
    }

    return d;
}
