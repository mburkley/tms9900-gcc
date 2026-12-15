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
