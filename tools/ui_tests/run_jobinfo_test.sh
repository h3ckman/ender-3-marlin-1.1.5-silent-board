#!/bin/sh
# Host test for the status screen's job info (Marlin/src/feature/job_info.*).
# Builds the real job_info.cpp against small stubs, then streams a Cura G-code file
# through it the way the SD reader does, with a simulated clock, and prints what the
# status screen would show at each layer.
#
# Usage: tools/ui_tests/run_jobinfo_test.sh FILE.gcode [slowdown]   (slowdown: real/Cura time, default 1.9)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
SRC="$HERE/../../Marlin/src"
W=$(mktemp -d "${TMPDIR:-/tmp}/jobinfo.XXXXXX")
mkdir -p "$W/feature" "$W/inc" "$W/core" "$W/module"
cp "$SRC/feature/job_info.h" "$SRC/feature/job_info.cpp" "$W/feature/"
cat > "$W/inc/MarlinConfigPre.h" <<'H'
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#define ENABLED(X) defined_##X
#define defined_ENDER_STATUS_SCREEN 1
#define PSTR(s) (s)
typedef const char *PGM_P;
#define strlen_P strlen
#define strncmp_P strncmp
#define strcasecmp_P strcasecmp
#define _MIN(a,b) ((a)<(b)?(a):(b))
H
cat > "$W/inc/MarlinConfig.h" <<'H'
#pragma once
#include "MarlinConfigPre.h"
H
cat > "$W/core/millis_t.h" <<'H'
#pragma once
typedef uint32_t millis_t;
H
cat > "$W/module/printcounter.h" <<'H'
#pragma once
#include <stdint.h>
struct FakeTimer { uint32_t now = 0; uint32_t duration() const { return now; } };
extern FakeTimer print_job_timer;
H
cat > "$W/module/planner.h" <<'H'
#pragma once
#include <math.h>
#define LROUND lroundf
enum { X_AXIS, Y_AXIS, Z_AXIS, E_AXIS };
struct FakePlanner { float mm_per_step[4] = { 0.0125f, 0.0125f, 0.0025f, 0.0107f }; };   // 80/80/400/93 steps/mm
inline FakePlanner planner;
H
c++ -std=c++17 -O1 -Wall -I"$W" -o "$W/test" "$W/feature/job_info.cpp" "$HERE/test_jobinfo.cpp"
"$W/test" "$@"
rm -rf "$W"
