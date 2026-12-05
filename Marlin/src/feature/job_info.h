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
#pragma once

/**
 * What the status screen knows about the current and last print job.
 *
 * Cura writes metadata into every file as full-line comments: ";TIME:2513" (its estimate
 * in seconds), ";Filament used: 0.705997m", ";LAYER_COUNT:32", and at every layer
 * ";LAYER:n" and ";TIME_ELAPSED:145.2". The SD reader hands those lines to comment().
 *
 * Time left corrects Cura's estimate with the real clock: it compares how long the print
 * has really taken with how long Cura thought it would take to reach the same layer.
 */

#include "../inc/MarlinConfigPre.h"
#include "../core/millis_t.h"

class JobInfo {
public:
  enum Result : uint8_t { NONE, DONE, STOPPED };

  static char name[22];             // Display name of the file being (or last) printed
  static uint32_t cura_total,       // ;TIME: Cura's estimate for the whole print (s)
                  cura_elapsed,     // Last ;TIME_ELAPSED: (s)
                  real_layer0,      // Job time (s) when the first layer started
                  real_mark,        // Job time (s) when the last ;TIME_ELAPSED: arrived
                  last_duration;    // Real time of the last finished job (s)
  static uint16_t layer,            // Current layer, 1-based; 0 = not started yet
                  layer_count,      // ;LAYER_COUNT:
                  filament_cm,      // ;Filament used: in cm
                  size_x, size_y, size_z,   // Model size from ;MINX:/;MAXX: etc. (mm)
                  last_ratio_pct;   // Last finished print: real time / Cura's estimate, in %
  static char layer_h[6];           // ;Layer height: as written ("0.12")
  static Result result;             // How the last job ended
  static bool show_done;            // Show the Done screen until the knob is clicked
  static millis_t msg_ms,           // When the status message last changed
                  host_ms,          // When a byte last arrived over USB serial (0 = never)
                  tune_ms;          // When the current autotune's first cycle started
  // A running PID autotune (tune_cycles = 0: none)
  static int8_t tune_heater;        // Heater id: -1 = bed, 0 = nozzle
  static uint8_t tune_cycle, tune_cycles;
  static int16_t tune_target;
  // Live Z set with the knob during the first layer (babysteps this print)
  static int16_t z_adj_steps;
  static int16_t z_adj_um();

  static void clean_name(char * const dst, const char * const fname, const size_t size);
  static void set_name(const char * const fname) { clean_name(name, fname, sizeof(name)); }
  static void begin_preview();      // Clear the file metadata before scanning a file's header
  static void reset();              // A new job starts: clear per-job data (keeps the name)
  static void comment(const char * const c);
  static void finish(const bool ok);
  static int32_t remaining();       // Seconds left, or -1 if unknown
};
