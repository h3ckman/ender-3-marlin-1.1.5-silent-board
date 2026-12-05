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
 * - CPU cost per move: the time from parsing a G0/G1 line to having it planned,
 *   leaving out any wait for a free planner slot, plus the planning part alone.
 *   1,000,000 / average gives the most moves per second the CPU can sustain.
 *
 * Counts reset when a print job starts and are reported once when it stops: when the
 * end G-code turns the heaters off (PRINTJOB_TIMER_AUTOSTART stops the job there) or at
 * M77, whichever comes first, on serial and on the LCD status line. M9000 reports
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

  // CPU cost per G0/G1 move (main loop). Sums are halved with their counts before they overflow.
  static uint32_t move_us_sum, move_count, plan_us_sum, plan_count;
  static uint16_t max_move_us, max_plan_us;
  static uint32_t wait_us;            // Running total of time spent waiting for a free planner slot

  static volatile uint8_t phase;      // What the main loop is doing now
  static volatile bool syncing;       // Inside planner.synchronize()

  static void reset();
  static void report();
  static bool job_open;               // A job started since the last end-of-job report
  static void job_end();              // Report once per job on serial and the LCD

  // Planner hooks (main loop)
  static void on_plan(const uint8_t moves_queued);
  static void on_slowdown();

  // Time one queued command, kept if it turns out to be a G0/G1 move
  class MoveTimer {
    const uint32_t start, wait_before;
  public:
    MoveTimer();
    ~MoveTimer();
  };

  // Time the planning of one block (Planner::_buffer_steps)
  class PlanTimer {
    const uint32_t start;
  public:
    PlanTimer();
    ~PlanTimer();
  };

  static uint16_t moves_per_sec();    // Sustainable moves/s from the average cost, 0 if unknown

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
