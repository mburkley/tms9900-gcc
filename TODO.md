tms9900-gcc: deferred work
===========================
Tasks identified but deliberately deferred, out of scope of the work that
surfaced them. See [DEVLOG.md](DEVLOG.md) for implementation background.

- **Investigate the true upstream root cause of the varargs compensation
  bug** (gcc patch 2.2). The committed fix (`tms9900_frame_pointer_required()`
  in tms9900.cc) is verified working, but sidesteps rather than fixes the
  actual regression: generic GCC's computation of the "+N" stack-argument
  compensation for a register argument's address, which gcc-4.4.0 gets
  right even without a frame pointer and gcc-14 does not. Root cause is
  likely somewhere in `calls.cc` (shared across all GCC targets), not
  traced to a conclusion. Low priority -- the workaround has no known
  downside beyond 2 bytes of stack per affected function.

- **Check whether `JUMP_TABLES_IN_TEXT_SECTION` also needs to be set to
  `0` for gcc-4.4.0 (1.x) and gcc-13.2.0.** Both still have it set to `1`.
  Fixed for gcc-14.2.0 (2.x, gcc patch 2.2) after a user reported a
  `switch` statement compiled into a jump table still branching to the
  wrong place even after the PR #74 computed-`goto` fix -- a separate bug
  in where the jump-table data is placed, not in the branch instruction
  itself. Not yet confirmed whether 1.x is actually affected in practice.

- **Test [PR #92](https://github.com/mburkley/tms9900-gcc/pull/92).** Not
  yet reviewed or tested -- `gh` isn't available in this environment to pull
  its description/diff, so check it directly on GitHub first.

- **At `-O2`, merging adjacent char struct-field stores into one word
  store (`soc`/`sla`) can store the wrong byte in one half of the word.**
  Found while adding a regression test for the `left_col` double-swap bug
  (gcc patch 2.2) -- same test, same symptom, but reproduces identically
  before and after that fix, so it's a separate bug in a different
  optimization that only fires at `-O2`. `test/test_subreg_swap.c` fails
  at `-O2` for this reason; it passes at `-O0` and `-Os`. Not yet root
  caused.

- **At `-O1`, `__floatsidf` loses track of which half of a register holds
  which byte when negating a double's exponent in place, for any negative
  input.** Found while testing the submitted `floatsidf.c`/`floatunsidf.c`
  (gcc patch 2.2). A third instance of the same general class of bug as
  the two above (byte-store-to-word-op combine), but with its own
  trigger -- see DEVLOG.md. Doesn't reach the shipped library (libgcc
  always builds at `-Os`) and is worked around locally with
  `__attribute__((optimize("Os")))`, so low priority, but all three might
  share a fixable root cause in the same combine/peephole pass.

- **Add a real, linked/run unit test for the gcc patch 2.2 `real.cc` fix**
  (currently only covered by the compile-only
  `test/compileonly_decimal_double_cmp.c`). Blocked on `__floatsidf` until
  now; unblocked now that it's implemented.

- **At `-Os`, a digit-indexing rewrite of `__floatunsidf` that read each
  digit on demand via repeated division (instead of building an array
  once) produced wrong results for several 32-bit-only values, and the
  bug disappeared when diagnostic globals were added.** Found and worked
  around while implementing `__floatunsidf` (gcc patch 2.2) -- see
  DEVLOG.md. Not the version that shipped (the simpler array-based one
  doesn't reproduce it), so low priority, but worth keeping in mind if
  this backend ever needs to inline a small helper called twice per loop
  iteration against a lookup table again.
