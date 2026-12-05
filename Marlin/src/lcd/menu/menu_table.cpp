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

// Table-driven menus: see menu_table.h

#include "../../inc/MarlinConfigPre.h"

#if ALL(HAS_MARLINUI_MENU, ENDER_TABLE_MENUS)

#include "menu_table.h"

// Label substitutions, as upstream's _N / _f items set them
static void row_init(const MenuRow &r) {
  #if HAS_PREHEAT
    if (r.index == MR_IDX_PRESET) { MenuItemBase::init(0, ui.get_preheat_label(0)); return; }
  #endif
  MenuItemBase::init(r.index);
}

// Click: the same calls upstream's item macros make
static void row_action(const MenuRow &r) {
  FSTR_P const fl = FPSTR(r.label);
  void *v = r.value;
  if (r.type & MR_COPY) { memcpy(&editable, v, sizeof(editable)); v = &editable; }  // Little-endian: narrower types read their low bytes
  switch (r.type & ~MR_COPY) {
    case MR_BACK:       ui.go_back(); return;
    case MR_SUBMENU:    MenuItem_submenu::action(fl, r.fn); return;
    case MR_ACTION:     if (r.fn) r.fn(); return;
    case MR_GCODE:      MenuItem_gcode::action(fl, FPSTR((PGM_P)v)); return;
    case MR_BOOL:       MenuItem_bool::action(fl, (bool*)v, r.fn); return;
    case MR_FLOAT5:     MenuItem_float5::action(fl, (float*)v, r.minv, r.maxv, r.fn); break;
    case MR_FLOAT5_25:  MenuItem_float5_25::action(fl, (float*)v, r.minv, r.maxv, r.fn); break;
    case MR_LONG5_25:   MenuItem_long5_25::action(fl, (uint32_t*)v, uint32_t(r.minv), uint32_t(r.maxv), r.fn); break;
    case MR_FLOAT72:    MenuItem_float72::action(fl, (float*)v, r.minv, r.maxv, r.fn); break;
    case MR_FLOAT42_52: MenuItem_float42_52::action(fl, (float*)v, r.minv, r.maxv, r.fn); break;
    case MR_FLOAT43:    MenuItem_float43::action(fl, (float*)v, r.minv, r.maxv, r.fn); break;
    case MR_INT3:       MenuItem_int3::action(fl, (int16_t*)v, int16_t(r.minv), int16_t(r.maxv), r.fn); break;
    case MR_PERCENT:    MenuItem_percent::action(fl, (uint8_t*)v, uint8_t(r.minv), uint8_t(r.maxv), r.fn); break;
  }
  TERN_(ENCODER_RATE_MULTIPLIER, ui.enable_encoder_multiplier(true));
}

// Draw: shows the live value, also for MR_COPY rows
static void row_draw(const bool sel, const uint8_t row, const MenuRow &r) {
  FSTR_P const fl = FPSTR(r.label);
  void * const v = r.value;
  switch (r.type & ~MR_COPY) {
    case MR_BACK:       MenuItem_back::draw(sel, row, fl); break;
    case MR_SUBMENU:    MenuItem_submenu::draw(sel, row, fl); break;
    case MR_ACTION:
    case MR_GCODE:      MenuItem_function::draw(sel, row, fl); break;
    case MR_BOOL:       MenuItem_bool::draw(sel, row, fl, *(bool*)v); break;
    case MR_FLOAT5:
    case MR_FLOAT5_25:  MenuItem_float5::draw(sel, row, fl, (float*)v); break;
    case MR_LONG5_25:   MenuItem_long5_25::draw(sel, row, fl, (uint32_t*)v); break;
    case MR_FLOAT72:    MenuItem_float72::draw(sel, row, fl, (float*)v); break;
    case MR_FLOAT42_52: MenuItem_float42_52::draw(sel, row, fl, (float*)v); break;
    case MR_FLOAT43:    MenuItem_float43::draw(sel, row, fl, (float*)v); break;
    case MR_INT3:       MenuItem_int3::draw(sel, row, fl, (int16_t*)v); break;
    case MR_PERCENT:    MenuItem_percent::draw(sel, row, fl, (uint8_t*)v); break;
  }
}

void menu_table(const MenuRow * const rows, const uint8_t count, const uint16_t hide/*=0*/) {
  START_MENU();
  for (uint8_t i = 0; i < count; ++i) {
    if (i < 16 && TEST(hide, i)) continue;
    if (MY_LINE()) {
      MenuRow r;
      memcpy_P(&r, &rows[i], sizeof(r));
      row_init(r);
      if (r.type == MR_STATIC) {
        if (HIGHLIGHTED()) menu_skip_static();
        if (ui.should_draw()) MenuItem_static::draw(_lcdLineNr, FPSTR(r.label), SS_DEFAULT | SS_INVERT);
      }
      else {
        if (CLICKED()) { row_action(r); if (ui.screen_changed) return; }
        if (ui.should_draw()) row_draw(HIGHLIGHTED(), _lcdLineNr, r);
      }
    }
    NEXT_ITEM();
  }
  END_MENU();
}

#endif // HAS_MARLINUI_MENU && ENDER_TABLE_MENUS
