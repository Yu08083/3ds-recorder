#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../sysmod/source/shared.h"
#include "format.h"
#include "hotkey.h"
#include "prepare.h"
#include "screens.h"
#include "widgets.h"

typedef enum {
    ROW_FPS, ROW_SCREENS, ROW_BOTTOM_FPS, ROW_QUALITY, ROW_SOUND, ROW_HOTKEY, ROW_CLIP_KEY, ROW_LED, ROW_AUTOSTART, ROW_CONVERT,
    ROW_LID, ROW_LANGUAGE, ROW_UNINSTALL, ROW_COUNT
} Row;

#define ROW_H 34
#define TITLE_H 24

static const Rect VIEW = {0, 0, BOTTOM_W, PAGE_H};
static const Str NAME[ROW_COUNT] = {
    S_FPS, S_SCREENS, S_BOTTOM_FPS, S_QUALITY, S_SOUND, S_HK_REC, S_HK_CLIP, S_LED, S_AUTOSTART, S_CONVERT, S_LID_WORK, S_LANGUAGE, S_UNINSTALL_ROW,
};
static const int BOTTOM_FPS[] = {0, 15, 10, 5, 1};
static int g_focus;
static Scroll g_scroll;
static float g_knob[ROW_COUNT];

static Str group_title(Row row)
{
    return row == ROW_FPS ? S_GRP_RECORDING : row == ROW_HOTKEY ? S_GRP_RECORDER : row == ROW_CONVERT ? S_GRP_APP : S_COUNT;
}

static bool shown(const App *a, Row row) { return row != ROW_BOTTOM_FPS || a->cfg.screens == SCREENS_BOTH; }

static float row_top(const App *a, Row row)
{
    float y = 4;
    for (int i = 0; i <= (int)row; i++) {
        y += group_title(i) != S_COUNT ? TITLE_H : 0;
        y += i < (int)row && shown(a, i) ? ROW_H : 0;
    }
    return y;
}

static float content_height(const App *a) { return row_top(a, ROW_COUNT - 1) + ROW_H + 4; }

static Rect row_rect(const App *a, Row row) { return (Rect){8, row_top(a, row) - g_scroll.pos, 302, ROW_H - 4}; }

static bool row_choice(const App *a, Row row, Choice *c)
{
    switch (row) {
    case ROW_FPS: *c = (Choice){{"15", "20", "30"}, 3, a->cfg.fps == 15 ? 0 : a->cfg.fps == 20 ? 1 : 2}; return true;
    case ROW_SCREENS: *c = (Choice){{T(S_BOTH), T(S_TOP), T(S_BOTTOM)}, 3, a->cfg.screens}; return true;
    case ROW_QUALITY: *c = (Choice){{T(S_Q_AUTO), T(S_Q_LOSSLESS)}, 2, a->cfg.lossless}; return true;
    case ROW_LED: *c = (Choice){{T(S_LED_PULSE), T(S_LED_SOLID), T(S_LED_OFF)}, 3, 2 - a->cfg.led}; return true;
    case ROW_CONVERT: *c = (Choice){{T(S_CONVERT_AUTO), T(S_CONVERT_MANUAL)}, 2, !a->cfg.convertAuto}; return true;
    default: return false;
    }
}

static bool row_switch(const App *a, Row row, bool *on)
{
    *on = row == ROW_SOUND ? a->cfg.audio : row == ROW_AUTOSTART ? a->cfg.autostart : a->cfg.lidWork;
    return row == ROW_SOUND || row == ROW_AUTOSTART || row == ROW_LID;
}

static void choose(App *a, Row row, int option)
{
    static const char *const key[ROW_COUNT] = {[ROW_FPS] = "fps", [ROW_SCREENS] = "screens", [ROW_QUALITY] = "quality", [ROW_LED] = "led",
                                               [ROW_CONVERT] = "convert"};
    static const char *const value[ROW_COUNT][3] = {
        [ROW_FPS] = {"15", "20", "30"}, [ROW_SCREENS] = {"both", "top", "bottom"}, [ROW_QUALITY] = {"auto", "lossless"},
        [ROW_LED] = {"pulse", "solid", "off"}, [ROW_CONVERT] = {"auto", "manual"},
    };
    Choice c;
    if (!row_choice(a, row, &c) || option < 0 || option >= c.count || option == c.selected)
        return;
    app_set(a, key[row], value[row][option]);
    if (row == ROW_CONVERT)
        prepare_set_auto(a->cfg.convertAuto);
}

static int bottom_index(const App *a)
{
    for (int i = 0; i < 5; i++)
        if (BOTTOM_FPS[i] == a->cfg.bottomFps && a->cfg.bottomFps < a->cfg.fps)
            return i;
    return 0;
}

static void bottom_step(App *a, int by, bool round)
{
    int i = bottom_index(a);
    do {
        i = round ? (i + by + 5) % 5 : i + by;
        if (i < 0 || i > 4)
            return;
    } while (BOTTOM_FPS[i] >= a->cfg.fps);
    char value[8];
    snprintf(value, sizeof(value), "%d", BOTTOM_FPS[i]);
    app_set(a, "bottom_fps", value);
}

static void switch_to(App *a, Row row, bool on)
{
    static const char *const key[ROW_COUNT] = {[ROW_SOUND] = "audio", [ROW_AUTOSTART] = "autostart", [ROW_LID] = "lid_work"};
    bool now;
    if (!row_switch(a, row, &now) || now == on)
        return;
    if (row == ROW_AUTOSTART && on && !recorder_luma_patching_on()) {
        app_say(a, T(S_MSG_AUTO_PATCHING));
        return;
    }
    app_set(a, key[row], on ? "on" : "off");
    if (row != ROW_AUTOSTART)
        return;
    a->autoUntil = on ? a->frame + 60 * 6 : 0;
    a->autoWarned = false;
    if (!on)
        app_say(a, T(S_MSG_AUTO_OFF));
}

void settings_autostart_poll(App *a)
{
    const bool known = a->st.running && a->st.readable, on = a->cfg.autostart && a->cfg.guideSeen;
    const u32 state = known ? a->st.autoState : REC_AUTO_OFF;
    if (on && state == REC_AUTO_FAILED_START) {
        a->autoUntil = 0;
        app_set(a, "autostart", "off");
        app_say_important(a, T(S_MSG_AUTO_FAILED));
    } else if (a->autoUntil && state != REC_AUTO_OFF) {
        a->autoUntil = 0;
        app_say(a, T(state == REC_AUTO_ON ? S_MSG_AUTO_ON : state == REC_AUTO_NO_PATCHING ? S_MSG_AUTO_PATCHING :
                     state == REC_AUTO_ERROR ? S_MSG_AUTO_SD_ERROR : S_MSG_AUTO_UNSUPPORTED));
        if (state != REC_AUTO_ON)
            app_set(a, "autostart", "off");
    } else if (a->autoUntil && a->frame > a->autoUntil) {
        a->autoUntil = 0;
        app_say(a, T(S_MSG_AUTO_LATER));
    } else if (!a->autoUntil && on && state == REC_AUTO_NO_PATCHING && !a->autoWarned) {
        a->autoWarned = true;
        app_say(a, T(S_MSG_AUTO_PATCHING));
    }
}

static void activate(App *a, Row row)
{
    Choice c;
    bool on;
    if (row_choice(a, row, &c))
        choose(a, row, (c.selected + 1) % c.count);
    else if (row_switch(a, row, &on))
        switch_to(a, row, !on);
    else if (row == ROW_BOTTOM_FPS)
        bottom_step(a, 1, true);
    else if (row == ROW_LANGUAGE)
        language_open(a, false);
    else if (row == ROW_UNINSTALL)
        uninstall_open(a);
    else
        hotkey_open(a, row == ROW_CLIP_KEY);
}

static void adjust(App *a, Row row, int by)
{
    Choice c;
    if (row_choice(a, row, &c))
        choose(a, row, c.selected + by);
    else if (row == ROW_BOTTOM_FPS)
        bottom_step(a, by, false);
    else
        switch_to(a, row, by > 0);
}

static void tap(App *a, Row row, const Input *in)
{
    const Rect r = row_rect(a, row);
    Choice c;
    g_focus = row;
    if (row_choice(a, row, &c)) {
        Rect option[3];
        choice_layout(r, &c, option);
        for (int i = 0; i < c.count; i++)
            if (hit(option[i], in))
                choose(a, row, i);
    } else if (row == ROW_BOTTOM_FPS)
        bottom_step(a, in->x > r.x + r.w - 32 || in->x < r.x + r.w - 130 ? 1 : -1, in->x < r.x + r.w - 130);
    else
        activate(a, row);
}

void settings_update(App *a, const Input *in)
{
    const int by = in->nav & KEY_DDOWN ? 1 : in->nav & KEY_DUP ? -1 : 0;
    int to = g_focus + by;
    if (to >= 0 && to < ROW_COUNT && !shown(a, to))
        to += by;
    if (by && to >= 0 && to < ROW_COUNT) {
        g_focus = to;
        const float title = group_title(to) != S_COUNT ? TITLE_H : 0;
        scroll_show(&g_scroll, VIEW, row_top(a, to) - title, ROW_H - 4 + title, content_height(a));
    }
    if (in->nav & (KEY_DLEFT | KEY_DRIGHT))
        adjust(a, g_focus, in->nav & KEY_DRIGHT ? 1 : -1);
    if (in->tapped && in->y < PAGE_H)
        for (int i = 0; i < ROW_COUNT; i++)
            if (shown(a, i) && hit(row_rect(a, i), in)) {
                tap(a, i, in);
                break;
            }
    scroll_update(&g_scroll, in, VIEW, content_height(a));
    if (in->down & KEY_A)
        activate(a, g_focus);
    else if (in->down & KEY_B)
        app_go(a, SCR_RECORD);
}

/* ---- drawing */

static void row_note(const App *a, Row row, char *out, size_t size)
{
    static const Str notes[ROW_COUNT] = {[ROW_BOTTOM_FPS] = S_BOTTOM_FPS_NOTE, [ROW_AUTOSTART] = S_AUTOSTART_NOTE, [ROW_CONVERT] = S_CONVERT_NOTE,
                                         [ROW_LID] = S_LID_WORK_NOTE, [ROW_UNINSTALL] = S_UN_ASK_BODY, [ROW_QUALITY] = S_QUALITY_NOTE,
                                         [ROW_HOTKEY] = S_HK_RULES, [ROW_CLIP_KEY] = S_HK_RULES, [ROW_LANGUAGE] = S_LANG_CHOOSE};
    if (notes[row])
        snprintf(out, size, "%s", T(notes[row]));
    else
        snprintf(out, size, T(S_SETTINGS_NOTE), (unsigned)(4096 / mb_per_minute(a)));
    const char *name = T(NAME[row]);
    const size_t length = strlen(name);
    if (strncmp(out, name, length) == 0 && strncmp(out + length, "：", 3) == 0)
        memmove(out, out + length + 3, strlen(out + length + 3) + 1);
}

void settings_top(App *a)
{
    const Row row = g_focus;
    char note[768], rate[32], minute[32], room[32], file[32];
    const Str group = row < ROW_HOTKEY ? S_GRP_RECORDING : row < ROW_CONVERT ? S_GRP_RECORDER : S_GRP_APP;
    snprintf(note, sizeof(note), "%s · %s", T(S_SETTINGS), T(group));
    top_title(note, T(NAME[row]));
    row_note(a, row, note, sizeof(note));
    const bool sizes = row <= ROW_SOUND;
    const float most = sizes ? 110 : 172;
    float px = 11.5f;
    while (px > 9 && ui_text_wrap_height(344, px, FONT_REG, note) > most - 20)
        px -= 0.5f;
    const float h = ui_text_wrap_height(344, px, FONT_REG, note) + 20;
    ui_card(14, 54, 372, h, 10, COL_SURFACE);
    ui_text_wrap(28, 63, 344, px, FONT_REG, COL_SOFT, note);
    if (!sizes)
        return;
    const u32 perMinute = mb_per_minute(a);
    format_rate(rate, sizeof(rate), perMinute * 1024 / 60);
    format_mb(minute, sizeof(minute), perMinute);
    snprintf(room, sizeof(room), T(S_MINUTES), (unsigned)minutes_left(a));
    snprintf(file, sizeof(file), T(S_MINUTES), (unsigned)(4096 / perMinute));
    const char *value[] = {rate, minute, file, room};
    const Str label[] = {S_STREAM, S_PER_MIN, S_FILE, S_FITS};
    for (int i = 0; i < 4; i++)
        stat_card((Rect){14 + i * 94.7f, 174, 88, 48}, T(label[i]), value[i], NULL);
}

static void draw_bottom_fps(const App *a, Rect r)
{
    char text[16];
    const int fps = BOTTOM_FPS[bottom_index(a)];
    snprintf(text, sizeof(text), "%d fps", fps);
    const char *label = fps ? text : T(S_BOTTOM_SAME);
    const float px = ui_text_size(92, 10.5f, 8, FONT_BOLD, label), cx = r.x + r.w - 78;
    ui_icon(ICON_BACK, cx - 56, r.y + r.h / 2, 11, COL_MUTED);
    ui_icon(ICON_NEXT, cx + 62, r.y + r.h / 2, 11, COL_MUTED);
    ui_text_center(cx + 3, r.y + r.h / 2 - px * 0.68f, px, FONT_BOLD, COL_TEXT, label);
}

static void draw_row(const App *a, Row row)
{
    const Rect r = row_rect(a, row);
    const float middle = r.y + r.h / 2, right = r.x + r.w - 22;
    Choice c;
    bool on;
    card(r, 8, row == g_focus);
    float used = 24;
    if (row_choice(a, row, &c)) {
        Rect option[3];
        choice_layout(r, &c, option);
        choice_draw(r, &c);
        used = r.x + r.w - option[0].x + 6;
    } else if (row_switch(a, row, &on)) {
        ui_toggle(r.x + r.w - 42, middle - 9, ease(&g_knob[row], on, 0.3f), true);
        used = 50;
    } else if (row == ROW_BOTTOM_FPS) {
        draw_bottom_fps(a, r);
        used = 146;
    } else {
        ui_icon(ICON_NEXT, r.x + r.w - 12, middle, 11, COL_MUTED);
        if (row == ROW_HOTKEY || row == ROW_CLIP_KEY) {
            const u32 mask = hotkey_mask(row == ROW_HOTKEY ? a->cfg.hotkey : a->cfg.replayHotkey);
            used = hotkey_width(mask) + 28;
            hotkey_draw(right - hotkey_width(mask), middle - 7, mask, COL_MUTED);
        } else if (row == ROW_LANGUAGE) {
            const char *name = LANGS[a->cfg.lang].name;
            used = ui_text_width(10, FONT_REG, name) + 28;
            ui_text_right(right, middle - 6.8f, 10, FONT_REG, COL_MUTED, name);
        }
    }
    char name[128];
    snprintf(name, sizeof(name), row == ROW_LANGUAGE && a->cfg.lang != LANG_EN ? "%s · Language" : "%s", T(NAME[row]));
    const float px = ui_text_size(r.w - used - 12, 11, 7.5f, FONT_BOLD, name);
    ui_text_fit(r.x + 10, middle - px * 0.68f, r.w - used - 8, px, FONT_BOLD, row == ROW_UNINSTALL ? COL_ERR : COL_TEXT, name);
}

void settings_bottom(App *a)
{
    for (int i = 0; i < ROW_COUNT; i++) {
        const Rect r = row_rect(a, i);
        const Str title = group_title(i);
        if (title != S_COUNT && r.y - TITLE_H < PAGE_H && r.y > 0)
            ui_text(r.x + 4, r.y - TITLE_H + 6, 10.5f, FONT_BOLD, COL_ACCENT, T(title));
        if (shown(a, i) && r.y + r.h > 0 && r.y < PAGE_H)
            draw_row(a, i);
    }
    focus_ring(row_rect(a, g_focus), 8);
    scroll_bar(&g_scroll, VIEW, content_height(a));
}

#ifdef UI_TOUR
void settings_tour(int focus)
{
    g_focus = focus;
    g_scroll.pos = focus * ROW_H > 150 ? focus * ROW_H - 100 : 0;
}
#endif
