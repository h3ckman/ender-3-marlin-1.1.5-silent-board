/**
 * Marlin 3D Printer Firmware
 * Copyright (c) 2026 MarlinFirmware [https://github.com/MarlinFirmware/Marlin]
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 */

#include "../inc/MarlinConfig.h"

#if ENABLED(ENDER_STATUS_SCREEN)

#include "job_info.h"
#include "../module/printcounter.h"
#include "../module/planner.h"

char JobInfo::name[22];
uint32_t JobInfo::cura_total, JobInfo::cura_elapsed, JobInfo::real_layer0, JobInfo::real_mark, JobInfo::last_duration;
uint16_t JobInfo::layer, JobInfo::layer_count, JobInfo::filament_cm,
         JobInfo::size_x, JobInfo::size_y, JobInfo::size_z, JobInfo::last_ratio_pct;
char JobInfo::layer_h[6];
static int16_t min_x, min_y;
JobInfo::Result JobInfo::result; // = NONE
bool JobInfo::show_done;
millis_t JobInfo::msg_ms, JobInfo::host_ms, JobInfo::tune_ms;
int8_t JobInfo::tune_heater;
uint8_t JobInfo::tune_cycle, JobInfo::tune_cycles;
int16_t JobInfo::tune_target, JobInfo::z_adj_steps;

int16_t JobInfo::z_adj_um() { return int16_t(LROUND(z_adj_steps * 1000.0f * planner.mm_per_step[Z_AXIS])); }

// Keep the part of the file name that matters: drop Cura's "CE3PRO_" prefix and the extension
void JobInfo::clean_name(char * const dst, const char * const fname, const size_t size) {
  const char *s = fname;
  if (!strncmp_P(s, PSTR("CE3PRO_"), 7)) s += 7;
  strlcpy(dst, s, size);
  char * const dot = strrchr(dst, '.');
  if (dot && (!strcasecmp_P(dot, PSTR(".gcode")) || !strcasecmp_P(dot, PSTR(".gco")) || !strcasecmp_P(dot, PSTR(".g"))))
    *dot = '\0';
}

void JobInfo::begin_preview() {
  cura_total = 0;
  layer_count = filament_cm = size_x = size_y = size_z = 0;
  min_x = min_y = 0;
  layer_h[0] = '\0';
}

void JobInfo::reset() {
  begin_preview();
  cura_elapsed = real_layer0 = real_mark = 0;
  layer = 0;
  z_adj_steps = 0;
  show_done = false;
}

// "-12.7" -> -13: a decimal rounded to a whole number, without pulling in strtod
static int16_t round_mm(const char *v) {
  const bool neg = *v == '-';
  if (neg) ++v;
  int16_t n = atoi(v);
  while (*v >= '0' && *v <= '9') ++v;
  if (*v == '.' && v[1] >= '5') ++n;
  return neg ? -n : n;
}

// If c starts with prefix p, point v at what follows
static bool starts(const char *c, PGM_P const p, const char * &v) {
  const size_t n = strlen_P(p);
  if (strncmp_P(c, p, n)) return false;
  v = c + n;
  return true;
}

void JobInfo::comment(const char * const c) {
  const char *v;
  const uint32_t now = print_job_timer.duration();
  if (starts(c, PSTR("LAYER:"), v)) {
    if (*v == '-') return;                    // Raft layers are negative
    const uint16_t n = atoi(v);
    if (n == 0) real_layer0 = now;
    layer = n + 1;
  }
  else if (starts(c, PSTR("TIME_ELAPSED:"), v)) {
    cura_elapsed = atol(v);
    real_mark = now;
  }
  else if (starts(c, PSTR("LAYER_COUNT:"), v))
    layer_count = atoi(v);
  else if (starts(c, PSTR("TIME:"), v)) {
    if (!cura_total) cura_total = atol(v);    // The header's total, not a later one
  }
  else if (starts(c, PSTR("Filament used:"), v)) {
    while (*v == ' ') ++v;
    uint16_t cm = uint16_t(atoi(v)) * 100;    // Whole meters
    while (*v >= '0' && *v <= '9') ++v;
    if (*v == '.') {
      if (v[1] >= '0' && v[1] <= '9') { cm += (v[1] - '0') * 10; if (v[2] >= '0' && v[2] <= '9') cm += v[2] - '0'; }
    }
    filament_cm = cm;
  }
  else if (starts(c, PSTR("Layer height:"), v)) {
    while (*v == ' ') ++v;
    strlcpy(layer_h, v, sizeof(layer_h));
  }
  else if (starts(c, PSTR("MINX:"), v)) min_x = round_mm(v);
  else if (starts(c, PSTR("MINY:"), v)) min_y = round_mm(v);
  else if (starts(c, PSTR("MAXX:"), v)) size_x = round_mm(v) - min_x;
  else if (starts(c, PSTR("MAXY:"), v)) size_y = round_mm(v) - min_y;
  else if (starts(c, PSTR("MAXZ:"), v)) size_z = round_mm(v);
}

void JobInfo::finish(const bool ok) {
  last_duration = print_job_timer.duration();
  result = ok ? DONE : STOPPED;
  // Learn how this printer compares with Cura (includes heating, so it errs long)
  if (ok && cura_total >= 60) last_ratio_pct = uint16_t(_MIN(last_duration * 100UL / cura_total, 999UL));
  show_done = true;
}

int32_t JobInfo::remaining() {
  if (!cura_total || !layer) return -1;
  const uint32_t now = print_job_timer.duration();
  // Once Cura's clock has run a while, scale its remaining estimate by how slow or fast reality has been
  if (cura_elapsed >= 60 && real_mark > real_layer0 && cura_total > cura_elapsed) {
    const float ratio = float(real_mark - real_layer0) / float(cura_elapsed);
    const float left = float(cura_total - cura_elapsed) * ratio - float(now - real_mark);
    return left > 0 ? int32_t(left) : 0;
  }
  const uint32_t printing = now - real_layer0;
  return cura_total > printing ? int32_t(cura_total - printing) : 0;
}

#endif // ENDER_STATUS_SCREEN
