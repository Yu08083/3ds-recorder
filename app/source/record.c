#include <math.h>
#include <stdio.h>

#include "../../sysmod/source/shared.h"
#include "format.h"
#include "hotkey.h"
#include "prepare.h"
#include "screens.h"
#include "widgets.h"

enum { ITEM_RECORD, ITEM_REPLAY, ITEM_MODULE, ITEM_PLAY, ITEM_SEND, ITEM_COUNT };

static const Rect ITEM[ITEM_COUNT] = {{8, 8, 304, 90}, {8, 106, 148, 46}, {164, 106, 148, 46}, {8, 160, 148, 36}, {164, 160, 148, 36}};
static int g_focus;
static float g_replayAt, g_moduleAt;

static bool usable(const App *a, int item)
{
    return item == ITEM_RECORD || (!app_recording(a) && a->want == WANT_NONE && (item < ITEM_PLAY || a->files.newest[0]));
}

static void replay_toggle(App *a)
{
    if (!a->cfg.replay && a->sdFreeMb < REPLAY_NEED_MB) {
        app_say(a, T(S_MSG_REPLAY_SPACE));
        return;
    }
    app_set(a, "replay", a->cfg.replay ? "off" : "on");
    a->replayWarned = false;
    if (a->cfg.replay && !a->st.running && a->lumaModules)
        app_run(a, ACT_START);
    char key[48], text[256];
    hotkey_label(hotkey_mask(a->cfg.replayHotkey), key, sizeof(key));
    snprintf(text, sizeof(text), T(a->cfg.replay ? S_MSG_REPLAY_ON : S_MSG_REPLAY_OFF), key);
    app_say(a, text);
}

static void activate(App *a, int item)
{
    if (!usable(a, item))
        return;
    const bool needsLuma = !a->st.running && !a->lumaModules;
    if ((item == ITEM_RECORD || item == ITEM_MODULE) && needsLuma)
        app_go(a, SCR_CHECKS);
    else if (item == ITEM_RECORD && a->want == WANT_NONE)
        app_record(a, !app_recording(a));
    else if (item == ITEM_REPLAY)
        replay_toggle(a);
    else if (item == ITEM_MODULE)
        app_run(a, a->st.running && !app_update_ready(a) ? ACT_STOP : ACT_START);
    else if (item == ITEM_PLAY)
        player_open_name(a, a->files.newest, a->files.newestBytes);
    else if (item == ITEM_SEND)
        phone_open(a, a->files.newest);
}

static int step(const App *a, u32 keys)
{
    static const s8 next[ITEM_COUNT][4] = {{0, 1, 0, 0}, {0, 3, 1, 2}, {0, 4, 1, 2}, {1, 3, 3, 4}, {2, 4, 3, 4}};
    const int way = keys & KEY_DUP ? 0 : keys & KEY_DDOWN ? 1 : keys & KEY_DLEFT ? 2 : keys & KEY_DRIGHT ? 3 : -1;
    const int to = way < 0 ? g_focus : next[g_focus][way];
    return usable(a, to) ? to : usable(a, g_focus) ? g_focus : ITEM_RECORD;
}

void record_update(App *a, const Input *in)
{
    g_focus = step(a, in->nav);
    int act = in->down & KEY_A ? g_focus : in->down & KEY_Y ? ITEM_PLAY : in->down & KEY_X ? ITEM_SEND : -1;
    for (int i = 0; i < ITEM_COUNT; i++)
        if (hit(ITEM[i], in) && usable(a, i))
            act = g_focus = i;
    if (act >= 0)
        activate(a, act);
    if (in->down & KEY_START)
        a->quit = true;
}

static const char *state_text(const App *a)
{
    if (!a->st.running || a->st.state == REC_STATE_EXITED)
        return T(S_STATE_OFF);
    switch (a->st.state) {
    case REC_STATE_STARTING: return T(S_STATE_STARTING);
    case REC_STATE_SAVING: return T(S_STATE_SAVING);
    case REC_STATE_ERROR: return T(S_STATE_ERROR);
    default: return T(S_STATE_READY);
    }
}

static void draw_recording(const App *a)
{
    char clock[16], value[4][32], sub[32];
    format_clock(clock, sizeof(clock), a->st.recSeconds * 1000);
    const float pulse = 0.5f + 0.5f * sinf(a->frame * 0.09f);
    ui_circle(34, 81, 12 + 3 * pulse, COL_ERR_BG);
    ui_circle(34, 81, 9, COL_REC);
    ui_text(58, 52, 42, FONT_BOLD, COL_TEXT, clock);
    format_bytes(value[0], sizeof(value[0]), (u64)a->st.recKb << 10);
    format_rate(value[1], sizeof(value[1]), a->st.recSeconds ? a->st.recKb / a->st.recSeconds : 0);
    snprintf(value[2], sizeof(value[2]), "%lu", a->st.framesTop + a->st.framesBot);
    snprintf(sub, sizeof(sub), T(S_SKIPPED), (unsigned)a->st.dropped);
    format_mb(value[3], sizeof(value[3]), a->sdFreeMb);
    stat_card((Rect){14, 116, 120, 52}, T(S_FILE), value[0], value[1]);
    stat_card((Rect){140, 116, 120, 52}, T(S_FRAMES), value[2], sub);
    snprintf(sub, sizeof(sub), T(S_MINUTES), (unsigned)minutes_left(a));
    stat_card((Rect){266, 116, 120, 52}, T(S_SD_FREE), value[3], sub);
    ui_text_wrap_lines(14, 178, 372, 10.5f, FONT_REG, COL_SOFT, T(S_WHOLE_CONSOLE_BODY), 3);
}

static void draw_latest(const App *a)
{
    char text[96], jobs[96];
    ui_card(14, 118, 372, 110, 10, COL_SURFACE);
    if (!a->files.newest[0]) {
        char key[48];
        hotkey_label(hotkey_mask(a->cfg.hotkey), key, sizeof(key));
        snprintf(text, sizeof(text), T(S_NO_RECORDINGS_HINT), key);
        ui_text(30, 148, 13, FONT_BOLD, COL_TEXT, T(S_NO_RECORDINGS));
        ui_text_wrap(30, 170, 340, 10.5f, FONT_REG, COL_MUTED, text);
        return;
    }
    ui_rrect(23, 128, 150, 90, 6, COL_SURFACE2);
    if (!app_last_picture(a, 23, 128, 0.75f))
        ui_icon(ICON_PLAY, 98, 173, 24, COL_FAINT);
    ui_text(186, 129, 10, FONT_REG, COL_MUTED, T(S_LAST));
    format_name(text, sizeof(text), a->files.newest, true);
    ui_text(186, 144, ui_text_size(192, 13, 10, FONT_BOLD, text), FONT_BOLD, COL_TEXT, text);
    char size[24], count[40];
    format_bytes(size, sizeof(size), a->files.newestBytes);
    snprintf(text, sizeof(text), "%s · %s", size, i18n_recordings(a->files.count, count, sizeof(count)));
    ui_text_fit(186, 164, 192, 10, FONT_REG, COL_MUTED, text);
    int done = -1;
    const PrepareState state = prepare_state(a->files.newest, &done);
    if (format_jobs(jobs, sizeof(jobs)))
        ui_text_fit(186, 181, 192, 10, FONT_REG, COL_SOFT, jobs);
    else if (state == PS_READY)
        ui_text_fit(186, 181, 192, 10, FONT_REG, COL_OK, T(S_GAL_PREP_READY));
    else if (state == PS_WORKING || (state == PS_QUEUED && done > 0 && a->cfg.convertAuto)) {
        snprintf(text, sizeof(text), T(S_GAL_PREP_PCT), done / 10);
        ui_text(186, 181, 10, FONT_REG, COL_SOFT, text);
    }
    const float x = 186 + ui_key_hint(186, 202, "Y", T(S_PLAY)) + 12;
    ui_key_hint(x, 202, "X", T(S_PH_HINT));
}

void record_top(App *a)
{
    static const Str screens[] = {S_BOTH, S_TOP, S_BOTTOM};
    const bool recording = app_recording(a);
    char text[96], free[24], left[24], quality[48];
    snprintf(text, sizeof(text), "3DS Recorder %s %s · %s", APP_VERSION, APP_CHANNEL, a->new3ds ? "New 3DS" : "Old 3DS");
    ui_text(14, 11, 10, FONT_REG, COL_MUTED, text);
    if (recording) {
        ui_pill(386, 12, "REC", COL_ERR, COL_ERR_BG, true);
        draw_recording(a);
        return;
    }
    const char *state = state_text(a);
    ui_text(14, 25, ui_text_size(270, 18, 12, FONT_BOLD, state), FONT_BOLD, COL_TEXT, state);
    ui_pill(386, 16, T(a->st.running ? S_PILL_ON : S_PILL_OFF), a->st.running ? COL_OK : COL_SOFT, a->st.running ? COL_OK_BG : COL_SURFACE,
            a->st.running);
    const Rect box = {14, 58, 88, 52};
    snprintf(text, sizeof(text), "%d fps", a->cfg.fps);
    snprintf(left, sizeof(left), T(S_MINUTES), (unsigned)minutes_left(a));
    format_mb(free, sizeof(free), a->sdFreeMb);
    snprintf(quality, sizeof(quality), "%s · %s", T(S_QUALITY), T(a->cfg.lossless ? S_Q_LOSSLESS : S_Q_AUTO));
    stat_card(box, T(S_FPS), text, quality);
    stat_card((Rect){box.x + 94.7f, box.y, box.w, box.h}, T(S_SCREENS), T(screens[a->cfg.screens]), T(a->cfg.audio ? S_SOUND_ON : S_SOUND_OFF));
    stat_card((Rect){box.x + 189.3f, box.y, box.w, box.h}, T(S_REPLAY), a->cfg.replay ? "ON" : "OFF", NULL);
    stat_card((Rect){box.x + 284, box.y, box.w, box.h}, T(S_SD_FREE), free, left);
    draw_latest(a);
}

static void draw_switch(const App *a, int item, const char *title, const char *sub, bool on, float *at)
{
    const Rect r = ITEM[item];
    const bool enabled = usable(a, item);
    card(r, 10, false);
    ui_text(r.x + 10, r.y + 7, ui_text_size(r.w - 58, 11.5f, 8, FONT_BOLD, title), FONT_BOLD, enabled ? COL_TEXT : COL_FAINT, title);
    ui_text(r.x + 10, r.y + 27, ui_text_size(r.w - 18, 9.5f, 7.5f, FONT_REG, sub), FONT_REG, enabled ? COL_MUTED : COL_FAINT, sub);
    ui_toggle(r.x + r.w - 41, r.y + 6, ease(at, on, 0.3f), enabled);
}

static void draw_shortcut(const App *a, int item, Icon icon, const char *title)
{
    const Rect r = ITEM[item];
    const u32 color = usable(a, item) ? COL_TEXT : COL_FAINT;
    card(r, 10, false);
    ui_icon(icon, r.x + 20, r.y + r.h / 2, 16, color);
    const float px = ui_text_size(r.w - 44, 11, 7.5f, FONT_BOLD, title);
    ui_text(r.x + 37, r.y + r.h / 2 - px * 0.68f, px, FONT_BOLD, color, title);
}

static void draw_record_button(const App *a)
{
    const Rect r = ITEM[ITEM_RECORD];
    const bool recording = app_recording(a), waiting = a->want != WANT_NONE || (a->st.running && a->st.state == REC_STATE_SAVING);
    const float cx = r.x + 46, cy = r.y + r.h / 2;
    ui_card(r.x, r.y, r.w, r.h, 12, recording ? COL_ERR_BG : pressed(r) ? COL_SURFACE2 : COL_SURFACE);
    ui_circle(cx, cy, 31, COL_WHITE);
    ui_circle(cx, cy, 28, recording ? COL_ERR_BG : COL_SURFACE);
    if (waiting)
        ui_spinner(cx, cy, 15, COL_REC);
    else if (recording)
        ui_rrect(cx - 11, cy - 11, 22, 22, 5, COL_REC);
    else
        ui_circle(cx, cy, 24, a->st.running || a->lumaModules ? COL_REC : COL_FAINT);
    const Str title = waiting ? a->want == WANT_RECORD ? S_STATE_STARTING : S_STATE_SAVING : recording ? S_TILE_STOP : S_REC_START;
    const float width = r.w - 100, h = ui_text_wrap_height(width, 15, FONT_BOLD, T(title)), y = cy - (h + 20) / 2;
    ui_text_wrap_lines(r.x + 90, y, width, 15, FONT_BOLD, recording ? COL_ERR : COL_TEXT, T(title), 2);
    const u32 mask = hotkey_mask(a->cfg.hotkey);
    const float x = r.x + 90 + ui_text(r.x + 90, y + h + 5, 10, FONT_REG, COL_MUTED, T(S_START_STOP)) + 5;
    if (x + hotkey_width(mask) < r.x + r.w - 4)
        hotkey_draw(x, y + h + 4.5f, mask, COL_MUTED);
}

void record_bottom(App *a)
{
    char key[48], clip[64];
    draw_record_button(a);
    hotkey_label(hotkey_mask(a->cfg.replayHotkey), key, sizeof(key));
    snprintf(clip, sizeof(clip), T(S_TILE_REPLAY_ON), key);
    draw_switch(a, ITEM_REPLAY, T(S_REPLAY), a->cfg.replay ? clip : T(S_TILE_REPLAY_OFF), a->cfg.replay, &g_replayAt);
    const bool update = app_update_ready(a);
    draw_switch(a, ITEM_MODULE, T(S_TILE_RECORDER), T(update ? S_FR_MODULE_UPDATE : a->st.running ? S_TILE_RECORDER_ON_SHORT : S_TILE_RECORDER_OFF_SHORT),
                a->st.running && !update, &g_moduleAt);
    draw_shortcut(a, ITEM_PLAY, ICON_PLAY, T(S_LATEST_PLAY));
    draw_shortcut(a, ITEM_SEND, ICON_PHONE, T(S_LATEST_SEND));
    if (!usable(a, g_focus))
        g_focus = ITEM_RECORD;
    focus_ring(ITEM[g_focus], g_focus == ITEM_RECORD ? 12 : 10);
}

#ifdef UI_TOUR
void record_tour(int focus) { g_focus = focus; }
#endif
