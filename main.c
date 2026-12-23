/* SPDX-License-Identifier: GPL-3.0-only */

/* Night Light: lowers the backlight below Apple's floor of level 6 (the PMU
 * accepts 1..63), optionally dims the picture further through the gamma
 * tables, always or within a daily window that fades in and out.
 *
 * The backlight is written straight to PMU register 0x28 with Apple's own
 * pmu_write and locks (hw.c). Apple's cached level is left alone, so its
 * setter sees no change and does not undo ours; a one-second check re-applies
 * the level if anything else does. Releasing writes Apple's cached level back.
 */

#include "dim.h"
#include "ext.h"
#include "hw.h"
#include "osos-2.0.5.h"
#include "rv_libc.h"
#include "rv_menus.h"
#include "rv_sites.h"
#include "rv_ui.h"

rv_extension_handle self;

/* Key 2 held the 0.1 gamma level; it is retired, not reused. */
enum { MODE = 1, START = 3, END = 4, BACKLIGHT = 5, EXTRA = 6 };

enum { MODE_OFF, MODE_ON, MODE_SCHEDULED };

enum { REG_LEVEL = 0x28 };

static const rv_text_id mode_labels[] = {RV_TEXT(off), RV_TEXT(on), RV_TEXT(scheduled)};
/* Index n > 0 is backlight level 6 - n. */
static const rv_text_id backlight_labels[] = {RV_TEXT(stock), RV_TEXT(value_5), RV_TEXT(value_4),
                                               RV_TEXT(value_3),     RV_TEXT(value_2), RV_TEXT(value_1)};
/* Index n is n * 10 % gamma dimming. */
static const rv_text_id extra_labels[] = {RV_TEXT(off), RV_TEXT(value_10_percent), RV_TEXT(value_20_percent), RV_TEXT(value_30_percent),
                                           RV_TEXT(value_40_percent), RV_TEXT(value_50_percent), RV_TEXT(value_60_percent), RV_TEXT(value_70_percent)};
static const rv_text_id hour_labels[] = {
    RV_TEXT(hour_00_00), RV_TEXT(hour_01_00), RV_TEXT(hour_02_00), RV_TEXT(hour_03_00), RV_TEXT(hour_04_00), RV_TEXT(hour_05_00), RV_TEXT(hour_06_00), RV_TEXT(hour_07_00),
    RV_TEXT(hour_08_00), RV_TEXT(hour_09_00), RV_TEXT(hour_10_00), RV_TEXT(hour_11_00), RV_TEXT(hour_12_00), RV_TEXT(hour_13_00), RV_TEXT(hour_14_00), RV_TEXT(hour_15_00),
    RV_TEXT(hour_16_00), RV_TEXT(hour_17_00), RV_TEXT(hour_18_00), RV_TEXT(hour_19_00), RV_TEXT(hour_20_00), RV_TEXT(hour_21_00), RV_TEXT(hour_22_00), RV_TEXT(hour_23_00),
};

static struct rv_timer *timer;
static int held; /* the backlight level we hold, 0 when Apple's applies */

static int local_minute(void) {
  uint8_t now[DateTime_bytes] __attribute__((aligned(4)));
  RTC_ReadDateTime(
      (struct DateTime *)now); /* local time: zone and DST applied */
  return now[DateTime_hour] * 60 + now[DateTime_minute];
}

static unsigned strength(void) {
  switch (rv_setting_get_int(self, MODE)) {
  case MODE_ON:
    return 256;
  case MODE_SCHEDULED:
    return dim_fraction(local_minute(), rv_setting_get_int(self, START) * 60,
                        rv_setting_get_int(self, END) * 60);
  default:
    return 0;
  }
}

static void release_backlight(void) {
  if (!held)
    return;
  int stock = hw_cached_level();
  if (stock >= 1 && stock <= hw_stock_max())
    hw_write(REG_LEVEL, (uint8_t)stock);
  held = 0;
}

static void hold_backlight(int level) {
  if (!hw_check() || level < 1 || level >= STOCK_FLOOR ||
      level > hw_stock_max()) {
    release_backlight();
    return;
  }
  uint8_t now = 0;
  if (hw_read(REG_LEVEL, &now) != 0 || now < 1 || now > 63)
    return; /* the register did not read back sanely: leave it */
  if (now != level)
    hw_write(REG_LEVEL, (uint8_t)level);
  held = level;
}

static void update(void) {
  unsigned s = strength();
  int choice = rv_setting_get_int(self, BACKLIGHT);
  int level = choice ? dim_backlight(hw_cached_level(), 6 - choice, s) : 0;
  if (level)
    hold_backlight(level);
  else
    release_backlight();
  dim_apply((unsigned)rv_setting_get_int(self, EXTRA) * 10 * s / 256);
}

static void tick(void *unused) {
  (void)unused;
  update();
}

static void changed(uint16_t key) {
  (void)key;
  if (rv_setting_get_int(self, MODE) == MODE_OFF)
    rv_timer_cancel(self, &timer);
  else if (!timer)
    timer = rv_timer_start(self, 1000, 1, tick, NULL);
  update();
  rv_ui_refresh(self, NULL);
}

/* The core stops the timer itself as the module unloads. */
static void stop(void) {
  timer = NULL;
  release_backlight();
  dim_apply(0);
}

static char caption_buffer[48];

static const char *caption(const struct rv_context *ctx) {
  (void)ctx;
  int mode = rv_setting_get_int(self, MODE);
  if (mode == MODE_OFF)
    return "Off";
  if (!hw_check())
    return "Backlight control unsupported";
  char what[24];
  int choice = rv_setting_get_int(self, BACKLIGHT);
  int extra = rv_setting_get_int(self, EXTRA);
  if (choice && extra)
    rv_format(what, sizeof what, "level %d + %d%%", 6 - choice, extra * 10);
  else if (choice)
    rv_format(what, sizeof what, "level %d", 6 - choice);
  else
    rv_format(what, sizeof what, "%d%% dimmer", extra * 10);
  if (mode == MODE_ON)
    rv_format(caption_buffer, sizeof caption_buffer, "On, %s", what);
  else
    rv_format(caption_buffer, sizeof caption_buffer, "%s-%s, %s",
              rv_text(self, hour_labels[rv_setting_get_int(self, START)]),
              rv_text(self, hour_labels[rv_setting_get_int(self, END)]), what);
  return caption_buffer;
}

static const struct rv_setting settings[] = {
    RV_SETTING_LABELLED(MODE, RV_TEXT(night_light), MODE_OFF, mode_labels),
    RV_SETTING_CHOICE(BACKLIGHT, RV_TEXT(backlight), 3,
                      backlight_labels), /* level 3 */
    RV_SETTING_CHOICE(EXTRA, RV_TEXT(extra_dimming), 0, extra_labels),
    RV_SETTING_CHOICE(START, RV_TEXT(from), 21, hour_labels),
    RV_SETTING_CHOICE(END, RV_TEXT(until), 7, hour_labels),
};

static const struct rv_row rows[] = {
    RV_ROW_SETTING(RV_TEXT(night_light), MODE),
    RV_ROW_SETTING(RV_TEXT(backlight), BACKLIGHT),
    RV_ROW_SETTING(RV_TEXT(extra_dimming), EXTRA),
    RV_ROW_SETTING(RV_TEXT(from), START),
    RV_ROW_SETTING(RV_TEXT(until), END),
};

static const struct rv_screen screens[] = {
    RV_SCREEN_LIST("night-light", RV_TEXT(night_light), rows),
};

static const struct rv_menu_entry entries[] = {
    RV_MENU_ENTRY(RV_MENU_SETTINGS, RV_SETTINGS_BRIGHTNESS,
                  RV_ROW_PUSH(RV_TEXT(night_light), "night-light"),
                  .pane = RV_PANE(.caption_text = caption,
                                  .bitmap = RV_BITMAP("settings-night-light"))),
};

static const struct rv_hook hooks[] = {
    RV_HOOK_FILTER(RV_SITE_DisplayPipe_Init_SetGammaTables_call,
                   dim_init_gamma),
};

static const struct rv_descriptor extension = {
    .size = sizeof extension,
    RV_SETTINGS(settings),
    RV_SCREENS(screens),
    RV_ENTRIES(entries),
    RV_HOOKS(hooks),
    .setting_changed = changed,
    .unload = stop,
};

const struct rv_descriptor *rv_module_entry(rv_extension_handle handle) {
  self = handle;
  return &extension;
}
