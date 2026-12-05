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

/**
 * Ender 3 Pro status screen (128x64 ST7920): one layout per printer state.
 *
 *  IDLE      big nozzle and bed temperatures, last print card
 *  HEATING   big nozzle temperature with bars to target, "ready in" estimate
 *  PRINTING  big time left (Cura's estimate corrected by the real clock), progress bar,
 *            layer and Z, temperatures; bottom line shows only what's abnormal
 *  DONE      result, real time against Cura's estimate, planner stats, temperatures
 *
 * Mockups: docs/ui/lcd-mockups.png (tools/lcd_mockup). Values are computed on the first
 * display page and each page draws only the rows it contains.
 */

#include "../../inc/MarlinConfigPre.h"

#if ALL(HAS_MARLINUI_U8GLIB, ENDER_STATUS_SCREEN)

#include "marlinui_DOGM.h"
#include "../marlinui.h"
#include "../lcdprint.h"
#include "../../module/motion.h"
#include "../../module/planner.h"
#include "../../module/temperature.h"
#include "../../module/printcounter.h"
#include "../../feature/job_info.h"
#include "../../sd/cardreader.h"
#include "../../libs/buzzer.h"
#include "ender_icons.h"
#if HAS_FAN
  #include "../../module/fans.h"
#endif
#if ENABLED(PLANNER_STATS)
  #include "../../feature/planner_stats.h"
#endif

#define CHAR_W        6     // Menu font advance
#ifndef GIT_REV
  #define GIT_REV "?"
#endif
#define MSG_SHOW_MS   10000 // How long a new status message replaces the detail line

// 8x13 digits, ':', '-' and a degree sign
static const uint8_t big_bmp[][13] PROGMEM = {
  { 0x3C,0x7E,0xE7,0xC3,0xC3,0xC3,0xC3,0xC3,0xC3,0xC3,0xE7,0x7E,0x3C }, // 0
  { 0x18,0x38,0x78,0xD8,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x7E }, // 1
  { 0x3C,0x7E,0xC3,0x03,0x03,0x06,0x0C,0x18,0x30,0x60,0xC0,0xFF,0xFF }, // 2
  { 0x7E,0xFF,0x03,0x06,0x0C,0x1E,0x07,0x03,0x03,0xC3,0xE7,0x7E,0x3C }, // 3
  { 0x06,0x0E,0x1E,0x36,0x66,0xC6,0xC6,0xFF,0xFF,0x06,0x06,0x06,0x06 }, // 4
  { 0xFF,0xFF,0xC0,0xC0,0xFC,0xFE,0x07,0x03,0x03,0xC3,0xE7,0x7E,0x3C }, // 5
  { 0x1E,0x30,0x60,0xC0,0xC0,0xFC,0xFE,0xE7,0xC3,0xC3,0xE7,0x7E,0x3C }, // 6
  { 0xFF,0xFF,0x03,0x06,0x06,0x0C,0x0C,0x18,0x18,0x30,0x30,0x30,0x30 }, // 7
  { 0x3C,0x7E,0xC3,0xC3,0xE7,0x7E,0x7E,0xE7,0xC3,0xC3,0xE7,0x7E,0x3C }, // 8
  { 0x3C,0x7E,0xE7,0xC3,0xC3,0xE7,0x7F,0x3F,0x03,0x03,0x06,0x0C,0x78 }, // 9
  { 0x00,0x00,0x00,0x60,0x60,0x00,0x00,0x00,0x00,0x60,0x60,0x00,0x00 }, // :
  { 0x00,0x00,0x00,0x00,0x00,0x00,0x7E,0x7E,0x00,0x00,0x00,0x00,0x00 }, // -
  { 0x70,0xD8,0xD8,0x70,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00 }  // degree ('*')
};

// Draw big text ('*' is the degree sign) with its top at y. Returns the x after it.
static uint8_t big_text(uint8_t x, const uint8_t y, const char *s) {
  const bool draw = PAGE_CONTAINS(y, y + 12);
  for (; *s; ++s) {
    uint8_t i, adv;
    if (*s >= '0' && *s <= '9') { i = *s - '0'; adv = 10; }
    else if (*s == ':')         { i = 10; adv = 5; }
    else if (*s == '-')         { i = 11; adv = 10; }
    else if (*s == '*')         { i = 12; adv = 6; }
    else { x += 4; continue; }
    if (draw) u8g.drawBitmapP(x, y, 1, 13, big_bmp[i]);
    x += adv;
  }
  return x;
}

static bool row_on_page(const uint8_t base) { return PAGE_CONTAINS(base - 7, base + 1); }

static void text(const uint8_t x, const uint8_t base, const char *s, const uint8_t max_w=LCD_PIXEL_WIDTH) {
  if (!row_on_page(base)) return;
  lcd_moveto(x, base);
  lcd_put_u8str_max(s, max_w - x);
}

static void text_right(const uint8_t base, const char *s) {
  const uint8_t w = strlen(s) * CHAR_W;
  text(w < 126 ? 126 - w : 0, base, s);
}

// Inverted bar across the top, with text left and right
static void header(const char *left, const char *right) {
  if (!PAGE_CONTAINS(0, 8)) return;
  u8g.drawBox(0, 0, LCD_PIXEL_WIDTH, 9);
  u8g.setColorIndex(0);
  const uint8_t rw = right ? strlen(right) * CHAR_W : 0;
  lcd_moveto(2, 7); lcd_put_u8str_max(left, LCD_PIXEL_WIDTH - 4 - rw - (rw ? CHAR_W : 0));
  if (right) { lcd_moveto(126 - rw, 7); lcd_put_u8str(right); }
  u8g.setColorIndex(1);
}

// Inverted line at the bottom: icon, text, optional right-aligned text
static void inv_line(const uint8_t *ic, const char *s, const char *right=nullptr) {
  if (!PAGE_CONTAINS(53, 63)) return;
  u8g.drawBox(0, 53, LCD_PIXEL_WIDTH, 11);
  u8g.setColorIndex(0);
  u8g.drawBitmapP(2, 54, 1, 8, ic);
  lcd_moveto(13, 61); lcd_put_u8str_max(s, LCD_PIXEL_WIDTH - 15);
  if (right) { lcd_moveto(126 - strlen(right) * CHAR_W, 61); lcd_put_u8str(right); }
  u8g.setColorIndex(1);
}

static void bar(const uint8_t x, const uint8_t y, const uint8_t w, const uint8_t h, const uint8_t pct) {
  if (!PAGE_CONTAINS(y, y + h - 1)) return;
  u8g.drawFrame(x, y, w, h);
  const uint8_t fill = uint16_t(w - 4) * _MIN(pct, 100) / 100;
  if (fill) u8g.drawBox(x + 2, y + 2, fill, h - 4);
}

static void dotted(const uint8_t y) {
  if (!PAGE_CONTAINS(y, y)) return;
  for (uint8_t x = 0; x < LCD_PIXEL_WIDTH; x += 2) u8g.drawPixel(x, y);
}

// h:mm
static void fmt_hm(char *b, const uint32_t s) { sprintf_P(b, PSTR("%u:%02u"), uint16_t(_MIN(s / 3600, 999UL)), uint16_t((s / 60) % 60)); } // <= 7 bytes

static uint8_t pct_to(const celsius_t now, const celsius_t target) {
  return target > 0 ? uint8_t(_MIN(_MAX(int32_t(now), 0L) * 100L / target, 100L)) : 0;
}

// 8x8 icons (tools/lcd_mockup/icons.py)
static void icon(const uint8_t x, const uint8_t y, const uint8_t *bmp) {
  if (PAGE_CONTAINS(y, y + 7)) u8g.drawBitmapP(x, y, 1, 8, bmp);
}

/**
 * Temperature history for the sparkline: one sample a second, newest last.
 * Nozzle normally; the bed while a bed autotune runs.
 */
#define SPARK_N 76
static uint8_t spark[SPARK_N], spark_len;

static void spark_sample(const celsius_t t) {
  if (spark_len < SPARK_N) spark[spark_len++] = uint8_t(_MIN(_MAX(t, 0), 255));
  else { memmove(spark, spark + 1, SPARK_N - 1); spark[SPARK_N - 1] = uint8_t(_MIN(_MAX(t, 0), 255)); }
}

// Draw the last w samples in a box (x, y, w, h) scaled lo..hi, with a dotted target line
static void sparkline(const uint8_t x, const uint8_t y, const uint8_t w, const uint8_t h, const int16_t lo, const int16_t hi, const int16_t target) {
  if (!PAGE_CONTAINS(y, y + h - 1) || hi <= lo) return;
  auto ypix = [&](int16_t v) -> uint8_t { v = constrain(v, lo, hi); return y + h - 1 - uint8_t(int32_t(v - lo) * (h - 1) / (hi - lo)); };
  if (target > lo && target < hi) { const uint8_t ty = ypix(target); for (uint8_t i = 0; i < w; i += 2) u8g.drawPixel(x + i, ty); }
  const uint8_t n = _MIN(spark_len, w), first = spark_len - n;
  uint8_t prev = 0;
  for (uint8_t i = 0; i < n; ++i) {
    const uint8_t py = ypix(spark[first + i]), px = x + w - n + i;
    if (i) u8g.drawVLine(px, _MIN(prev, py), _MAX(prev, py) - _MIN(prev, py) + 1); else u8g.drawPixel(px, py);
    prev = py;
  }
}

void MarlinUI::draw_status_screen() {
  enum : uint8_t { S_SPLASH, S_IDLE, S_HEATING, S_PRINTING, S_DONE, S_TUNE };

  static uint8_t state, pct, pb, pcool;
  static celsius_t th, tht, tb, tbt, spark_lo, spark_hi, spark_tgt;
  static char hdr_l[22], hdr_r[12], big[8], r1[22], r2[22], r3[22], r4[10], fan_s[5], foot[22], alert[22];
  static bool show_alert, fresh, bed_icon;

  if (first_page) {
    const millis_t ms = millis();
    th = thermalManager.wholeDegHotend(0); tht = thermalManager.degTargetHotend(0);
    tb = thermalManager.wholeDegBed();     tbt = thermalManager.degTargetBed();
    const bool job = print_job_timer.isRunning() || print_job_timer.isPaused(),
               heating = (tht && th < tht - 3) || (tbt && tb < tbt - 2),
               fresh_msg = JobInfo::msg_ms && PENDING(ms, JobInfo::msg_ms + MSG_SHOW_MS) && status_message[0],
               sd = card.isFileOpen();     // Host prints have no Cura comments and no file name
    fresh = fresh_msg;

    static millis_t next_sample;
    if (ELAPSED(ms, next_sample)) { next_sample = ms + 1000; spark_sample(JobInfo::tune_heater < 0 ? tb : th); }

    state = (ms < 2500 && !job) ? S_SPLASH
          : JobInfo::tune_cycles ? S_TUNE
          : (JobInfo::show_done && !job) ? S_DONE
          : (heating && (!job || (sd && !JobInfo::layer))) ? S_HEATING
          : job ? S_PRINTING : S_IDLE;

    // Sounds: preheat done (bip-bip), first layer done (one high note), print done (three rising notes)
    static uint8_t prev_state = S_IDLE;
    static uint16_t prev_layer;
    const bool entered = state != prev_state;
    if (entered) {
      if (prev_state == S_HEATING && !job && (tht || tbt)) completion_feedback(true);  // Preheat from the menu, not print start
      if (state == S_DONE && JobInfo::result == JobInfo::DONE) { BUZZ(120, 523); BUZZ(120, 659); BUZZ(300, 784); }
      prev_state = state;
    }
    if (JobInfo::layer == 2 && prev_layer == 1) BUZZ(100, 1047);
    prev_layer = JobInfo::layer;

    show_alert = bed_icon = false;
    hdr_r[0] = r1[0] = r2[0] = r3[0] = foot[0] = alert[0] = '\0';
    pb = pct_to(tb, tbt);
    spark_lo = 20; spark_hi = 215; spark_tgt = tht;

    switch (state) {

      case S_SPLASH: break;

      case S_IDLE: {
        strcpy_P(hdr_l, PSTR("ENDER-3 PRO"));
        strcpy_P(hdr_r, (th > 50 || tb > 40) ? PSTR("HOT") : PSTR("READY"));
        sprintf_P(big, PSTR("%i*"), th);
        sprintf_P(r3, PSTR("%i*"), tb);                         // Bed, big, right column
        if (tht) sprintf_P(r1, PSTR("%i" LCD_STR_DEGREE), tht); else strcpy_P(r1, PSTR("off"));
        if (tbt) sprintf_P(r2, PSTR("%i" LCD_STR_DEGREE), tbt); else strcpy_P(r2, PSTR("off"));
        if (fresh_msg || JobInfo::result == JobInfo::NONE)
          strlcpy(foot, status_message, sizeof(foot));
        else {
          strlcpy(alert, JobInfo::name, sizeof(alert));           // Last print card: name ...
          char t[8]; fmt_hm(t, JobInfo::last_duration);
          snprintf_P(foot, sizeof(foot), PSTR("%s  %S"), t, JobInfo::result == JobInfo::DONE ? PSTR("OK") : PSTR("STOPPED"));
          #if ENABLED(PLANNER_STATS)
            const size_t n = strlen(foot);
            if (PlannerStats::starves) snprintf_P(foot + n, sizeof(foot) - n, PSTR("  %u stalls"), PlannerStats::starves);
            else strlcpy_P(foot + n, PSTR("  no stalls"), sizeof(foot) - n);
          #endif
        }
      } break;

      case S_HEATING: {
        // Heating rate from a smoothed slope, sampled every 2 s
        static millis_t prev_ms;
        static float prev_h, prev_b, rate_h, rate_b;
        const float h = thermalManager.degHotend(0), b = thermalManager.degBed();
        if (entered) { prev_ms = 0; rate_h = rate_b = 0; }
        if (!prev_ms || ELAPSED(ms, prev_ms + 2000)) {
          if (prev_ms) {
            const float dt = (ms - prev_ms) * 0.001f;
            rate_h = rate_h * 0.6f + 0.4f * (h - prev_h) / dt;
            rate_b = rate_b * 0.6f + 0.4f * (b - prev_b) / dt;
          }
          prev_ms = ms; prev_h = h; prev_b = b;
        }
        int32_t eta = 0; bool known = true;
        if (tht && th < tht - 3) { if (rate_h > 0.1f) eta = _MAX(eta, int32_t((tht - h) / rate_h)); else known = false; }
        if (tbt && tb < tbt - 2) { if (rate_b > 0.02f) eta = _MAX(eta, int32_t((tbt - b) / rate_b)); else known = false; }
        strcpy_P(hdr_l, PSTR("HEATING"));
        if (known && eta > 0) sprintf_P(hdr_r, PSTR("ready %um%02us"), uint16_t(_MIN(eta / 60, 99L)), uint16_t(eta % 60));
        sprintf_P(big, PSTR("%i*"), th);
        if (tht) sprintf_P(r1, PSTR("to %i" LCD_STR_DEGREE), tht); else strcpy_P(r1, PSTR("off"));
        sprintf_P(r2, PSTR("%i" LCD_STR_DEGREE), tb);
        sprintf_P(r3, PSTR("to %i" LCD_STR_DEGREE), tbt);
        spark_hi = _MAX(tht + 5, 60);
        if (job && sd && JobInfo::name[0]) snprintf_P(foot, sizeof(foot), PSTR("next %s"), JobInfo::name);
        else strlcpy(foot, status_message, sizeof(foot));
      } break;

      case S_PRINTING: {
        pct = get_progress_percent();
        strlcpy(hdr_l, sd && JobInfo::name[0] ? JobInfo::name : "PRINTING", sizeof(hdr_l));
        if (print_job_timer.isPaused()) strcpy_P(hdr_r, PSTR("PAUSED"));
        else sprintf_P(hdr_r, PSTR("%u%%"), pct);
        const int32_t left = JobInfo::remaining();
        if (left >= 0) fmt_hm(big, left); else strcpy_P(big, PSTR("-:--"));
        if (JobInfo::layer_count) sprintf_P(r1, PSTR("%u/%u"), JobInfo::layer, JobInfo::layer_count);
        const int16_t z = int16_t(LROUND(motion.position.z * 100));   // Hundredths, without float printing
        sprintf_P(r2, PSTR("%s%i.%02i"), z < 0 ? "-" : "", abs(z) / 100, abs(z) % 100);
        // Temperatures: plain when on target, "now>target" when not
        if (tht && abs(th - tht) > 3) sprintf_P(r3, PSTR("%i" LCD_STR_DEGREE ">%i"), th, tht); else sprintf_P(r3, PSTR("%i" LCD_STR_DEGREE), th);
        if (tbt && abs(tb - tbt) > 2) sprintf_P(r4, PSTR("%i" LCD_STR_DEGREE ">%i"), tb, tbt); else sprintf_P(r4, PSTR("%i" LCD_STR_DEGREE), tb);
        sprintf_P(fan_s, PSTR("%u"), Fan::pwmToPercent(fans[0].speed));
        spark_lo = tht ? tht - 10 : 20; spark_hi = tht ? tht + 4 : 220;
        // Bottom line: abnormal > new message > live Z on layer 1 > elapsed and expected total
        size_t n = 0;
        if (motion.feedrate_percentage != 100) n += snprintf_P(alert + n, sizeof(alert) - n, PSTR("speed %i%% "), motion.feedrate_percentage);
        if (n < sizeof(alert) && planner.flow_percentage[0] != 100) n += snprintf_P(alert + n, sizeof(alert) - n, PSTR("flow %i%% "), planner.flow_percentage[0]);
        #if ENABLED(PLANNER_STATS)
          if (n < sizeof(alert) && PlannerStats::starves) n += snprintf_P(alert + n, sizeof(alert) - n, PSTR("%u stalls"), PlannerStats::starves);
        #endif
        show_alert = n > 0;
        if (fresh_msg) strlcpy(foot, status_message, sizeof(foot));
        else if (JobInfo::layer == 1) {
          const int16_t a = JobInfo::z_adj_um();
          const uint16_t c = uint16_t(abs(a) + 5) / 10;                                     // Hundredths of a mm
          sprintf_P(foot, PSTR("%c%u.%02u"), a < 0 ? '-' : '+', c / 100, c % 100);         // "+0.04"
        }
        else {
          char e[8]; fmt_hm(e, print_job_timer.duration());
          if (left >= 0) { char t[8]; fmt_hm(t, print_job_timer.duration() + left); snprintf_P(foot, sizeof(foot), PSTR("%s / ~%s"), e, t); }
          else strlcpy(foot, e, sizeof(foot));
        }
      } break;

      case S_DONE: {
        strcpy_P(hdr_l, JobInfo::result == JobInfo::DONE ? PSTR("DONE") : PSTR("STOPPED"));
        const uint32_t d = JobInfo::last_duration;
        fmt_hm(hdr_r, d);
        strlcpy(r1, JobInfo::name, sizeof(r1));
        snprintf_P(r2, sizeof(r2), PSTR("%u  %u.%02u m"), JobInfo::layer_count, JobInfo::filament_cm / 100, JobInfo::filament_cm % 100);
        if (JobInfo::cura_total) { char c[8], r[8]; fmt_hm(c, JobInfo::cura_total); fmt_hm(r, d); snprintf_P(alert, sizeof(alert), PSTR("Cura %s real %s"), c, r); }
        // Cooling countdown to "safe to remove" (bed below 35 C), chime once when it gets there
        static celsius_t cool_from; static float rate; static millis_t prev_ms; static float prev_b; static bool chimed;
        const float b = thermalManager.degBed();
        if (entered) { cool_from = _MAX(tb, 36); prev_ms = ms; prev_b = b; rate = 0; chimed = tb <= 35; }   // No chime if it never got hot
        else if (ELAPSED(ms, prev_ms + 5000)) { rate = rate * 0.6f + 0.4f * (prev_b - b) * 1000.0f / (ms - prev_ms); prev_ms = ms; prev_b = b; }
        pcool = tb <= 35 ? 100 : uint8_t(_MIN(int32_t(cool_from - tb) * 100L / _MAX(cool_from - 35, 1), 100L));
        if (tb <= 35) { strcpy_P(r3, PSTR("cool: safe to remove")); if (!chimed) { chimed = true; BUZZ(150, 784); BUZZ(150, 1047); } }
        else if (rate > 0.005f) snprintf_P(r3, sizeof(r3), PSTR("%i" LCD_STR_DEGREE " safe in ~%u min"), tb, uint16_t(_MIN((tb - 35) / rate / 60 + 1, 99.0f)));
        else snprintf_P(r3, sizeof(r3), PSTR("%i" LCD_STR_DEGREE " cooling"), tb);
        #if ENABLED(PLANNER_STATS)
          if (PlannerStats::starves) snprintf_P(foot, sizeof(foot), PSTR("%u stalls  cpu %u/s"), PlannerStats::starves, PlannerStats::moves_per_sec());
          else snprintf_P(foot, sizeof(foot), PSTR("no stalls  cpu %u/s"), PlannerStats::moves_per_sec());
        #endif
      } break;

      case S_TUNE: {
        bed_icon = JobInfo::tune_heater < 0;
        strcpy_P(hdr_l, bed_icon ? PSTR("AUTOTUNE BED") : PSTR("AUTOTUNE NOZZLE"));
        sprintf_P(hdr_r, PSTR("%u/%u"), JobInfo::tune_cycle, JobInfo::tune_cycles);
        pct = uint8_t(uint16_t(JobInfo::tune_cycle) * 100 / JobInfo::tune_cycles);
        sprintf_P(big, PSTR("%i*"), bed_icon ? tb : th);
        spark_tgt = JobInfo::tune_target; spark_lo = spark_tgt - 12; spark_hi = spark_tgt + 10;
        sprintf_P(r1, PSTR("Cycle %u of %u at %i" LCD_STR_DEGREE), JobInfo::tune_cycle, JobInfo::tune_cycles, JobInfo::tune_target);
        if (JobInfo::tune_cycle > 1) {
          const uint32_t per = (ms - JobInfo::tune_ms) / (JobInfo::tune_cycle - 1) / 1000UL;
          sprintf_P(r2, PSTR("~%u min, saves at end"), uint16_t(_MIN((per * (JobInfo::tune_cycles - JobInfo::tune_cycle + 1)) / 60 + 1, 99UL)));
        }
        else strcpy_P(r2, PSTR("saves when done"));
      } break;
    }
  }

  set_font(FONT_MENU);

  switch (state) {
    case S_SPLASH: {
      text(31, 14, "ENDER-3 PRO");
      uint8_t x = big_text(20, 20, "2");
      if (PAGE_CONTAINS(31, 32)) { u8g.drawBox(x - 1, 31, 2, 2); }
      x = big_text(x + 3, 20, "1");
      if (PAGE_CONTAINS(31, 32)) { u8g.drawBox(x - 1, 31, 2, 2); }
      big_text(x + 3, 20, "3");
      text(70, 33, "h3ckman");
      dotted(40);
      text(25, 51, "build " GIT_REV);
      text(25, 61, "V1.1.5  1284P");
    } break;

    case S_IDLE:
      header(hdr_l, hdr_r);
      icon(4, 12, icon_nozzle); text(16, 19, r1);
      icon(70, 12, icon_bed);   text(82, 19, r2);
      big_text(4, 23, big); big_text(70, 23, r3);
      dotted(40);
      if (alert[0] && !fresh) {
        icon(2, 44, icon_layers); text(13, 51, alert);
        icon(2, 54, icon_clock);  text(13, 61, foot);
      }
      else text(2, 57, foot);
      break;

    case S_HEATING:
      header(hdr_l, hdr_r);
      icon(2, 12, icon_nozzle); text_right(19, r1);
      big_text(2, 22, big);
      sparkline(50, 22, 76, 13, spark_lo, spark_hi, spark_tgt);
      icon(2, 41, icon_bed); text(13, 48, r2); text_right(48, r3);
      if (tbt) bar(40, 42, 50, 6, pb);
      text(2, 62, foot);
      break;

    case S_PRINTING: {
      header(hdr_l, hdr_r);
      bar(0, 11, LCD_PIXEL_WIDTH, 7, pct);
      const uint8_t x = big_text(2, 22, big);
      text(x + 3, 34, "left");
      if (r1[0]) { icon(84, 21, icon_layers); text_right(28, r1); }
      icon(84, 30, icon_z); text_right(37, r2);
      dotted(40);
      icon(2, 43, icon_nozzle); text(12, 50, r3);
      { const uint8_t sx = 16 + strlen(r3) * CHAR_W; sparkline(sx, 43, 94 - sx, 9, spark_lo, spark_hi, spark_tgt); }
      icon(98, 43, icon_fan); text_right(50, fan_s);
      if (show_alert && !fresh) inv_line(icon_warn, alert);
      else if (JobInfo::layer == 1 && !fresh) inv_line(icon_z, "knob sets Z", foot);
      else {
        icon(2, 53, icon_bed); text(12, 60, r4);
        if (fresh) text(44, 61, foot); else { icon(44, 54, icon_clock); text(54, 61, foot); }
      }
    } break;

    case S_DONE:
      header(hdr_l, hdr_r);
      text(2, 18, r1);
      icon(2, 21, icon_layers); text(12, 28, r2);
      if (alert[0]) { icon(2, 30, icon_clock); text(12, 37, alert); }
      dotted(40);
      icon(2, 43, icon_bed); text(12, 50, r3);
      bar(0, 53, LCD_PIXEL_WIDTH, 5, pcool);
      text(2, 63, foot);
      break;

    case S_TUNE:
      header(hdr_l, hdr_r);
      bar(0, 11, LCD_PIXEL_WIDTH, 6, pct);
      icon(2, 21, bed_icon ? icon_bed : icon_nozzle); big_text(12, 21, big);
      sparkline(54, 20, 72, 16, spark_lo, spark_hi, spark_tgt);
      dotted(40);
      text(2, 50, r1);
      text(2, 60, r2);
      break;
  }
}

/**
 * Halt screen: what failed, on which heater, and what to do. Drawn once; the kill loop then
 * sounds an alarm until the knob is clicked (MarlinCore.cpp).
 */
extern FSTR_P ender_kill_error, ender_kill_component;

// Title, then three lines of advice. An empty title shows Marlin's own message.
static const char k_heat[]  PROGMEM = "Didn't heat up\nCheck heater and\nthermistor wiring,\nthen power-cycle.";
static const char k_run[]   PROGMEM = "Lost heat control\nThermistor loose or\nout of its block?\nFix it, power-cycle.";
static const char k_max[]   PROGMEM = "Reads too hot\nThermistor shorted or\nheater stuck on.\nSwitch power off now!";
static const char k_min[]   PROGMEM = "Reads too cold\nThermistor unplugged\nor its wire broken.\nFix it, power-cycle.";
static const char k_other[] PROGMEM = "\nPower-cycle to\nrestart.";

void ender_draw_kill_screen() {
  const FSTR_P e = ender_kill_error;
  PGM_P const adv = e == GET_TEXT_F(MSG_ERR_HEATING_FAILED)  ? k_heat
                  : e == GET_TEXT_F(MSG_ERR_THERMAL_RUNAWAY) ? k_run
                  : e == GET_TEXT_F(MSG_ERR_MAXTEMP)         ? k_max
                  : e == GET_TEXT_F(MSG_ERR_MINTEMP)         ? k_min : k_other;
  u8g.firstPage();
  do {
    ui.set_font(FONT_MENU);
    header("HALTED", "click=mute");
    if (PAGE_CONTAINS(12, 27)) u8g.drawBitmapP(2, 12, 2, 16, icon_warn_big);
    if (ender_kill_component && row_on_page(28)) { lcd_moveto(22, 28); lcd_put_u8str(ender_kill_component); }
    dotted(32);
    PGM_P p = adv;
    for (uint8_t i = 0; i < 4; ++i) {
      char b[22], c; uint8_t n = 0;
      while ((c = pgm_read_byte(p)) && c != '\n') { if (n < 21) b[n++] = c; ++p; }
      if (c) ++p;
      b[n] = '\0';
      if (!i && !n) { strncpy_P(b, e ? FTOP(e) : PSTR("Stopped"), 21); b[21] = '\0'; }
      text(i ? 2 : 22, i ? 33 + i * 9 : 19, b);
    }
  } while (u8g.nextPage());
}

// The status message is drawn as part of each layout above
void MarlinUI::draw_status_message(const bool) {}

// A button with a frame, filled when selected
static void button(const uint8_t x, const char *label, const bool selected) {
  if (!PAGE_CONTAINS(51, 62)) return;
  if (selected) u8g.drawBox(x, 51, 50, 12); else u8g.drawFrame(x, 51, 50, 12);
  u8g.setColorIndex(selected ? 0 : 1);
  lcd_moveto(x + 25 - strlen(label) * CHAR_W / 2, 60); lcd_put_u8str(label);
  u8g.setColorIndex(1);
}

/**
 * About printer: one scrolling page (knob scrolls, click goes back). Lines are composed only
 * when visible, so there's no table in RAM and no menu machinery.
 */
extern uint8_t ender_reset_cause;

#define ABOUT_LINES 12
#define ABOUT_ROWS  6

static void about_line(const uint8_t i, char *b) {
  const uint8_t n = 22;
  switch (i) {
    case 0: strcpy_P(b, PSTR("Marlin " SHORT_BUILD_VERSION " h3ckman")); break;
    case 1: strcpy_P(b, PSTR(GIT_REV "  " __DATE__)); break;
    case 2: strcpy_P(b, PSTR("V1.1.5 1284P Optiboot")); break;
    case 3: strcpy_P(b, PSTR("TMC2208x4 " STRINGIFY(BAUDRATE) " baud")); break;
    case 4: { const uint16_t e = LROUND(planner.settings.axis_steps_per_mm[E_AXIS] * 100);
              snprintf_P(b, n, PSTR("E %u.%02u steps/mm"), e / 100, e % 100); } break;
    #if HAS_LIN_ADVANCE_K
      case 5: { const uint16_t k = LROUND(planner.get_advance_k() * 100);
                snprintf_P(b, n, PSTR("Lin. Adv. K %u.%02u"), k / 100, k % 100); } break;
    #endif
    case 6: { char t[8]; fmt_hm(t, millis() / 1000);
              snprintf_P(b, n, PSTR("Up %s by %S"), t, (ender_reset_cause & RST_WATCHDOG) ? PSTR("watchdog")
                : (ender_reset_cause & RST_BROWN_OUT) ? PSTR("brown-out") : (ender_reset_cause & RST_EXTERNAL) ? PSTR("reset") : PSTR("power")); } break;
    case 7: snprintf_P(b, n, PSTR("RAM free %u B"), hal.freeMemory()); break;
    case 8: snprintf_P(b, n, PSTR("USB host %S"), !JobInfo::host_ms ? PSTR("none")
              : ELAPSED(millis(), JobInfo::host_ms + 5000) ? PSTR("idle") : PSTR("active")); break;
    case 9: snprintf_P(b, n, PSTR("Last %s"), JobInfo::result ? JobInfo::name : "-"); break;
    case 10: if (JobInfo::result) { char t[8]; fmt_hm(t, JobInfo::last_duration);
               snprintf_P(b, n, PSTR(" %S %s"), JobInfo::result == JobInfo::DONE ? PSTR("OK") : PSTR("STOPPED"), t); } break;
    #if ENABLED(PLANNER_STATS)
      case 11: if (JobInfo::result) snprintf_P(b, n, PSTR(" stalls %u cpu %u/s"), PlannerStats::starves, PlannerStats::moves_per_sec()); break;
    #endif
  }
}

void ender_about_screen() {
  static uint8_t top;
  if (ui.encoderPosition) {
    const int16_t d = int16_t(ui.encoderPosition) / int16_t(ENCODER_STEPS_PER_MENU_ITEM);
    if (d) {
      top = constrain(int16_t(top) + d, 0, ABOUT_LINES - ABOUT_ROWS);
      ui.encoderPosition = 0;
      ui.refresh();
    }
  }
  if (ui.use_click()) { top = 0; ui.goto_previous_screen(); return; }
  if (!ui.should_draw()) return;
  ui.set_font(FONT_MENU);
  char hr[8]; sprintf_P(hr, PSTR("%u/%u"), top + 1, ABOUT_LINES - ABOUT_ROWS + 1);
  header("ABOUT PRINTER", hr);
  for (uint8_t r = 0; r < ABOUT_ROWS; ++r) {
    const uint8_t base = 18 + r * 9;
    if (!row_on_page(base)) continue;
    char b[22]; b[0] = '\0';
    about_line(top + r, b);
    text(2, base, b);
  }
}

/**
 * "Print?" confirmation with what Cura wrote in the file's header (JobInfo, filled by
 * CardReader::scanFileEntryComments). The real time is Cura's estimate scaled by how the
 * last finished print compared with its own estimate.
 */
void ender_draw_print_confirm(const bool yes, const char * const fname) {
  static char l1[22], l2[22], l3[22], l4[22];
  if (ui.first_page) {
    JobInfo::clean_name(l1, fname, sizeof(l1));
    if (JobInfo::cura_total) {
      char c[8]; fmt_hm(c, JobInfo::cura_total);
      if (JobInfo::last_ratio_pct) {
        char r[8]; fmt_hm(r, JobInfo::cura_total * JobInfo::last_ratio_pct / 100);
        snprintf_P(l2, sizeof(l2), PSTR("Cura %s  real ~%s"), c, r);
      }
      else snprintf_P(l2, sizeof(l2), PSTR("Cura estimate %s"), c);
    }
    else strcpy_P(l2, PSTR("no Cura info"));
    l3[0] = l4[0] = '\0';
    if (JobInfo::filament_cm || JobInfo::layer_count)
      snprintf_P(l3, sizeof(l3), PSTR("%u.%02u m   %u layers"), JobInfo::filament_cm / 100, JobInfo::filament_cm % 100, JobInfo::layer_count);
    if (JobInfo::size_x)
      snprintf_P(l4, sizeof(l4), PSTR("%ux%ux%u mm  %s mm"), JobInfo::size_x, JobInfo::size_y, JobInfo::size_z, JobInfo::layer_h);
  }
  ui.set_font(FONT_MENU);
  header("PRINT?", nullptr);
  text(2, 18, l1); text(2, 28, l2); text(2, 37, l3); text(2, 46, l4);
  button(8, "PRINT", yes);
  button(70, "cancel", !yes);
}

#endif // HAS_MARLINUI_U8GLIB && ENDER_STATUS_SCREEN
