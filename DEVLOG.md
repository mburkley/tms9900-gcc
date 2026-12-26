tms9900-gcc: development log
=============================
Technical notes on fixes and investigations, written for whoever is working
on this backend next (or for a future blog post), not for end users. The
user-facing summary of each fix belongs in README.md's release notes instead.

gcc patch 2.2
-------------

### Division result compared to a float literal crashes the compiler (-Os+)

`(double)(a/b) >= 1.0` crashed in GCC's own `real.cc`, in
`can_represent_integral_type_p`. That function asserts no real C
float/double format is ever decimal-based, which is false for this target:
its `double` uses the console ROM's radix-100 format via a custom
`real_format` on `DFmode`. The assert guards a `match.pd` fold that
replaces a float comparison with a pure integer one when the float format
can represent the integer type exactly.

Simply removing the assert isn't enough: that fold's correctness also
depends on `real_to_integer`/`real_ceil`/`real_identical` producing exact
results for this format's 14-decimal-digit precision, and they don't --
verified by hand, `(double)(a/b) >= 1.0` folded into the equivalent of
`>= 0`, not `>= 1` (wrong code, not a crash). Rather than audit and fix
every one of those for an arbitrary non-standard decimal precision, the fix
makes `can_represent_integral_type_p` return false for this target's
decimal `DFmode`, which disables the fold entirely and falls back to a
real floating-point comparison (always correct, just not as cheap).

### Varargs calls can get the wrong address for a register-passed argument (-O1+)

A variadic call's first named parameter can be passed in a register, while
the last named parameter before `...` is always forced onto the stack (so
`va_arg` has a contiguous stack region to walk). GCC places that
stack-forced scratch area in the frame immediately in front of any local
object also being passed by address, so computing the register argument's
address needs a "+N" correction to skip over the scratch area. With the
frame pointer omitted, that correction was silently dropped, so eg
`sprintf(buf, "%ld", _gl)`'s `buf` pointer ended up aliasing the scratch
area holding the format string pointer and `_gl`, instead of the real
local array.

Checked against the old (gcc-4.4.0) compiler at `-O2`: it also omits the
frame pointer for this exact case, but still correctly emits the "+N"
correction. So frame-pointer omission itself isn't new or at fault -- the
actual regression is in generic GCC's computation of that correction for a
register argument's address while a stack-argument push is pending,
somewhere between gcc-4.4.0 and gcc-14. Rather than chase that down in
shared, non-target code, the fix sidesteps it entirely by requiring a real
frame pointer for any function that reserves outgoing stack argument space
(`tms9900_frame_pointer_required()`, keyed off `crtl->outgoing_args_size`)
-- locals and that scratch area are then both addressed off a stable
register that never wobbles mid-function, so no compensation is needed in
the first place. Functions whose calls all fit in argument registers are
unaffected and keep the leaf/no-frame codegen gcc 14 already produces for
them.

Regression test: `test/test_misc.c:t_vararg_buf_addr`, which failed (wrote
to the wrong address) at `-O1`/`-O2`/`-Os` before this fix.

### Jump table from a `switch` statement branches to the wrong place

A separate bug from the one above, despite a similar symptom. GCC PR
tms9900-gcc#74 (computed `goto` through a table of label pointers) was
fixed in `test-gcc-14`/2.0 by making `indirect_jump` dereference its
operand through a scratch register, matching the already-correct
`tablejump` pattern. That fix addressed the branch instruction's
addressing semantics only -- it says nothing about where the jump-table
data itself lives.

`tms9900.h` had `JUMP_TABLES_IN_TEXT_SECTION` set to `1`, which tells GCC
to emit a `switch` statement's `ADDR_VEC`/`ADDR_DIFF_VEC` (the table of
label addresses `tablejump` reads from) inline in `.text` right after the
branch, instead of in the read-only data section. There's no backend
support in this target for correctly addressing a vector placed that way,
so switch statements compiled into a jump table could still branch to the
wrong place even after the PR #74 fix, independent of it. Setting the
macro to `0` moves the table into `.rodata`, which this target already
addresses correctly elsewhere.

This macro is also `1` in gcc-4.4.0 (1.x) and gcc-13.2.0, so the same
latent defect likely affects those builds too -- not fixed there, see
TODO.md.

### A struct's char field can be stored as zero, or another field's old value (-O1/-Os)

Reported against the Rogue port's `make_room()` (`level.c`): four sibling
`char` fields of a struct (`top_row`, `bottom_row`, `left_col`,
`right_col`) are computed as `short` locals and stored at the end of the
function; `left_col` consistently came out `0`.

On this target a `char` value lives in the *high* byte of its 16-bit
register (`tms9900_truly_noop_truncation` always returns false -- an
HI-to-QI truncation is never a free no-op here), so truncating a `short`
to `char` in place is a single `swpb` (`trunchiqi2`, tied `"0,0"`).
Separately, `tms9900_operand_subreg_offset()`'s QImode case emits a
*second* `swpb` + `movb` whenever a QImode operand's `REG_ATTRS` offset is
`1` and `ORIGINAL_REGNO (operand) == REGNO (operand)` -- meant to catch a
register combine/CSE reused for both a wider and a narrower value, where
the byte actually wanted is the low byte but `movb` only ever reads the
high one.

`REG_ATTRS` belongs to the register rtx, not to a point in the
instruction stream, and for a hard register referenced directly (no
reload-generated pseudo clone, which is exactly what
`ORIGINAL_REGNO == REGNO` detects) that rtx is shared across every mention
of the same hard register in the function. `trunchiqi2`'s tied constraint
guarantees its output operand *is* such a direct hard-register reference,
so after it runs, that shared rtx still carries the `REG_ATTRS` offset
from before the truncation -- nothing clears it. When reload happens to
leave the truncated value in that same hard register with no clone (which
only one of the four sibling fields did here, apparently by chance of
register pressure), the later store sees the stale offset and reapplies
the correction: `swpb` (trunchiqi2, correct) / `mov`+`swpb` (spurious,
cancelling) -- putting the original, untruncated high byte back in place
of the truncated one.

Confirmed empirically (not just by inspection) with temporary
`TMS9900_DEBUG_SUBREG`-gated tracing in
`tms9900_operand_subreg_offset()`: of the four fields, only the one hitting
`ORIGINAL_REGNO == REGNO` got the second correction, and only after a
`trunchiqi2` had already run on that exact register.

Fix: `tms9900_subreg_already_truncated()` walks back from the current
insn to the most recent definition of the operand's hard register; if
that definition was an in-place QImode truncation (`trunchiqi2`), the
byte is already correctly positioned and `tms9900_mov<mode>` skips the
extra correction. Scoped to the QImode case only -- the HImode branch of
`tms9900_operand_subreg_offset()` has the same `ORIGINAL_REGNO == REGNO`
shortcut and could in principle have the same staleness problem, but no
failure has been observed there, so it was left alone.

Reproducing this needed the real reported function, not a hand-written
reduction -- two independent attempts at a minimal repro (different
struct shape, a lighter stand-in PRNG, no surrounding `switch`/loop)
compiled clean at `-Os`, evidently allocating registers differently
enough to never trigger the stale-attrs coincidence. The regression test
(`test/test_subreg_swap.c`) is therefore a close adaptation of the actual
`make_room()`/`get_rand()`/`rand_percent()` from the Rogue port, kept
`noinline` (inlined into its caller it also stopped reproducing), and
confirmed to fail before this fix and pass after it, at `-O0` and `-Os`.

It also fails at `-O2`, identically before and after this fix (byte for
byte identical generated code either way) -- a separate, still-open bug
where GCC's `-O2` merges adjacent char-field stores into one word store
and gets a byte wrong doing it. See TODO.md.

### `__floatsidf`/`__floatunsidf` were missing, and the submitted implementation needed fixing

Any plain `double x = some_int;` previously failed to link
(`undefined reference to '__floatsidf'`), since this target's `libgcc.a`
had no int/unsigned-to-double conversion at all -- see the now-closed
TODO.md item. Two candidate files were submitted to fill the gap. Testing
them against the emulator surfaced three real problems before they were
usable:

1. `floatsidf.c` called `__floatunsidf` with no prototype in scope, which
   is a hard error under C99 in GCC 14 (`-Wimplicit-function-declaration`
   defaults to an error) -- it wouldn't even compile.

2. Both files declared their parameter as `int`/`unsigned int` (16 bits on
   this target). `__floatsidf`/`__floatunsidf` are libcalls GCC emits for
   *any* integer-to-double conversion, always after widening the source to
   SImode (32 bits, `long` here) -- confirmed by compiling `double d = vi;`
   for a 16-bit `volatile int vi` and finding it calls `__floatsidf` with
   the value split across two registers (r1:r2, big-endian pair), exactly
   as it does for a real 32-bit `long`. A function that only reads a single
   16-bit parameter only consumes r1 -- the high (sign-extension) word of
   that pair -- so `double x = some_16_bit_int;` came out as `0.0` for any
   positive value and `-1.0` for any negative one. Confirmed with a minimal
   regression case before fixing it. Fixed by changing both parameters to
   `long`/`unsigned long`, matching the actual SImode libcall ABI.

3. Widening the parameter to 32 bits exposed a second gap: `floatunsidf.c`'s
   digit decomposition only extracted 5 decimal digits (`idigit[]` covered
   10000s down to 10s, i.e. enough for the 16-bit range 0-65535 only). A
   true 32-bit value (anything from a real `long`/`unsigned long`, not just
   a widened 16-bit `int`) needs up to 10 digits. Rewrote the decomposition
   to extract all 10 digits against a `pow10[]` table (now needing 32-bit
   division, already available via `_udivsi3` per `t-tms9900`), tracking the
   actual significant-digit count directly instead of a derived-by-position
   "p" value, and reusing the same base-100 pairing/exponent-bias math as
   `atof.c`'s already-correct ASCII-to-TI-real conversion (used throughout
   to cross-check: digit-by-digit hand derivation against `atof.c`'s logic
   for several values, both by hand and against a host-compiled copy of the
   same C code, and in the emulator, comparing the new functions' output
   against GCC's own compile-time-correct double literals via `==`, which
   exercises `__eqdf2`/`d_compare` independently).

4. The first rewrite of that decomposition used `int v[14] = {0};` to hold
   the digits and a loop to right-shift them by one slot when padding was
   needed. Both are loop *shapes* GCC's `-Os` loop-idiom pass recognizes
   and replaces with a call -- `memset` for the zero-fill, `memmove` for
   the shift -- and neither symbol exists on this freestanding target, so
   `libgcc.a` built but failed to *link* downstream
   (`undefined reference to 'memset'`/`'memmove'`) the moment anything
   actually called `__floatunsidf`. Not caught by compiling the file alone;
   only surfaced running the real `install.sh` build end to end and linking
   a test against the resulting `libgcc.a`. Fixed by dropping the shift
   entirely (the digit count and required padding are both known before
   any digit is stored, so digits are written directly to their final
   slot) and only ever writing array slots that get an explicit value
   (no bulk zero-fill -- trailing positions are substituted with a literal
   `0` at the read side via a bounds check instead).

With those four fixes, both functions were verified correct in the
emulator across zero, positive/negative, 16-bit-boundary (32767, -32768,
65535) and 32-bit-only values (123456789, 4294967295, 1234567890,
`LONG_MIN`, `ULONG_MAX`), at `-O0`, `-O2` and `-Os`, linked against a
`libgcc.a` built by the unmodified `install.sh` (not just compiled
stand-alone against an already-installed compiler -- the memset/memmove
problem above only showed up that way).

An earlier version of the digit-indexing rewrite (reading each digit on
demand via repeated division against `pow10[]` in a small `digit_at()`
helper, rather than an array built once) produced wrong results for
several 32-bit-only values (100000, 4294967295, 1234567890) when compiled
at `-Os` -- the exact values that needed the full 10-digit path. A
host-compiled copy of the identical C code produced the correct output
for all of them, ruling out an algorithm bug; adding diagnostic globals to
the TMS9900 build (to read back intermediate state) made the failure
disappear, the same heisenbug signature as the `-O1` bug below. Not
root-caused -- replaced instead with the simpler array-based version
described in point 4, which hasn't reproduced it.

`__floatsidf` fails at `-O1` only, for every negative input (confirmed down
to `__floatsidf(-5)`): the final in-place negation of the result's
exponent and first mantissa byte through a `char *` comes out with the
mantissa byte correct but the exponent byte wrong. Traced by hand through
the `-O1` asm: the compiler computes the correct complemented exponent
byte into the high half of a register via `sra`/`swpb`/`inv`, but then
discards that half and keeps the low half (the complement of an unrelated,
previously-zero byte) when it shifts the two halves back together with
`sla`/`soc` -- a byte-tracking bug in the same general family as the
subreg double-swap and the `-O2` word-coalescing bug above (the backend
merging adjacent sub-word stores into word-level bit tricks and losing
track of which byte is which), but a distinct trigger from either. Only
reproduces for a *global* function with this exact shape (a local `double`
assigned from a call, then two of its bytes rewritten through a `char *`)
-- the same logic inlined, or in a `static` function, compiles correctly.
Not root-caused in the backend. Worked around with
`__attribute__((optimize("Os")))` directly on `__floatsidf`, and moot in
practice anyway since `t-tms9900`'s `LIBGCC2_CFLAGS += -Os` already forces
every libgcc file (these two included) to build at `-Os` regardless of
whatever optimization level a user's own program is compiled at.
