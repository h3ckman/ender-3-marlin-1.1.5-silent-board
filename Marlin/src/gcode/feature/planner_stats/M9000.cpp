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

#include "../../../inc/MarlinConfig.h"

#if ENABLED(PLANNER_STATS)

#include "../../gcode.h"
#include "../../../feature/planner_stats.h"

/**
 * M9000: Report planner stats for the current (or last) print job
 *
 *   R  Reset the stats after reporting
 */
void GcodeSuite::M9000() {
  PlannerStats::report();
  if (parser.seen_test('R')) PlannerStats::reset();
}

#endif // PLANNER_STATS
