/**
 * Marlin 3D Printer Firmware
 * Copyright (c) 2020 MarlinFirmware [https://github.com/MarlinFirmware/Marlin]
 *
 * Based on Sprinter and grbl.
 * Copyright (c) 2011 Camiel Gubbels / Erik van der Zalm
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

//
// SD Card Menu
//

#include "../../inc/MarlinConfigPre.h"

#if ALL(HAS_MARLINUI_MENU, HAS_MEDIA)

#include "menu_item.h"
#include "../../sd/cardreader.h"

#if ENABLED(ENDER_STATUS_SCREEN)
  #include "../../feature/job_info.h"
  void ender_draw_print_confirm(const bool yes, const char * const fname);
#endif

#if HAS_TFT_GCODE_PREVIEW
  #include "../tft/ui_gcode_preview.h"
#endif

void lcd_sd_updir() {
  ui.encoderPosition = card.cdup() ? ENCODER_STEPS_PER_MENU_ITEM : 0;
  menuTopIndex = 0;
  ui.screen_changed = true;
  ui.refresh();
}

#if ENABLED(SD_REPRINT_LAST_SELECTED_FILE)

  uint16_t sd_encoder_position = 0xFFFF;
  int8_t sd_top_line, sd_items;

  void MarlinUI::reselect_last_file() {
    if (sd_encoder_position == 0xFFFF) return;
    goto_screen(menu_file_selector, sd_encoder_position, sd_top_line, sd_items);
    sd_encoder_position = 0xFFFF;
    defer_status_screen();
  }

#endif

/**
 * The file chosen in the browser, captured at the moment it's clicked.
 *
 * - card.filename / card.longFilename are global "currently selected" state that the
 *   browser overwrites as it redraws rows, so copy them at click time.
 * - Upstream starts the print with "M23 <8.3 name>", which opens the FIRST file with
 *   that 8.3 name. Cards written on macOS have been seen with several different files
 *   sharing one 8.3 name, so the wrong file printed. Remember the clicked file's
 *   directory entry too, and open exactly that entry.
 */
static char sd_chosen_dosname[FILENAME_LENGTH];
static char sd_chosen_name[LONG_FILENAME_BYTES > FILENAME_LENGTH ? LONG_FILENAME_BYTES : FILENAME_LENGTH];
#if DISABLED(SDSORT_CACHE_NAMES) // With cached sort names the browser doesn't read the directory, so no entry index
  static uint16_t sd_chosen_entry;
#endif

#if ALL(SD_MENU_CONFIRM_START, ENDER_STATUS_SCREEN) && DISABLED(SDSORT_CACHE_NAMES)
  #define SD_PRINT_AGAIN 1
  static bool sd_chosen_printed; // The chosen file was printed (not just picked and cancelled)
#endif

static void sd_remember_chosen_file() {
  TERN_(SD_PRINT_AGAIN, sd_chosen_printed = false);
  strlcpy(sd_chosen_dosname, card.filename, sizeof(sd_chosen_dosname));
  strlcpy(sd_chosen_name, card.longest_filename(), sizeof(sd_chosen_name));
  #if DISABLED(SDSORT_CACHE_NAMES)
    sd_chosen_entry = card.selectedDirEntry;
  #endif
}

inline void sdcard_start_selected_file() {
  #if DISABLED(SDSORT_CACHE_NAMES)
    const bool ok = card.openAndPrintFileEntry(sd_chosen_dosname, sd_chosen_entry, sd_chosen_name);
    TERN_(SD_PRINT_AGAIN, sd_chosen_printed = ok);
    UNUSED(ok);
  #else
    card.openAndPrintFile(sd_chosen_dosname);
  #endif
  ui.return_to_status();
  ui.reset_status();
}

#if SD_PRINT_AGAIN

  // Read Cura's header of the chosen file for the confirm screen, Print preselected
  static void sd_preview_chosen() {
    JobInfo::begin_preview();
    card.scanFileEntryComments(sd_chosen_entry, sd_chosen_dosname, JobInfo::comment);
    ui.selection = true;
  }

  static void sd_print_confirm_screen() {
    ui.defer_status_screen();
    const bool yes = ui.update_selection(), click = ui.use_click();
    if (click || ui.should_draw()) {
      ender_draw_print_confirm(yes, sd_chosen_name);
      if (click) { if (yes) sdcard_start_selected_file(); else ui.goto_previous_screen(); }
    }
  }

  // Main menu "Print again": the last file printed from the menu, through the confirm screen
  bool sd_can_print_again() { return sd_chosen_printed; }
  void sd_print_again() { sd_preview_chosen(); ui.goto_screen(sd_print_confirm_screen); }

#endif

class MenuItem_sdfile : public MenuItem_sdbase {
  public:
    static inline void draw(const bool sel, const uint8_t row, FSTR_P const fstr, CardReader &theCard) {
      MenuItem_sdbase::draw(sel, row, fstr, theCard, false);
    }
    static void action(FSTR_P const fstr, CardReader &) {
      sd_remember_chosen_file(); // card.filename is the clicked row right now; later it may not be
      #if ENABLED(SD_REPRINT_LAST_SELECTED_FILE)
        // Save menu state for the selected file
        sd_encoder_position = ui.encoderPosition;
        sd_top_line = menuTopIndex;
        sd_items = screen_items;
      #endif
      #if HAS_TFT_GCODE_PREVIEW
        // The preview screen confirms the print
        preview.load(card.filename);
        MenuItem_submenu::action(fstr, Preview::screen);
      #elif SD_PRINT_AGAIN
        sd_preview_chosen();
        MenuItem_submenu::action(fstr, sd_print_confirm_screen);
      #elif ENABLED(SD_MENU_CONFIRM_START)
        MenuItem_submenu::action(fstr, []{
          MenuItem_confirm::select_screen(
            GET_TEXT_F(MSG_BUTTON_PRINT), GET_TEXT_F(MSG_BUTTON_CANCEL),
            sdcard_start_selected_file, nullptr,
            GET_TEXT_F(MSG_START_PRINT), sd_chosen_name, F("?")
          );
        });
      #else
        sdcard_start_selected_file();
        UNUSED(fstr);
      #endif
    }
};

class MenuItem_sdfolder : public MenuItem_sdbase {
  public:
    static inline void draw(const bool sel, const uint8_t row, FSTR_P const fstr, CardReader &theCard) {
      MenuItem_sdbase::draw(sel, row, fstr, theCard, true);
    }
    static void action(FSTR_P const, CardReader &theCard) {
      card.cd(theCard.filename);
      menuTopIndex = 0;
      ui.encoderPosition = (card.get_num_items() ? 2 : 1) * (ENCODER_STEPS_PER_MENU_ITEM);
      ui.screen_changed = true;
      TERN_(HAS_MARLINUI_U8GLIB, ui.drawing_screen = false);
      ui.refresh();
    }
};

//
// Shortcut menu items to go directly to inserted — not necessarily mounted — drives
//

void menu_file_selector_sd() {
  if (!card.isSDCardSelected()) {
    card.release();
    card.selectMediaSDCard();
  }
  if (!card.isSDCardMounted()) card.mount();
  ui.goto_screen(menu_file_selector);
}

void menu_file_selector_usb() {
  if (!card.isFlashDriveSelected()) {
    card.release();
    card.selectMediaFlashDrive();
  }
  if (!card.isFlashDriveMounted()) card.mount();
  ui.goto_screen(menu_file_selector);
}

void menu_file_selector() {
  ui.encoder_direction_menus();

  #if HAS_MARLINUI_U8GLIB
    static int16_t fileCnt;
    if (ui.first_page) fileCnt = card.get_num_items();
  #else
    const int16_t fileCnt = card.get_num_items();
  #endif

  START_MENU();

  BACK_ITEM_F(TERN1(BROWSE_MEDIA_ON_INSERT, screen_history_depth) ? GET_TEXT_F(MSG_MAIN_MENU) : GET_TEXT_F(MSG_BACK));

  if (card.flag.workDirIsRoot) {
    #if !HAS_SD_DETECT
      ACTION_ITEM(MSG_REFRESH, []{ menuTopIndex = 0; card.mount(); });
    #endif
  }
  else if (card.isMounted())
    ACTION_ITEM_F(F(LCD_STR_FOLDER " .."), lcd_sd_updir);

  if (ui.should_draw()) {
    for (int16_t i = 0; i < fileCnt; i++) {
      if (_menuLineNr != _thisItemNr)
        SKIP_ITEM();
      else {
        card.selectFileByIndexSorted(i);
        if (card.flag.filenameIsDir)
          MENU_ITEM(sdfolder, MSG_MEDIA_MENU, card);
        else
          MENU_ITEM(sdfile, MSG_MEDIA_MENU, card);
      }
    }
  }
  END_MENU();
}

#endif // HAS_MARLINUI_MENU && HAS_MEDIA
