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
