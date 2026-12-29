#!/usr/bin/env bash
#
# mayhem/build.sh — builds hagl's four fuzz harnesses (sanitized, DWARF 3, with -standalone
# reproducers) and upstream's own greatest unit tests (normal flags, for mayhem/test.sh).
# hagl has no build step of its own for this: its sources are compiled directly, with the stub
# HAL from tests/ (no display backend), as upstream's tests/Makefile does.
set -euo pipefail

# clang rejects SOURCE_DATE_EPOCH='' (empty) — it must be unset or a valid integer.
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
B="$SRC/build"            # objects (*.o, *.a, *.out are gitignored upstream)
mkdir -p "$B/fuzz" "$B/tests"

# Library sources: everything but hagl.c (needs a hardware backend), hsl.c and rgb888.c (unused).
LIB="hagl_polygon hagl_bitmap hagl_hline hagl_vline hagl_pixel hagl_color hagl_clip hagl_line \
hagl_rectangle hagl_triangle hagl_circle hagl_ellipse hagl_blit hagl_char hagl_image fontx tjpgd rgb565"
INC="-I$SRC/tests -I$SRC/include"
# hagl.h: fonts bigger than 6x9 need HAGL_CHAR_BUFFER_SIZE; FONTX allows glyphs up to 255x255 at 16 bit.
DEFS="-DHAGL_CHAR_BUFFER_SIZE=(255*255*2)"

# 1) The library, sanitized, as two static archives: one with libFuzzer coverage instrumentation
#    (-fsanitize=fuzzer-no-link, for the fuzzer binaries) and one without (for -standalone).
rm -f "$B/libhagl_fuzz.a" "$B/libhagl_plain.a"
for variant in fuzz plain; do
  cov=""; [ "$variant" = fuzz ] && cov="-fsanitize=fuzzer-no-link"
  mkdir -p "$B/$variant"
  objs=()
  for s in $LIB; do
    $CC $SANITIZER_FLAGS $DEBUG_FLAGS $cov -O1 $DEFS $INC -c "$SRC/src/$s.c" -o "$B/$variant/$s.o"
    objs+=("$B/$variant/$s.o")
  done
  llvm-ar rcs "$B/libhagl_$variant.a" "${objs[@]}"
done

# 2) Harnesses: fuzzer binary + standalone reproducer; LeakSanitizer off at build time.
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$B/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/standalone_main.o"
for h in fuzz_fontx fuzz_jpeg fuzz_blit fuzz_draw; do
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link -O1 $DEFS $INC -c "$SRC/mayhem/harness/$h.c" -o "$B/$h.o"
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$B/$h.o" "$B/libhagl_fuzz.a" "$B/lsan_off.o" \
      -lm -o "$SRC/$h"
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS -O1 $DEFS $INC -c "$SRC/mayhem/harness/$h.c" -o "$B/$h-plain.o"
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS "$B/$h-plain.o" "$B/standalone_main.o" "$B/libhagl_plain.a" "$B/lsan_off.o" \
      -lm -o "$SRC/$h-standalone"
done

# 3) Upstream's unit tests, NORMAL flags (no sanitizers), run by mayhem/test.sh.
SRCS="$(for s in hagl_polygon hagl_bitmap hagl_hline hagl_vline hagl_pixel hagl_color hagl_clip hagl_line \
hagl_rectangle hagl_triangle hagl_circle hagl_ellipse hagl_blit rgb565; do printf '%s ' "$SRC/src/$s.c"; done)"
T="$SRC/tests"
tcc() { # tcc <name> <sources...>
  local n="$1"; shift
  $CC -O0 -Wall $COVERAGE_FLAGS -I"$T" -I"$SRC/include" -o "$B/tests/$n.out" "$@" -lm $COVERAGE_FLAGS
}
for n in fill_polygon polygon fill_rectangle rectangle pixel line hline vline circle ellipse fill_ellipse blit; do
  tcc test_$n "$T/test_$n.c" "$T/save_image.c" $SRCS
done
tcc test_clip "$T/test_clip.c" $SRCS
tcc test_fontx "$T/test_fontx.c" "$SRC/src/fontx.c"
tcc test_char "$T/test_char.c" "$T/save_image.c" "$SRC/src/hagl_char.c" "$SRC/src/fontx.c" $SRCS
tcc test_fps "$T/test_fps.c"
tcc test_aps "$T/test_aps.c"
tcc test_color "$T/test_color.c" "$SRC/src/hagl_color.c" "$SRC/src/hagl_bitmap.c" "$SRC/src/rgb565.c"
