#include <stdio.h>

#include "format.h"
#include "hotkey.h"
#include "screens.h"
#include "widgets.h"

/* ---- what is missing before the recorder can run */

static const Rect LATER = {10, 198, 100, 32}, START = {120, 198, 190, 32};

void checks_update(App *a, const Input *in)
{
    if ((in->down & KEY_B) || hit(LATER, in) || ((in->down & KEY_A) && !a->lumaModules))
        app_go(a, SCR_RECORD);
    else if (a->lumaModules && ((in->down & KEY_A) || hit(START, in)))
        app_run(a, ACT_START);
    else if (in->down & KEY_START)
        a->quit = true;
}

void checks_top(App *a)
{
    static const Str module[] = {S_FR_MODULE_MISSING, S_FR_MODULE_UPDATE, S_FR_MODULE_OK, S_STATE_ERROR};
    char luma[64], size[24], room[48];
    top_title(T(S_FR_EYEBROW), T(S_FR_ALMOST));
    snprintf(luma, sizeof(luma), T(a->lumaVersion ? S_FR_LUMA_OK : S_FR_LUMA_UNKNOWN), a->lumaVersion >> 16, a->lumaVersion >> 8 & 0xFF);
    format_mb(size, sizeof(size), a->sdFreeMb);
    snprintf(room, sizeof(room), T(S_FR_SD_FREE), size);
    check_row(56, a->lumaVersion != 0, T(S_FR_LUMA), luma);
    check_row(88, a->lumaModules, T(S_FR_OPTION), T(a->lumaModules ? S_FR_ON : S_FR_OFF));
    check_row(120, a->moduleFile == MODULE_SAME ? 1 : 2, T(S_FR_MODULE), T(module[a->moduleFile]));
    check_row(152, a->st.running, T(S_FR_RUNNING), T(a->st.running ? S_FR_ON : S_FR_RUNNING_NO));
    check_row(184, a->sdFreeMb > 256, T(S_FR_SD), room);
}

void checks_bottom(App *a)
{
    const char *title = T(a->lumaModules ? S_FR_START_TITLE : S_FR_LUMA_TITLE);
    ui_text(12, 12, ui_text_size(296, 14, 10, FONT_BOLD, title), FONT_BOLD, COL_TEXT, title);
    const float h = ui_text_wrap(12, 38, 296, 11, FONT_REG, COL_SOFT, T(a->lumaModules ? S_FR_START_BODY : S_FR_LUMA_BODY));
    if (a->lumaModules) {
        ui_circle(20, 38 + h + 16, 6, COL_LED_BLUE);
        ui_text_wrap(34, 38 + h + 8, 274, 10.5f, FONT_REG, COL_MUTED, T(S_FR_LED));
    }
    button(LATER, T(S_LATER), BTN_PLAIN, !a->lumaModules);
    button(START, T(S_START), a->lumaModules ? BTN_PRIMARY : BTN_OFF, a->lumaModules);
}

/* ---- the language list */

#define COLUMNS 2

static const Rect GO = {10, 200, 300, 32};
static bool g_first;
static Lang g_saved;

static Rect lang_rect(int i) { return (Rect){10 + i % COLUMNS * 153.0f, (g_first ? 8 : 38) + i / COLUMNS * 37.0f, 147, 32}; }

void language_open(App *a, bool first)
{
    g_first = first;
    g_saved = a->cfg.lang;
    app_go(a, SCR_LANGUAGE);
}

static void language_save(App *a)
{
    if (g_first || a->cfg.lang != g_saved)
        config_set("lang", LANGS[a->cfg.lang].code);
    a->cfg.langSet = true;
    app_language(a);
    if (g_first)
        guide_open(a, a->st.running || a->lumaModules ? SCR_RECORD : SCR_CHECKS);
    else
        app_go(a, SCR_SETTINGS);
}

void language_update(App *a, const Input *in)
{
    int at = a->cfg.lang;
    if ((in->nav & KEY_DUP) && at >= COLUMNS)
        at -= COLUMNS;
    if ((in->nav & KEY_DDOWN) && at + COLUMNS < LANG_COUNT)
        at += COLUMNS;
    if ((in->nav & KEY_DLEFT) && at % COLUMNS)
        at--;
    if ((in->nav & KEY_DRIGHT) && !(at % COLUMNS) && at + 1 < LANG_COUNT)
        at++;
    for (int i = 0; i < LANG_COUNT; i++)
        if (hit(lang_rect(i), in))
            at = i;
    a->cfg.lang = (Lang)at;
    i18n_set_lang(a->cfg.lang);
    if ((in->down & KEY_A) || (g_first ? hit(GO, in) : (in->down & KEY_B) || hit(header_back(), in)))
        language_save(a);
}

void language_top(App *a)
{
    (void)a;
    ui_circle(200, 78, 30, COL_WHITE);
    ui_circle(200, 78, 27, COL_BG);
    ui_circle(200, 78, 22, COL_REC);
    ui_text_center(200, 122, 11, FONT_REG, COL_MUTED, "3DS Recorder");
    ui_text_center(200, 142, 20, FONT_BOLD, COL_TEXT, T(S_LANG_CHOOSE));
}

void language_bottom(App *a)
{
    char title[96];
    snprintf(title, sizeof(title), a->cfg.lang == LANG_EN ? "%s" : "%s · Language", T(S_LANGUAGE));
    if (!g_first)
        header(title, NULL);
    for (int i = 0; i < LANG_COUNT; i++) {
        const Rect r = lang_rect(i);
        const bool on = a->cfg.lang == (Lang)i;
        card(r, 9, on);
        ui_flag_sized(r.x + 10, r.y + r.h / 2 - 7.5f, 24, i);
        ui_text_fit(r.x + 42, r.y + 8.5f, r.w - (on ? 66 : 48), 11, FONT_BOLD, COL_TEXT, LANGS[i].name);
        if (on)
            ui_icon(ICON_CHECK, r.x + r.w - 15, r.y + r.h / 2, 13, COL_ACCENT);
    }
    focus_ring(lang_rect(a->cfg.lang), 9);
    if (g_first)
        button(GO, T(S_LANG_CONTINUE), BTN_PRIMARY, false);
}

/* ---- capturing a hotkey */

static const Rect HK[3] = {{10, 200, 94, 32}, {113, 200, 94, 32}, {216, 200, 94, 32}};
static bool g_clip, g_review, g_release;
static u32 g_held, g_chosen, g_since;

void hotkey_open(App *a, bool clip)
{
    g_clip = clip;
    g_review = false;
    g_release = true;
    g_held = g_chosen = 0;
    app_go(a, SCR_HOTKEY);
}

static Str hotkey_check(const App *a, u32 mask)
{
    const Str problem = hotkey_problem(mask);
    return problem == S_COUNT && g_clip && hotkey_overlap(mask, hotkey_mask(a->cfg.hotkey)) ? S_HK_ERR_OTHER : problem;
}

static void hotkey_save(App *a, u32 mask, bool clip)
{
    char value[48], label[64], text[192];
    hotkey_text(mask, value, sizeof(value));
    hotkey_label(mask, label, sizeof(label));
    app_set(a, clip ? "replay_hotkey" : "hotkey", value);
    snprintf(text, sizeof(text), T(clip ? S_HK_SAVED2 : S_HK_SAVED), label);
    app_say(a, text);
}

static void hotkey_choose(App *a, u32 mask)
{
    hotkey_save(a, mask, g_clip);
    if (!g_clip && hotkey_overlap(mask, hotkey_mask(a->cfg.replayHotkey)))
        hotkey_save(a, hotkey_free_clip(mask), true);
    app_go(a, SCR_SETTINGS);
}

void hotkey_update(App *a, const Input *in)
{
    const u32 held = in->held & HOTKEY_ALLOWED;
    const bool ok = g_review && hotkey_check(a, g_chosen) == S_COUNT;
    if ((in->down & KEY_START) || hit(HK[1], in)) {
        app_go(a, SCR_SETTINGS);
        return;
    }
    if (hit(HK[0], in)) {
        hotkey_choose(a, g_clip ? hotkey_free_clip(hotkey_mask(a->cfg.hotkey)) : hotkey_mask(HOTKEY_RECORD));
        return;
    }
    if (ok && hit(HK[2], in)) {
        hotkey_choose(a, g_chosen);
        return;
    }
    if (g_release) {
        g_release = held != 0;
        return;
    }
    if (g_review) {
        if (ok && (in->down & KEY_A))
            hotkey_choose(a, g_chosen);
        else if (in->down & KEY_B) {
            g_review = false;
            g_chosen = g_held = 0;
            g_release = true;
        }
        return;
    }
    if (held != g_held) {
        g_held = held;
        g_since = a->frame;
    }
    const int n = hotkey_count(held);
    if (n >= 2 && n <= 3 && a->frame - g_since >= 60) {
        g_chosen = held;
        g_review = g_release = true;
    }
}

void hotkey_top(App *a)
{
    const char *names[3] = {NULL, NULL, NULL};
    const u32 mask = g_review ? g_chosen : g_held;
    const int held = hotkey_count(mask);
    hotkey_names(mask, names, 3);
    const char *title = T(g_review ? S_HK_REVIEW_TITLE : S_HK_HOLD_TITLE);
    ui_text_center(200, 14, 10, FONT_REG, COL_MUTED, T(g_clip ? S_HK_SCREEN2 : S_HK_SCREEN));
    ui_text_center(200, 36, ui_text_size(380, 17, 11, FONT_BOLD, title), FONT_BOLD, COL_TEXT, title);
    float width[3], total = 40;
    for (int i = 0; i < 3; i++) {
        width[i] = names[i] ? ui_text_width(19, FONT_BOLD, names[i]) + 24 : 52;
        width[i] = width[i] < 52 ? 52 : width[i];
        total += width[i];
    }
    float x = 200 - total / 2;
    for (int i = 0; i < 3; i++) {
        if (i)
            ui_text_center(x - 10, 94, 18, FONT_BOLD, COL_MUTED, "+");
        if (names[i])
            ui_rrect(x, 80, width[i], 52, 11, COL_SURFACE2);
        ui_frame(x, 80, width[i], 52, 11, names[i] ? 2 : 1.2f, names[i] ? COL_ACCENT : COL_FAINT);
        ui_text_center(x + width[i] / 2, 93, 19, FONT_BOLD, names[i] ? COL_TEXT : COL_FAINT, names[i] ? names[i] : "?");
        x += width[i] + 20;
    }
    const bool counting = !g_review && held >= 2 && held <= 3;
    progress_bar((Rect){95, 156, 210, 7}, g_review ? 1 : counting ? (a->frame - g_since) / 60.0f : 0, COL_ACCENT);
    if (!g_review)
        ui_text_center(200, 174, 10.5f, held > 3 ? FONT_BOLD : FONT_REG, held > 3 ? COL_WARN : COL_MUTED, T(held > 3 ? S_HK_TOO_MANY : S_HK_HOLD_HINT));
}

void hotkey_bottom(App *a)
{
    const Str problem = g_review ? hotkey_check(a, g_chosen) : S_COUNT;
    const bool ok = problem == S_COUNT;
    const u32 now = hotkey_mask(g_clip ? a->cfg.replayHotkey : a->cfg.hotkey);
    ui_card(10, 10, 300, 32, 9, COL_SURFACE);
    ui_text(22, 18, 11, FONT_REG, COL_SOFT, T(S_HK_NOW));
    hotkey_draw(298 - hotkey_width(now), 19, now, COL_MUTED);
    float y = 52;
    if (g_review) {
        const char *text = T(ok ? S_HK_OK : problem);
        const float h = ui_text_wrap_height(254, 10.5f, FONT_REG, text) + 16;
        ui_rrect(10, y, 300, h, 9, ok ? COL_OK_BG : COL_ERR_BG);
        ui_icon(ok ? ICON_CHECK : ICON_WARN, 27, y + 15, 14, ok ? COL_OK : COL_ERR);
        ui_text_wrap(43, y + 8, 258, 10.5f, FONT_REG, ok ? COL_TEXT : COL_ERR, text);
        y += h + 10;
    }
    ui_text_wrap(12, y, 296, 10.5f, FONT_REG, COL_MUTED, T(S_HK_RULES));
    ui_text_fit(12, 180, 296, 10, FONT_REG, COL_SOFT, T(!g_review ? S_HK_KEYS_CAPTURE : ok ? S_HK_KEYS_REVIEW : S_HK_KEYS_RETRY));
    button(HK[0], T(S_RESET), BTN_PLAIN, false);
    button(HK[1], T(S_HK_KEEP), BTN_PLAIN, false);
    button(HK[2], T(S_SAVE), g_review && ok ? BTN_PRIMARY : BTN_OFF, false);
}

/* ---- removing everything */

static const Rect TICK = {22, 112, 276, 30}, UN[2] = {{22, 156, 132, 32}, {166, 156, 132, 32}};
static int g_at;

void uninstall_open(App *a)
{
    a->deleteRecordings = false;
    g_at = 1;
    app_go(a, SCR_UNINSTALL);
}

void uninstall_update(App *a, const Input *in)
{
    if (in->nav & KEY_DUP)
        g_at = 0;
    else if ((in->nav & KEY_DDOWN) && !g_at)
        g_at = 1;
    else if (in->nav & (KEY_DLEFT | KEY_DRIGHT))
        g_at = in->nav & KEY_DLEFT ? 1 : 2;
    int act = in->down & KEY_B ? 1 : in->down & KEY_A ? g_at : -1;
    if (hit(TICK, in))
        act = 0;
    for (int i = 0; i < 2; i++)
        if (hit(UN[i], in))
            act = i + 1;
    if (act == 0)
        a->deleteRecordings = !a->deleteRecordings;
    else if (act == 1)
        app_go(a, SCR_SETTINGS);
    else if (act == 2)
        app_run(a, ACT_UNINSTALL);
}

void uninstall_top(App *a)
{
    char size[24], count[40], both[80];
    top_title(T(S_UN_EYEBROW), T(S_UN_TITLE));
    format_mb(size, sizeof(size), a->files.bytes >> 20);
    snprintf(both, sizeof(both), "%s · %s", i18n_recordings(a->files.count, count, sizeof(count)), size);
    check_row(58, 0, T(S_UN_MODULE), T(S_UN_MODULE_SUB));
    check_row(92, 0, T(S_UN_SETTINGS), "config.ini, recorder.log");
    check_row(126, 0, T(S_UN_APP), envIsHomebrew() ? "3ds-recorder.3dsx" : T(S_UN_APP_CIA));
    check_row(160, !a->deleteRecordings, T(S_UN_RECORDINGS), a->deleteRecordings ? both : T(S_UN_RECORDINGS_KEEP));
}

void uninstall_bottom(App *a)
{
    char text[128], size[24], count[40];
    ui_card(10, 28, 300, 176, 12, COL_SURFACE);
    ui_text_wrap_lines(24, 42, 272, 14, FONT_BOLD, COL_TEXT, T(S_UN_ASK), 2);
    ui_text_wrap_lines(24, 66, 272, 11, FONT_REG, COL_SOFT, T(S_UN_ASK_BODY), 3);
    format_mb(size, sizeof(size), a->files.bytes >> 20);
    snprintf(text, sizeof(text), T(S_UN_ALSO), i18n_recordings(a->files.count, count, sizeof(count)), size);
    ui_rrect(TICK.x + 6, TICK.y + 6, 18, 18, 5, a->deleteRecordings ? COL_DANGER : COL_TRACK);
    if (a->deleteRecordings)
        ui_icon(ICON_CHECK, TICK.x + 15, TICK.y + 15, 14, COL_WHITE);
    ui_text(TICK.x + 32, TICK.y + 8, ui_text_size(TICK.w - 36, 11, 8, FONT_REG, text), FONT_REG, COL_TEXT, text);
    button(UN[0], T(S_CANCEL), BTN_PLAIN, false);
    button(UN[1], T(S_UNINSTALL), BTN_DANGER, false);
    focus_ring(g_at ? UN[g_at - 1] : TICK, 8);
}

void removed_update(App *a, const Input *in) { a->quit = in->tapped || (in->down & (KEY_A | KEY_B | KEY_START)); }

void removed_top(App *a)
{
    top_title("3DS Recorder", T(a->removed ? S_UN_DONE : S_UN_PARTIAL));
    ui_text_wrap(14, 58, 372, 11.5f, FONT_REG, COL_SOFT, T(a->removed ? S_UN_DONE_BODY : S_UN_PARTIAL_BODY));
}

void removed_bottom(App *a)
{
    (void)a;
    button((Rect){10, 198, 300, 32}, T(S_EXIT), BTN_PRIMARY, true);
}

#ifdef UI_TOUR
void hotkey_tour(int state)
{
    g_review = state > 0;
    g_release = true;
    g_held = 0;
    g_chosen = state == 1 ? KEY_R | KEY_SELECT : state == 2 ? KEY_L | KEY_R : 0;
}
#endif
