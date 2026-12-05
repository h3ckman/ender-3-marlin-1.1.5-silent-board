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

// Click: the same calls Marlin's item macros make
static void row_action(const MenuRow &r) {
  FSTR_P const fl = FPSTR(r.label);
  switch (r.type) {
    case MR_BACK:      ui.go_back(); return;
    case MR_SUBMENU:   MenuItem_submenu::action(fl, r.fn); return;
    case MR_ACTION:    if (r.fn) r.fn(); return;
    case MR_FLOAT5:    MenuItem_float5::action(fl, (float*)r.value, r.minv, r.maxv, r.fn); break;
    case MR_FLOAT5_25: MenuItem_float5_25::action(fl, (float*)r.value, r.minv, r.maxv, r.fn); break;
    case MR_LONG5_25:  MenuItem_long5_25::action(fl, (uint32_t*)r.value, uint32_t(r.minv), uint32_t(r.maxv), r.fn); break;
    case MR_FLOAT72:   MenuItem_float72::action(fl, (float*)r.value, r.minv, r.maxv, r.fn); break;
  }
  TERN_(ENCODER_RATE_MULTIPLIER, ui.enable_encoder_multiplier(true));   // Edits are "FAST" items
}

static void row_draw(const bool sel, const uint8_t row, const MenuRow &r) {
  FSTR_P const fl = FPSTR(r.label);
  switch (r.type) {
    case MR_BACK:      MenuItem_back::draw(sel, row, fl); break;
    case MR_SUBMENU:   MenuItem_submenu::draw(sel, row, fl); break;
    case MR_ACTION:    MenuItem_function::draw(sel, row, fl); break;
    case MR_FLOAT5:
    case MR_FLOAT5_25: MenuItem_float5::draw(sel, row, fl, (float*)r.value); break;
    case MR_LONG5_25:  MenuItem_long5_25::draw(sel, row, fl, (uint32_t*)r.value); break;
    case MR_FLOAT72:   MenuItem_float72::draw(sel, row, fl, (float*)r.value); break;
  }
}

void menu_table(const MenuRow * const rows, const uint8_t count) {
  START_MENU();
  for (uint8_t i = 0; i < count; ++i) {
    if (MY_LINE()) {
      MenuRow r;
      memcpy_P(&r, &rows[i], sizeof(r));
      MenuItemBase::init(r.index);
      if (CLICKED()) { row_action(r); if (ui.screen_changed) return; }
      if (ui.should_draw()) row_draw(HIGHLIGHTED(), _lcdLineNr, r);
    }
    NEXT_ITEM();
  }
  END_MENU();
}

#endif // HAS_MARLINUI_MENU && ENDER_TABLE_MENUS
