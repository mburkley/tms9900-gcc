tms9900-gcc: TI 99 cross compiler backend for gcc
=================================================
This repo contains the **gcc cross-compiler for TMS9900**.
It was created from files posted
by insomnia and others to atariage [here][1].
There had been a number of patches posted to the gcc-for-the-ti thread and this
repo consolidates these patches into one consistent package.

This README is aimed at users of the compiler. If you're working on the
backend itself, see [DEVLOG.md](DEVLOG.md) for implementation-level notes
on individual fixes, and [TODO.md](TODO.md) for deferred work.

The latest major versions (2.x) are based on [gcc-14.2.0][8] and
[binutils-2.44][9].

Older major versions (1.x) are based on [gcc-4.4.0][2] and
[binutils-2.19.1][3].

The development blog is [here][7].

Repo structure
--------------
In order to avoid having to commit the entire codebase for gcc and binutils
(over 200MB), this repo maintains only the differences required to enable
tms9900 support.  This differences are much smaller.

Patch files are archived in the main branch which are used by an install script
to create modified sources for gcc and binutils.

The branch **main** in the repo contains the latest scripts and patch files for versions 1.x and 2.x.
The patch files are:
* binutils-2.44-tms9900-2.2.patch
* gcc-14.2.0-tms9900-2.2.patch
* binutils-2.19.1-tms9900-1.15.patch
* gcc-4.4.0-tms9900-1.35.patch

Patch files are cumulative.  The latest version of the patch file includes all
previous updates as well.  Only the latest patch file is stored in the repo.
The install script will find the latest patch and apply it.  It will also ask which
version of gcc you want to use, or you can add a 1 or 2 parameter to specify 1.x or 2.x

User download and install
-------------------------
For users that just want to use the compiler, please follow these steps to clone
the main branch and install build tools. You will need a recent version of gcc
installed.

```
git clone git@github.com:mburkley/tms9900-gcc.git
sudo apt install build-essential libgmp-dev libmpfr-dev
cd tms900-gcc
./install.sh <target>
```

 where `<target>` is your desired install directory
(/usr/local/tms9900-gcc for example)

If you've run `install.sh` before, I recommend that you delete the `build`
directory first, especially if you're switching between version 1 and
version 2 -- a leftover build from a previous run can cause the new one
to skip steps it thinks it's already done.

Release Notes - current
-----------------------
gcc patch 2.2 (gcc version gcc-14.2.0)
* Fixed byte (QImode) values being read from the wrong half of a register.
  A byte lives in the high half of a TMS9900 register, but gcc could reuse a
  byte register as a word, or a word register as a byte, without moving the
  data (eg `andi r3,>7` applied to a byte held in the high half, or a shift
  count taken from the wrong byte).  TARGET_CAN_CHANGE_MODE_CLASS now refuses
  mode changes between a byte and a wider mode in a register, and
  TARGET_LEGITIMATE_COMBINED_INSN stops combine creating such subregs.  The
  older REG_OFFSET-based subreg adjustments are disabled, since they misfired
  on correct code once this was in place.
* Fixed byte loop counters never reaching zero (eg `for (i = n; i != 0; i--)`
  with an `unsigned char i`): the flag-setting byte arithmetic patterns now
  end with `movb rN,rN`, so the status bits reflect the byte and not the
  whole word.
* SHIFT_COUNT_TRUNCATED is now 0, and the cbranch patterns have proper
  operand constraints (fixes an internal compiler error).
* Added test/test_qimode.c.  t_mask_shift and t_count_down_index fail with
  patch 2.1 at -O2 and -Os.
* Fixed a compiler crash comparing a division result to a floating point
  literal (eg `(double)(a/b) >= 1.0`) at `-Os` and above
* Fixed a bug in functions taking variable arguments (eg `sprintf`) that
  could corrupt data, at `-O1` and above
* Fixed a `switch` statement compiled into a jump table branching to the
  wrong place
* Fixed a bug that could store the wrong value in a `char` struct field,
  at `-O1` and `-Os`
* Implemented `__floatsidf`/`__floatunsidf` (`int`/`long` to `double`
  conversion) in libgcc -- a plain `double x = some_int;` previously
  failed to link

binutils patch 2.2 (binutils version binutils-2.44)
* Ported bfd, gas, ld and opcodes tms9900 support to binutils-2.44, using the
  modern `tms9900_elf32_vec` bfd target-vector naming convention
* Fixed a long-standing binutils build-ordering bug where a fresh build could
  fail with "'return' with no value" errors in the generated `eelf32tms9900.c`
  -- `install.sh` now detects and retries this automatically
* fix: retain relocations in the final ELF with `--emit-relocs`/`-q`, and set
  `TEMPLATE_NAME=elf` so the 2.44 linker maps segments instead of warning
* `install.sh` now prompts (or takes a command-line argument) to choose between
  the gcc-4.4.0/binutils-2.19.1 and gcc-14.2.0/binutils-2.44 toolchain pairs
* `install.sh` now builds with `make -j` (parallel across all CPU cores) instead
  of single-threaded
* Fixed a disassembler opcode-table misalignment that made it decode `idle`
  as `rset`, and every opcode after it (`rtwp`/`ckon`/`ckof`/`lrex`) one
  slot early
* Fixed the linker placing `.text.startup` (where gcc puts `main` at `-O2`)
  ahead of the cartridge header, which produced a malformed cartridge for any
  program built with `-O2` or `-Os`

binutils patch 1.15 (binutils-2.19.1)
* fix: level 4 disassembler table misalignment (`idle`/`rset`/`rtwp`/`ckon`/`ckof`/`lrex` decoded one slot early)
* fix: retain relocations in the final ELF when linking with `--emit-relocs`
* fix: emit program headers for linked executables

gcc patch 1.35 (gcc-4.4.0)
* add two more tests that cover long modulo
* sign fix for long modulo
* fix for signed division on longs
* added two tests that reproduced the issue

Release Notes - historical
--------------------------

gcc patch 2.1 (gcc version gcc-14.2.0)
* Ported the tms9900 backend to gcc-14.2.0
* `install.sh` now automatically fetches GCC's GMP/MPFR/MPC/ISL build
  prerequisites, so a fresh build no longer fails with a
  "Building GCC requires GMP 4.2+, MPFR 3.1.0+ and MPC 0.8.0+" configure error
* Fixed a code generation bug where a computed goto through a table of label
  pointers (`goto *table[i]`) could branch to the wrong address
* Fixed a missing libgcc helper that caused link errors ("undefined reference
  to `__divmodstart`/`__divmodend`") for any program using 32-bit (long)
  division or modulo
* Fixed a 32-bit value getting silently corrupted when moved between
  overlapping register pairs (eg as part of passing it to a libcall)
* Fixed variadic (`...`) arguments beyond the named parameters being passed
  in registers the callee never reads, instead of on the stack where
  `va_arg` expects to find them
* Fixed a shift left by exactly 2, and a variable shift by exactly 16,
  each silently computing the wrong result (or no shift at all) due to
  how this CPU encodes a shift count of zero
* Fixed truncating a 16-bit value down to 8 bits sometimes reading the
  wrong byte (eg multiplying two negative `char`s could return garbage)
* Fixed bitfield reads/writes losing data to neighbouring fields in the
  same byte or word (an AND-with-mask step was being silently dropped)
* Fixed the standalone `elf2cart`/`elf2ea5` tools (used to produce a
  runnable cartridge image) finding the wrong internal table and
  silently skipping RAM initialisation, which could manifest as
  anything from wrong values to a crash at startup
* Ported forward the `__TMS9900_PATCH_MAJOR__`/`__TMS9900_PATCH_MINOR__`
  patch-level query macros
* Fixed `%` (modulo) returning a remainder with the wrong sign whenever the
  dividend was negative
* Fixed floating point constants (eg `double x = 3.14;`) being encoded as
  IEEE-754 instead of the console ROM's radix-100 format, and ported the
  `__DBL_*__` float.h macro fixes from gcc-4.4.0
* Ported double-precision `+ - * /` and comparisons (which call the console
  ROM) to gcc-14, along with the ASCII/TI-real conversion helpers.  These
  restore the workspace with `lwpi >8300` (override with
  `-DPROGRAM_WORKSPACE`); float (single precision), int/double conversion
  and negating a double are not supported, as in gcc-4.4.0
* Fixed R13-R15 not being saved by functions that use them, which silently
  corrupted values held in those registers by a caller
* Fixed tail calls being emitted as `bl` instead of `b`, which returned into
  whatever followed the call (most tests crashed at `-O2`)
* Fixed branch-range estimation (some instructions reported the wrong
  length), which could produce out-of-range short jumps at `-O2`
* Fixed an internal compiler error on `*Rn+` addressing of 32-bit values
* Added `__ashlsi3`, `__ashrsi3` and `__lshrsi3` (used at `-Os`), and fixed the
  right shifts, which were wrong for counts of 1-15
* Fixed a byte left in the wrong half of a register when combine dropped a
  zero/sign extend (wrong bitfield reads, `char` arguments and results at
  `-O2`), restoring the correction that gcc-4.4.0 had
* Fixed a signed 16x16->32 multiply using the unsigned `mpy` (negative
  operands), and a 32-bit load clobbering its own base register, both
  reachable at `-O2`
* Every unit test now passes at no optimisation, `-O2` and `-Os`
* Added unit tests for K&R char parameters, 32-bit shifts, widening multiply
  and division by 5; `test_float` now runs against the console ROM
  (`test/harness/994arom.bin`)
* C++ support is present but not yet extensively tested; C is the
  well-exercised path

binutils patch 1.12
* fix: adjust level 4 parse table (#79)
* fix: missing parse error entries for level 4 instructions
* fix: `curl` does not work properly

binutils patch 1.11
* Updates to `.texi` files
* Added `__attribute(fallthrough)` in switches where compiler was issuing an error

binutils patch 1.10
* No changes to 1.9 but includes the multi-def patch to avoid compile errors relating to `do_wide`

gcc patch 1.34
* fixed signed division by -32768, at least as far as the test harness expects
* added test harness for signed division
* added test harness for bitfields
* fix for return-and of unsigned chars and or-or-or of unsigned chars
* fix to build script (turn off docs) to resolve build failures, starting with bfd
    
gcc patch 1.33
* fix to some assembly setup functions in `lib1funcs.asm`
* remove dead code in `tms9900_subreg`
* rewrite `tms9900_operand_subreg_offset` - but it ended up pretty much the same as original
* add `ashlqi3` and `lshrqi3` - byte shift instructions. The word shifts were getting confused
* fix prototype of `divmod_u32` to unsigned arguments
* Fix sign of remainder in division and fixed direction of `rsubihi`

gcc patch 1.32
* Fixed left and right shifts by a byte variable
* Add extra check for zero to rotate by register and removed word alignment of byte constants
* Fixed problems with subtract word and byte (`rsubihi` insn)
* Refactored shift insns to take subregs properly into account
* Add `andhi` to shifts to fix int32 unit tests
* Added fix to `rsubihi` problem with label refs
* Fixed 32-bit integer initialisation
* Removed `cmphi`-`movhi` peephole
* Added test harness with emulated CPU and XOP 15 for traps
* Ensured all unit tests pass with and without optimisation
* Fixed unrecognised insn in initialisation of longs
* Disabled `cmphi` peephole and add fallthrough to binutils code
* Refactored `movsi` to not do highpart/lowpart on regs
* Add reg mov thru r0 to fix off-by-one-bug in byte sub

gcc patch 1.31
* Added build and install of elfutils (`elf2cart`, `elf2ea5` and `ea5split`) to `install.sh`
* Fix stack cleanup in `lib1funcs:div32`
* Changed `movsi` (32-bit word move) from insn to expand and corrected word order, 
* Fixed `mul32` unit test
* Fixed unaligned 16-bit fetches
* Added reg dead check to peephole
* Fixed `ashri` (arith shift right)
* Removed all tms9900 specific passes in compiler (more portable)
* Updated `config.guess` to detect arm64 architecture (for raspberry-pi 5)
* Updated several `.texi` files (newer TEXinfo is stricter)
* Updated patches to 1.31 for gcc and 1.11 for binutils
* Added separate ARM64 and AMD64 architectures in debian package build

gcc patch 1.30
* Pass constants as wides to `force_const_mem` to avoid assert in `combine.c:do_SUBST`
* Added calls to correct byte order on all byte and word arith and move
* Changed inline debug to dump entire insn not just operands
* Removed wrongly associative constraints on subtract
* Added separate reg constraints to `addhi3`, `andhi3`, `subhi3` to allow longer lengths for subreg offset fixes
* Added more unit tests
* Removed constraints in `movqi` - causes assert in reload
* Added 32 bit shift operations
* Marked R0 as fixed so allocator won't use it
* Added reg saves in `lib1funcs` as some regs were being trampled

gcc patch 1.29
* Add function to `swpb` before or after `MOV[B]` if subreg offset seen
* Fix operand count for `one_cmpl` ops
* Changed compare insns `cmphi` and `cmpqi` to be `insn_and_split`
* Added peepholes to remove `SRL Rx,8 ; SWPB`
* Added R12 thru R15 to save regs to improve general reg availability
* Added literal constants for `movqi` and `movhi` to avoid `LI` to a scratch reg
* Removed `sub_const_hi` and associated peepholes
* Removed NEG from subtract operations that had reversed operands
* Added debugs to peepholes to find which ones are actually used

gcc patch 1.28
* Improve shift operations by moving shift count to R0
* Use R0 as a clobber in compare and other instructions
* Fix issue in mov QI where truncate from HI was missed
* Fix compare to zero by mov'ing to R0 instead of dest
* Added improved 32-bit divide and multiply libgcc functions from mrvan

gcc patch 1.27
* Revert SP to R10 and BP to R9
* Add case to `andhi3` to fix missed byte extend (bug manifested in libti99/vdp_bmcolor.c)
* Replace `SRL` with `SWPB` in `trunc`
* Added macros  `__TMS9900_PATCH_MAJOR__` and  `__TMS9900_PATCH_MINOR__` to query patch level

gcc patch 1.26
* Fix the regression where R11 is not saved
* Make R15 fixed so compiler does not try to save it

gcc patch 1.25
* Uses TI float format internally for floats and doubles
* libgcc now includes floating point operations to call console ROM routines
    * **NOTE** Do not include libgcc if you don't want any dependency on console ROM
* Moves stack pointer from R10 to R15 and base pointer from R9 to R14
    * This change allows R1-R10 to be used as general regs which improves
performance
    * **NOTE** Check your crt0.asm file to ensure it is setting up R15 as the
    * stack pointer and not R10 which was used previously
* Fixes byte compares
* Fixes immediate AND and OR operations on byte values
* Fixes shift of long by a variable
* Removes insns relating to 32-bit arithmetic and shift
    * The compiler emits 16-bit instructions to perform these
* Includes more unit tests for bytes, shorts, longs and floats

gcc patch 1.24
* Fixes OR operation clearing the value of a byte
* Fixes initialisation of a long
* Fixes string init with a value longer than 1024 bytes

gcc patch 1.23 
* Fixes stack frame saved register and local variable space allocation

Implementation Notes
====================

Compiler switches
-----------------
For optimised builds use `-O2` for speed or `-Os` for size as usual.

`-fno-function-cse` is recommended to prevent loading label addresses in to
registers before branch.

`-fomit-frame-pointer` is recommended if using inline assembly that uses all
registers as otherwise gcc will complain that R9 is not available.  This
shouldn't be needed if building optimised for size since gcc omits frame
pointers anyway in that case.

`-fno-peephole2` disables peephole optimisations.  This shouldn't be necessary 
under normal circumstances, but if you encounter a compiler error, adding this
switch may help avoid it.

`-minline_rtl` will add RTL insn dumps into the assembly output.

Integer types supported
-----------------------

Arithmetic (+,-,*,/,%), shift (<<,>>) and bitwise (&,|,^) operations are supported
as normal for any of the following supported C-types which can declared as either signed or unsigned:
* char - 8-bits
* short - 16-bits
* int - 16-bits
* long - 32-bits

The following types are not supported:
* long long - 64-bits

Register allocation
-------------------
The latest version of tms9900-gcc uses the following register allocations:
* R0 - reserved for bit shift operations and internal use
* R9 - Base pointer for stack frames
* R10 - Stack pointer
* R11 - Function return pointer

The compiler will use R1-R8 and R12-R15 as general registers.  Parameters are
passed in registers starting from R1.

The compiler does not have any ability to emit any CRU instructions
(STCR,LDCR,SB,SBO,TB).  Inline ASM code that uses CRU instructions should save
R12.

The compiler no longer saves R13,R14 and R15 when entering a function.  If you are writing code that
will be invoked through a BLWP instruction, then you must save these regisers
before calling code that was generated by this compiler.

**NOTE** There is no stack overflow detection.  If using RAM at >2000 for BSS
and stack from >4000
make sure there is enough space for the stack grow downward without colliding
with the data.

Workspace area
--------------

By default code built with this compiler (e.g. libti99) has used >8300 as the
workspace address.  Please note that if you are using the console ROM routines
then these routines will use >8300 as a scratchpad area and will corrupt registers.  The
space at either >8380 or >83A0 can be used instead if using console ROM routines
and not running GPL.

Floating point types
--------------------

The following floating point types are supported:
* double - 64-bits (1.x and 2.x)
* float - 64-bits, same representation as double (1.x only -- not
  currently supported in 2.x/gcc-14.2.0)

By default, gcc for tms9900 will emit calls to floating point arithmetic
functions with parameters encoded in [TI99 floating point format][4] (64-bit/8-byte radix
100).  The libgcc library contains calls to console ROM routines to perform
arithmetic operations.  If your code does not contains any float or double
declarations, then no links to floating point libraries will be made.

If you don't use floats or doubles in your code, then no action is required.

If you do use floats or doubles and you want to use console ROM routines for
speed or to save space, then add `-lgcc` to your link command line (you may need
to provide the path to libgcc).

If you want to use floats but don't want to use console ROM routines, then you
will need to link to an alternative floating point emulation library.  Emulation
libraries typically expect
IEEE radix-2 floats, so use the compiler switch `-mno-ti99-float` to disable
floats to be formatted as TI floats.

**NOTE:** Don't link an object file that uses floats against libgcc if you are not using TI99
floating point format.  The results will be unpredictable.


Compiler developers
-------------------
For users that want to add new features or bug fixes, the directory `dev`
contains original and modified files to configure gcc for the tms9900, for
both the 1.x (`dev/gcc-4.4.0`, `dev/binutils-2.19.1`) and 2.x
(`dev/gcc-14.2.0`, `dev/binutils-2.44`) toolchain pairs.  Be sure
to make edits only to files in the `dev` directory, not the `build` directory, as
`build` is not under version control.

The `dev` directory contains only the files that have changed to support this
configuration.  The `-orig` counterpart of each `dev` directory (e.g.
`dev/gcc-4.4.0-orig`) contains the original versions of any changed files, or
a zero-length file for any new files (e.g. tms9900.md).  To build a
development version, you will need to either untar the matching upstream
archive over the `dev` directory and then do a git checkout, *or* move the `dev`
directory contents aside and then copy them over the untar'd sources, *or*
reapply the patch file to the untar'd sources.

If you are adding a new file under one of the `dev` directories, make sure to
touch a copy of the same file in its `-orig` counterpart and add both to
git.  You will need to use `git -f add` since the `dev` directory is
ignored by default to avoid listing all source files in gcc/binutils.

Once you have finished your changes, commit the changed files (not the entire
source tree) under the relevant `dev` directory and regenerate that patch file.
From the repo root (not the `build` directory):

```
cd dev
diff -ru gcc-14.2.0-orig gcc-14.2.0 | grep -v "Only in gcc-14.2.0" > ../gcc-14.2.0-tms9900-<ver>.patch
cd ..
```

(substitute `binutils-2.44`/`binutils-2.19.1`/`gcc-4.4.0` for whichever
toolchain you changed, and `<ver>` for the new patch version).  There is also
a `./mkpatches.sh` script that regenerates both the gcc and binutils patch
files for a version pair in one go (`./mkpatches.sh <gcc-dir> <gcc-ver>
<binutils-dir> <binutils-ver>`, run from the repo root) -- note that it
touches both patches and bumps gcc's `DATESTAMP`/`REVISION` even if you only
changed one side, so prefer the manual `diff -ru` above if you only want to
regenerate a single patch file.

Open issues
-----------

Open issues are tracked [here][6]

[1]: https://forums.atariage.com/topic/164295-gcc-for-the-ti/
[2]: https://ftp.gnu.org/gnu/binutils/binutils-2.19.1.tar.bz2
[3]: https://ftp.gnu.org/gnu/gcc/gcc-4.4.0/gcc-4.4.0.tar.gz
[4]: https://www.unige.ch/medecine/nouspikel/ti99/reals.htm
[5]: git@github.com:mburkley/tms9900-gcc.git
[6]: https://github.com/mburkley/tms9900-gcc/issues
[7]: https://tms9900-gcc.blogspot.com/2023/12/scope-gcc-versions-one-aspect-of.html
[8]: https://ftp.gnu.org/gnu/gcc/gcc-14.2.0/gcc-14.2.0.tar.gz
[9]: https://ftp.gnu.org/gnu/binutils/binutils-2.44.tar.bz2
