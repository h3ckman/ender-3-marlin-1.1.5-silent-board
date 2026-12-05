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

#if ENABLED(ENDER_STATUS_SCREEN)

#include "../../gcode.h"
#include "../../../feature/job_info.h"
#include "../../../module/printcounter.h"

/**
 * M9001: Report what the status screen knows about the current or last job
 * (for debugging the screen: compare with the file's Cura comments).
 */
void GcodeSuite::M9001() {
  SERIAL_ECHOLNPGM("Job \"", JobInfo::name, "\" result ", JobInfo::result, " show_done ", JobInfo::show_done);
  SERIAL_ECHOLNPGM("  cura total ", JobInfo::cura_total, " elapsed ", JobInfo::cura_elapsed,
                   "  real layer0 ", JobInfo::real_layer0, " mark ", JobInfo::real_mark, " now ", print_job_timer.duration());
  SERIAL_ECHOLNPGM("  layer ", JobInfo::layer, "/", JobInfo::layer_count, "  filament cm ", JobInfo::filament_cm,
                   "  left s ", JobInfo::remaining(), "  last duration ", JobInfo::last_duration);
}

#endif // ENDER_STATUS_SCREEN
