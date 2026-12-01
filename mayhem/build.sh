#!/usr/bin/env bash
#
# mayhem/build.sh — build the pcsx-redux fuzz harnesses and the support-layer test suite.
#
# Runs inside the commit image (mayhem/Dockerfile) as `mayhem` in /mayhem. The base image
# (ghcr.io/savantenvs/base) already exports the build contract — use these, don't redefine:
#   CC, CXX             stock clang / clang++
#   LIB_FUZZING_ENGINE  -fsanitize=fuzzer   (link into each harness that has a LLVMFuzzer entry)
#   SANITIZER_FLAGS     -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
#                       (ASan + UBSan, both set to HALT — so Mayhem catches memory AND UB defects)
#   DEBUG_FLAGS         -g -gdwarf-3   (DWARF debug info — always on for fuzz/standalone builds,
#                       independent of the sanitizer off-switch; DWARF version must be < 4)
#   RUST_DEBUG_FLAGS    -C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3
#                       (thread through RUSTFLAGS on every cargo-fuzz build)
#   GO_DEBUG_FLAGS      -gcflags=all=-N -l
#                       (thread through go build / go-fuzz-build so the linked ELF keeps symbols)
#   SRC                 /mayhem (the repo source)
#
# Contract: build EVERYTHING here — one runnable binary per fuzz harness, AND the project's test
# suite (so mayhem/test.sh only has to RUN it, never compile). Keep it ADDITIVE (build upstream as
# upstream documents; don't edit upstream files). IMPORTANT: build the PROJECT ITSELF with
# $SANITIZER_FLAGS and $DEBUG_FLAGS (not just the harness) so the fuzzed code is instrumented
# AND carries DWARF < 4 symbols — otherwise ASan/UBSan only see the harness, not the library
# you're trying to find bugs in, and backtraces won't resolve project source lines. Build the TEST
# suite with the project's NORMAL flags (a clean, independent build) so test.sh stays an honest
# functional oracle and won't false-fail on benign UB. Leave the test binary/runner where test.sh
# expects it.
set -euo pipefail

# clang rejects SOURCE_DATE_EPOCH='' (empty) — it must be unset or a valid integer.
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

# Build knobs come from the ENVIRONMENT (overridable), with sane defaults — no if-statements,
# just parameter-expansion fallbacks. Default sanitizers are the base's ASan+UBSan (halting); override
# per build via the Dockerfile's `--build-arg SANITIZER_FLAGS="..."`.
# NB: SANITIZER_FLAGS uses `=` (no colon) on purpose — `=` only fills when the var is UNSET, so an
# explicit EMPTY value (`--build-arg SANITIZER_FLAGS=`) is honored and builds with NO sanitizers
# (useful when you want the program's natural crash / full backtrace, not an ASan report). The other
# knobs use `:=` (default on empty too). MAYHEM_JOBS sets build parallelism (falls back to nproc).
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
# DEBUG_FLAGS carries DWARF debug info INDEPENDENTLY of the sanitizer off-switch (so an empty
# SANITIZER_FLAGS still yields DWARF symbols). DWARF MUST be < 4 (Mayhem triage can't read >=4); clang-19's
# plain `-g` emits DWARF-5, so `-gdwarf-3` is explicit. Apply $DEBUG_FLAGS to the fuzz/harness/standalone
# builds (NOT the test/oracle build). Rust/Go carry the same intent via their language flags below.
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${RUST_DEBUG_FLAGS:=-C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3}"
: "${GO_DEBUG_FLAGS:=-gcflags=all=-N -l}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
# COVERAGE_FLAGS: empty by default → no effect on the normal oracle build. Set it via the Dockerfile's
# `--build-arg COVERAGE_FLAGS="-fprofile-instr-generate -fcoverage-mapping"` to instrument the TEST
# build for source-coverage measurement (how much of the project the test suite actually exercises —
# a quality signal for the oracle; complements the anti-reward-hack sabotage check). APPEND it to the
# test build's compile+link flags in step 3 (NOT the fuzz build); after `test.sh` runs, merge with
# `llvm-profdata` and report with `llvm-cov`. Empty value is honored (`=`, not `:=`).
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS RUST_DEBUG_FLAGS GO_DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

# pcsx-redux's own Makefile builds the whole emulator (SDL3, ffmpeg, libuv, LuaJIT, imgui, ...).
# The fuzz targets cover the dependency-light support layer the CLI tools and the emulator share
# (src/support, src/supportpsx, src/core/mdec-decoder.cc), whose sources are listed in the
# Makefile's SUPPORT_SRCS; we compile exactly those directly, plus the bundled third_party code
# they need (fmt, ucl, iec-60908b, zlib), all from git submodules checked out with the repo.
OBJ=objs/mayhem      # gitignored by upstream (objs/)
BIN=bins/mayhem      # gitignored by upstream (bins/)
mkdir -p "$OBJ" "$BIN"

INC="-I. -Isrc -Ithird_party -Ithird_party/ELFIO -Ithird_party/fmt/include -Ithird_party/magic_enum/include \
 -Ithird_party/PEGTL/include -Ithird_party/ucl -Ithird_party/ucl/include -Ithird_party/zlib -Ithird_party/expected/include \
 -Ithird_party/googletest/googletest/include -Ithird_party/googletest/googletest"
CXXSTD="-std=c++2b -fbracket-depth=4096"

PROJ_SRCS="src/support/container-file.cc src/support/cpu-features.cc src/support/file.cc src/support/md5.cc
 src/support/mem4g.cc src/support/zfile.cc src/support/zip.cc src/support/gnu-c++-demangler.cc
 src/supportpsx/adpcm.cc src/supportpsx/binloader.cc src/supportpsx/dct.cc src/supportpsx/iec-60908b.cc
 src/supportpsx/iso9660-builder.cc src/supportpsx/ps1-packer.cc src/supportpsx/psyq-obj.cc src/supportpsx/sf2.cc
 src/supportpsx/spu-sample-layout.cc src/supportpsx/spusample.cc src/supportpsx/stb-vorbis.cc src/supportpsx/str.cc
 src/supportpsx/ucl-utils.cc src/supportpsx/rootkey.cc src/supportpsx/fundamental.cc src/core/mdec-decoder.cc
 src/cdrom/ppf.cc"
# UCL's match finder reads 16-bit hash keys at odd addresses by design (HEAD2 in ucl_swd.ch); that
# trips UBSan's alignment check on every compression, and it forms "NULL + 0" pointers on empty
# input (pointer-overflow); ONLY those two checks are relaxed, for the bundled UCL sources only.
UCL_SRCS="third_party/ucl/src/n2e_99.c third_party/ucl/src/alloc.c third_party/ucl/src/n2e_ds.c"
TP_SRCS="third_party/fmt/src/os.cc third_party/fmt/src/format.cc
 $(ls third_party/iec-60908b/*.c)
 $(for f in adler32 compress crc32 deflate infback inffast inflate inftrees trees uncompr zutil; do echo third_party/zlib/$f.c; done)"

# compile <objdir> <cflags> <src...>: one object per source, in parallel.
compile() {
  local dir="$1" flags="$2"; shift 2
  printf '%s\n' "$@" | xargs -P "$MAYHEM_JOBS" -I{} bash -c '
    s="{}"; o="'"$dir"'/${s%.*}.o"; mkdir -p "$(dirname "$o")"
    case "$s" in
      *.c)  $CC  '"$flags"' '"$INC"' -c "$s" -o "$o" ;;
      *)    $CXX '"$CXXSTD"' '"$flags"' '"$INC"' -c "$s" -o "$o" ;;
    esac'
}
objs() { local dir="$1"; shift; for s in "$@"; do s="${s%.*}"; echo "$dir/$s.o"; done; }

# 1) The project, sanitized + coverage-instrumented; bundled third-party code sanitized only.
FZ="$OBJ/fuzz"
compile "$FZ" "-O1 $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link" $PROJ_SRCS
compile "$FZ" "-O1 $SANITIZER_FLAGS $DEBUG_FLAGS" $TP_SRCS
compile "$FZ" "-O1 $SANITIZER_FLAGS -fno-sanitize=alignment,pointer-overflow $DEBUG_FLAGS" $UCL_SRCS
$CXX $CXXSTD -O1 $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$FZ/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$FZ/standalone_main.o"
rm -f "$FZ/libsupport.a"
llvm-ar rcs "$FZ/libsupport.a" $(objs "$FZ" $PROJ_SRCS $TP_SRCS $UCL_SRCS)

# The command line tools that parse untrusted files (tools/<tool>/<tool>.cc, which upstream links
# against the same support objects), each with its main renamed <tool>_main so fuzz_<tool> can drive it.
# midi2spd.cc holds the TinySoundFont implementation (third_party/tsf.h, via midi-converter.h), which
# calls its typed stream callbacks through a generic `int (*)(void*, ...)` pointer on every read; that
# trips UBSan's -fsanitize=function on every input, so ONLY that check is relaxed, for that object only.
TOOLS="mdec xmconv modconv midi2spd"
for t in $TOOLS; do
  mkdir -p "$FZ/tools/$t"
  relax=""; [ "$t" = midi2spd ] && relax="-fno-sanitize=function"
  $CXX $CXXSTD -O1 $SANITIZER_FLAGS $relax $DEBUG_FLAGS -fsanitize=fuzzer-no-link $INC -Dmain=${t}_main \
    -c tools/$t/$t.cc -o "$FZ/tools/$t/$t.o"
done

# 2) The harnesses: a libFuzzer binary and a run-once -standalone reproducer each.
for h in mayhem/harnesses/fuzz_*.cc; do
  n="$(basename "$h" .cc)"
  extra=""
  t="${n#fuzz_}"; [ "$t" = mdec_tool ] && t=mdec
  [ -f "tools/$t/$t.cc" ] && extra="$FZ/tools/$t/$t.o"
  $CXX $CXXSTD -O1 $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link $INC -c "$h" -o "$FZ/$n.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$FZ/$n.o" $extra "$FZ/lsan_off.o" "$FZ/libsupport.a" -lm -lpthread -o "$BIN/$n"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$FZ/$n.o" $extra "$FZ/standalone_main.o" "$FZ/lsan_off.o" "$FZ/libsupport.a" -lm -lpthread -o "$BIN/$n-standalone"
done

# 3) Upstream's own gtest suites for the support layer (tests/support, tests/supportpsx: the ones
#    that do not need the full emulator), with normal flags, linked as one runner for test.sh.
TS="$OBJ/test"
TEST_SRCS="tests/support/binstruct.cc tests/support/circular.cc tests/support/gnu-c++-demangler.cc
 tests/support/hashtable.cc tests/support/list.cc tests/support/md5.cc tests/support/tree.cc
 tests/supportpsx/fundamental.cc tests/supportpsx/ps1-packer-overlap.cc tests/supportpsx/psyq-obj.cc
 tests/supportpsx/rootkey.cc tests/supportpsx/sf2.cc tests/supportpsx/sf3.cc tests/supportpsx/str.cc
 third_party/googletest/googletest/src/gtest-all.cc third_party/googletest/googletest/src/gtest_main.cc"
compile "$TS" "-O1 $COVERAGE_FLAGS" $PROJ_SRCS $TP_SRCS $UCL_SRCS $TEST_SRCS
$CXX $COVERAGE_FLAGS $(objs "$TS" $PROJ_SRCS $TP_SRCS $UCL_SRCS $TEST_SRCS) -lm -lpthread -o "$BIN/support-tests"
echo "build.sh: done"
