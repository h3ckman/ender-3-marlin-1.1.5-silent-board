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

char JobInfo::name[22];
uint32_t JobInfo::cura_total, JobInfo::cura_elapsed, JobInfo::real_layer0, JobInfo::real_mark, JobInfo::last_duration;
uint16_t JobInfo::layer, JobInfo::layer_count, JobInfo::filament_cm;
JobInfo::Result JobInfo::result; // = NONE
bool JobInfo::show_done;
millis_t JobInfo::msg_ms;

// Keep the part of the file name that matters: drop Cura's "CE3PRO_" prefix and the extension
void JobInfo::set_name(const char * const fname) {
  const char *s = fname;
  if (!strncmp_P(s, PSTR("CE3PRO_"), 7)) s += 7;
  strlcpy(name, s, sizeof(name));
  char * const dot = strrchr(name, '.');
  if (dot && (!strcasecmp_P(dot, PSTR(".gcode")) || !strcasecmp_P(dot, PSTR(".gco")) || !strcasecmp_P(dot, PSTR(".g"))))
    *dot = '\0';
}

void JobInfo::reset() {
  cura_total = cura_elapsed = real_layer0 = real_mark = 0;
  layer = layer_count = filament_cm = 0;
  show_done = false;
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
}

void JobInfo::finish(const bool ok) {
  last_duration = print_job_timer.duration();
  result = ok ? DONE : STOPPED;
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
