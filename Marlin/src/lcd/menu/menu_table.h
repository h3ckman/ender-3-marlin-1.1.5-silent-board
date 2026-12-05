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
 * Table-driven menus (ENDER_TABLE_MENUS)
 *
 * A menu is a PROGMEM array of MenuRow; menu_table() draws it, handles clicks and opens
 * Marlin's own edit screens. Marlin's EDIT_ITEM macros instead generate a block of code per
 * item (~60-80 bytes on AVR); a row here is 16 bytes. Only fixed lists convert this way:
 * rows can't be hidden at runtime.
 */

#include "menu_item.h"

enum MenuRowType : uint8_t {
  MR_BACK,        // Back one screen
  MR_SUBMENU,     // fn = screen to open
  MR_ACTION,      // fn = function to call
  MR_STATIC,      // Inverted, centred title line; not selectable
  MR_GCODE,       // value = PROGMEM G-code to queue
  // Edit rows: value, minv..maxv, fn = callback after the edit (or nullptr)
  MR_FLOAT5,      // float, 12345
  MR_FLOAT5_25,   // float, 12345 in steps of 25
  MR_LONG5_25,    // uint32_t, 12345 in steps of 25
  MR_FLOAT72,     // float, 12345.67
  MR_FLOAT42_52,  // float, 12.34
  MR_FLOAT43,     // float, 1.234
  MR_INT3,        // int16_t, 123
  MR_PERCENT,     // uint8_t 0-255 shown as 0-100%
  MR_BOOL,        // bool, flipped on click
  MR_COPY = 0x80  // Flag: edit a copy in `editable`, then fn applies it (like upstream's setter items)
};

// The tables edit fan 0 only. The simulated board has spare fan pins, so don't stop its build for them.
#if defined(BOARD_SIMULATED) && MOTHERBOARD == BOARD_SIMULATED
  #define MR_EXTRA_FANS 0
#else
  #define MR_EXTRA_FANS (FAN_COUNT > 1)
#endif

#define MR_IDX_PRESET -100  // index: label '$' = preheat preset 1's name

struct MenuRow {
  PGM_P label;        // Language string; '@' etc. take MenuItemBase::itemIndex = index
  uint8_t type;       // MenuRowType, optionally | MR_COPY
  int8_t index;       // -1: none
  void *value;
  float minv, maxv;
  screenFunc_t fn;
};

#define MROW_BACK(L)         { GET_TEXT(L), MR_BACK, -1, nullptr, 0, 0, nullptr }
#define MROW_STATIC(P)       { P, MR_STATIC, -1, nullptr, 0, 0, nullptr }
#define MROW_SUBMENU(L, S)   { GET_TEXT(L), MR_SUBMENU, -1, nullptr, 0, 0, S }
#define MROW_SUBMENU_P(P, S) { P, MR_SUBMENU, -1, nullptr, 0, 0, S }            // Label from a PROGMEM string
#define MROW_GCODE(L, G)     { GET_TEXT(L), MR_GCODE, -1, (void*)(G), 0, 0, nullptr }
#define MROW_SUBMENU_N(N, L, S) { GET_TEXT(L), MR_SUBMENU, N, nullptr, 0, 0, S }
#define MROW_ACTION(L, F)    { GET_TEXT(L), MR_ACTION, -1, nullptr, 0, 0, F }
#define MROW_EDIT(T, L, V, LO, HI, CB)       { GET_TEXT(L), MR_##T, -1, V, LO, HI, CB }
#define MROW_EDIT_N(T, N, L, V, LO, HI, CB)  { GET_TEXT(L), MR_##T, N, V, LO, HI, CB }
#define MROW_COPY_N(T, N, L, V, LO, HI, CB)  { GET_TEXT(L), MR_##T | MR_COPY, N, V, LO, HI, CB }
#define MROW_BOOL(L, V, CB)  { GET_TEXT(L), MR_BOOL, -1, V, 0, 0, CB }

// hide: bit n set = leave row n out this time (decide before the call, as upstream does before START_MENU)
void menu_table(const MenuRow * const rows, const uint8_t count, const uint16_t hide=0);
#define TABLE_MENU(ROWS, V...) menu_table(ROWS, COUNT(ROWS), ##V)
