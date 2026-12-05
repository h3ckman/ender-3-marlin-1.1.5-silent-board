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

#if ENABLED(PLANNER_STATS)

#include "planner_stats.h"
#include "../module/printcounter.h"
#include "../module/stepper.h"
#include "../gcode/queue.h"
#include "../gcode/parser.h"
#include "../lcd/marlinui.h"

#define LONG_STOP_MS 2000

uint32_t PlannerStats::blocks, PlannerStats::low_blocks, PlannerStats::slowed_blocks;
uint16_t PlannerStats::max_idle_ms, PlannerStats::max_lcd_ms;
uint16_t PlannerStats::starves, PlannerStats::sync_stops, PlannerStats::long_stops,
         PlannerStats::starves_in[PSP_COUNT], PlannerStats::starves_cmdq_empty;
uint32_t PlannerStats::starve_ms;
uint16_t PlannerStats::max_starve_ms;
uint32_t PlannerStats::move_us_sum, PlannerStats::move_count, PlannerStats::plan_us_sum, PlannerStats::plan_count;
uint16_t PlannerStats::max_move_us, PlannerStats::max_plan_us;
uint32_t PlannerStats::wait_us;
volatile uint8_t PlannerStats::phase; // = PSP_OTHER
volatile bool PlannerStats::syncing;
bool PlannerStats::job_open;
volatile bool PlannerStats::dry = true;
bool PlannerStats::dry_counted, PlannerStats::dry_sync, PlannerStats::dry_cmdq_empty;
uint8_t PlannerStats::dry_phase;
millis_t PlannerStats::dry_start;

static inline bool job_running() { return print_job_timer.isRunning(); }

void PlannerStats::reset() {
  const bool was_enabled = stepper.suspend();
  blocks = low_blocks = slowed_blocks = 0;
  max_idle_ms = max_lcd_ms = 0;
  starves = sync_stops = long_stops = starves_cmdq_empty = 0;
  for (uint8_t i = 0; i < PSP_COUNT; ++i) starves_in[i] = 0;
  starve_ms = 0;
  max_starve_ms = 0;
  move_us_sum = move_count = plan_us_sum = plan_count = 0;
  max_move_us = max_plan_us = 0;
  dry_counted = false; // Don't count a stop that began before the job
  if (was_enabled) stepper.wake_up();
  job_open = true;
}

void PlannerStats::on_plan(const uint8_t moves_queued) {
  if (!job_running()) return;
  ++blocks;
  if (moves_queued < 2) ++low_blocks;
}

void PlannerStats::on_slowdown() {
  if (job_running()) ++slowed_blocks;
}

// ISR: the stepper wants a block and the queue is empty
void PlannerStats::begin_dry() {
  dry = true;
  dry_start = millis();
  dry_counted = job_running();
  dry_sync = syncing;
  dry_phase = phase;
  dry_cmdq_empty = queue.ring_buffer.empty();
}

// ISR: a block is being delivered after the queue was empty
void PlannerStats::end_dry() {
  dry = false;
  if (!dry_counted) return;
  const millis_t ms = millis() - dry_start;
  if (dry_sync)
    ++sync_stops;
  else if (ms >= LONG_STOP_MS)
    ++long_stops;
  else {
    ++starves;
    ++starves_in[dry_phase];
    if (dry_cmdq_empty) ++starves_cmdq_empty;
    starve_ms += ms;
    NOLESS(max_starve_ms, uint16_t(ms));
  }
}

// Add a sample to a sum/count pair, halving both before the sum could overflow
static void add_sample(uint32_t &sum, uint32_t &count, uint16_t &max, const uint32_t us) {
  if (sum > 0x7FFFFFFFUL) { sum >>= 1; count >>= 1; }
  sum += us;
  ++count;
  NOLESS(max, uint16_t(_MIN(us, 0xFFFFUL)));
}

PlannerStats::MoveTimer::MoveTimer() : start(micros()), wait_before(wait_us) {}
PlannerStats::MoveTimer::~MoveTimer() {
  if (!job_running() || parser.command_letter != 'G' || parser.codenum > 1) return;
  add_sample(move_us_sum, move_count, max_move_us, (micros() - start) - (wait_us - wait_before));
}

PlannerStats::PlanTimer::PlanTimer() : start(micros()) {}
PlannerStats::PlanTimer::~PlanTimer() {
  if (job_running()) add_sample(plan_us_sum, plan_count, max_plan_us, micros() - start);
}

uint16_t PlannerStats::moves_per_sec() {
  if (!move_count) return 0;
  const uint32_t avg = move_us_sum / move_count;
  return avg ? uint16_t(_MIN(1000000UL / avg, 0xFFFFUL)) : 0;
}

PlannerStats::MaxTimer::MaxTimer(uint16_t &s) : slot(s), start(millis()) {}
PlannerStats::MaxTimer::~MaxTimer() {
  if (!job_running()) return;
  const millis_t ms = millis() - start;
  NOLESS(slot, uint16_t(_MIN(ms, 0xFFFFUL)));
}

void PlannerStats::report() {
  // Copy the ISR counters in one go
  const bool was_enabled = stepper.suspend();
  const uint16_t s = starves, sy = sync_stops, ls = long_stops, sq = starves_cmdq_empty, smax = max_starve_ms;
  const uint32_t sms = starve_ms;
  uint16_t sin[PSP_COUNT];
  for (uint8_t i = 0; i < PSP_COUNT; ++i) sin[i] = starves_in[i];
  if (was_enabled) stepper.wake_up();

  SERIAL_ECHOLNPGM("Planner stats: blocks ", blocks, " low ", low_blocks, " slowed ", slowed_blocks);
  SERIAL_ECHOLNPGM("  starves ", s, " (", sms, " ms total, max ", smax, " ms)"
                   " during lcd ", sin[PSP_LCD], " heat ", sin[PSP_HEAT], " read ", sin[PSP_READ],
                   " gcode ", sin[PSP_GCODE], " other ", sin[PSP_OTHER], "; cmd queue empty ", sq);
  SERIAL_ECHOLNPGM("  sync stops ", sy, " long stops ", ls, "; max ms idle ", max_idle_ms, " lcd ", max_lcd_ms);
  SERIAL_ECHOLNPGM("  cpu per move: avg ", move_count ? move_us_sum / move_count : 0, " us (max ", max_move_us,
                   "), planning avg ", plan_count ? plan_us_sum / plan_count : 0, " us (max ", max_plan_us,
                   "); sustainable ", moves_per_sec(), " moves/s");
}

void PlannerStats::job_end() {
  if (!job_open) return;  // Report each job once, whichever ending gets here first
  job_open = false;
  report();
  #if HAS_STATUS_MESSAGE
    const bool was_enabled = stepper.suspend();
    const uint16_t s = starves, sl = starves_in[PSP_LCD], sg = starves_in[PSP_GCODE];
    if (was_enabled) stepper.wake_up();
    char msg[64];   // Longest possible text is 54 characters
    snprintf_P(msg, sizeof(msg), PSTR("Stv%u L%u G%u Slw%lu Lcd%u Cap%u"),
      s, sl, sg, (unsigned long)slowed_blocks, max_lcd_ms, moves_per_sec());
    ui.set_status(msg, true);
  #endif
}

#endif // PLANNER_STATS
