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
 * Planner statistics for the current print job.
 *
 * Answers "did the motion queue ever run dry mid-print, and what was the main
 * loop busy with when it did?" A dry queue means the nozzle stopped while the
 * extruder pressure was still up, which shows as a blob or zit.
 *
 * - A "starve" is a stop of under 2 s that wasn't asked for. It is attributed to
 *   the main-loop phase active when the queue ran dry: LCD redraw, heater task,
 *   reading commands (SD/serial), G-code processing/planning, or other.
 * - A "sync stop" is a stop caused by a command that waits for all moves to
 *   finish (M400, G4, M84, ...). These also stop the nozzle mid-print.
 * - A "long stop" is 2 s or more (heating waits, user pauses) and is not a starve.
 *
 * Counts reset when a print job starts and are reported when it stops (M77, which
 * an SD print runs at the end), on serial and on the LCD status line. M9000 reports
 * at any time; M9000 R resets.
 */

#include "../inc/MarlinConfigPre.h"
#include "../core/millis_t.h"

enum PlannerStatsPhase : uint8_t { PSP_OTHER, PSP_LCD, PSP_HEAT, PSP_READ, PSP_GCODE, PSP_COUNT };

class PlannerStats {
public:
  // Updated by the main loop
  static uint32_t blocks,             // Blocks planned
                  low_blocks,         // Blocks planned with fewer than 2 others waiting
                  slowed_blocks;      // Blocks stretched by SLOWDOWN
  static uint16_t max_idle_ms,        // Longest idle() call
                  max_lcd_ms;         // Longest ui.update() call

  // Updated by the stepper ISR
  static uint16_t starves, sync_stops, long_stops,
                  starves_in[PSP_COUNT],
                  starves_cmdq_empty; // Starves while the command queue was also empty
  static uint32_t starve_ms;
  static uint16_t max_starve_ms;

  static volatile uint8_t phase;      // What the main loop is doing now
  static volatile bool syncing;       // Inside planner.synchronize()

  static void reset();
  static void report();
  static void job_done();             // Report on serial and the LCD

  // Planner hooks (main loop)
  static void on_plan(const uint8_t moves_queued);
  static void on_slowdown();

  // Stepper ISR hooks, from Planner::get_current_block()
  static void on_empty() { if (!dry) begin_dry(); }
  static void on_deliver() { if (dry) end_dry(); }

  // Mark the main-loop phase for the life of this object
  class Phase {
    const uint8_t prev;
  public:
    Phase(const PlannerStatsPhase p) : prev(phase) { phase = p; }
    ~Phase() { phase = prev; }
  };

  // Track the longest duration of a scope (while a job runs)
  class MaxTimer {
    uint16_t &slot;
    const millis_t start;
  public:
    MaxTimer(uint16_t &s);
    ~MaxTimer();
  };

  // Mark planner.synchronize()
  class Sync {
    const bool prev;
  public:
    Sync() : prev(syncing) { syncing = true; }
    ~Sync() { syncing = prev; }
  };

private:
  static volatile bool dry;
  static bool dry_counted, dry_sync, dry_cmdq_empty;
  static uint8_t dry_phase;
  static millis_t dry_start;
  static void begin_dry();
  static void end_dry();
};
