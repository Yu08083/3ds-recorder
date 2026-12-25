#include <stdio.h>
#include <string.h>

#include "format.h"
#include "player.h"
#include "prepare.h"
#include "screens.h"
#include "widgets.h"

#define SHOW_FRAMES 180

static const Rect BAR = {14, 146, 292, 24}, PREV = {62, 180, 38, 38}, BACK10 = {104, 180, 34, 38}, PLAY = {140, 178, 42, 42},
                  AHEAD10 = {184, 180, 34, 38}, FOLLOWING = {222, 180, 38, 38}, MUTE = {12, 184, 38, 30}, LEAVE = {270, 184, 38, 30};
static C3D_Tex g_screen[2];
static bool g_textures, g_scrub, g_wasPaused;
static float g_scrubAt;
static u32 g_until;
static char g_name[32];
static Screen g_back;

static void hold_all(bool on)
{
    gal_hold(on);
    app_hold_reads(on);
    prepare_hold(PREP_HOLD_PLAYER, on);
}

static void free_textures(void)
{
    for (int i = 0; i < 2 && g_textures; i++)
        C3D_TexDelete(&g_screen[i]);
    g_textures = false;
}

static bool start(App *a, const GalItem *it)
{
    snprintf(g_name, sizeof(g_name), "%s", it->name);
    g_scrub = false;
    g_until = a->frame + SHOW_FRAMES;
    app_log("play: %s (%llu KB, %lu ms)", it->name, it->bytes >> 10, it->durationMs);
    return player_start(it->name, it->info ? it->durationMs : 0);
}

void player_open(App *a, const GalItem *it)
{
    hold_all(true);
    g_back = a->screen;
    g_textures = C3D_TexInit(&g_screen[0], PLAYER_TEX_W, PLAYER_TEX_H, GPU_RGB565);
    if (g_textures && !C3D_TexInit(&g_screen[1], PLAYER_TEX_W, PLAYER_TEX_H, GPU_RGB565)) {
        C3D_TexDelete(&g_screen[0]);
        g_textures = false;
    }
    if (!g_textures || !start(a, it)) {
        free_textures();
        hold_all(false);
        app_say(a, T(S_PLAY_FAILED));
        return;
    }
    for (int i = 0; i < 2; i++)
        C3D_TexSetFilter(&g_screen[i], GPU_LINEAR, GPU_LINEAR);
    app_go(a, SCR_PLAYER);
}

void player_open_name(App *a, const char *name, u64 bytes)
{
    GalItem it = {.bytes = bytes};
    snprintf(it.name, sizeof(it.name), "%.31s", name);
    gal_read_info(&it);
    it.info = true;
    player_open(a, &it);
}

void player_close(App *a)
{
    player_stop();
    free_textures();
    hold_all(false);
    if (g_back == SCR_GALLERY)
        gallery_focus(g_name);
    app_go(a, g_back);
}

static void play_other(App *a, int step)
{
    GalItem it;
    if (g_back != SCR_GALLERY || !gallery_neighbour(g_name, step, &it))
        return;
    const bool muted = player_muted();
    player_stop();
    if (!start(a, &it)) {
        app_say(a, T(S_PLAY_FAILED));
        free_textures();
        hold_all(false);
        app_go(a, g_back);
        return;
    }
    player_set_mute(muted);
}

static void scrub(const Input *in)
{
    const bool on = in->touching && in->firstY >= BAR.y - 4 && in->firstY < BAR.y + BAR.h && in->firstX >= BAR.x - 6 && in->firstX < BAR.x + BAR.w + 6;
    if (on) {
        if (!g_scrub) {
            g_wasPaused = player_paused();
            if (!g_wasPaused && !player_ended())
                player_toggle_pause();
        }
        g_scrub = true;
        g_scrubAt = (in->x - BAR.x) / BAR.w;
        g_scrubAt = g_scrubAt < 0 ? 0 : g_scrubAt > 1 ? 1 : g_scrubAt;
    } else if (g_scrub) {
        g_scrub = false;
        player_seek((s64)(g_scrubAt * player_duration_ms()));
        if (!g_wasPaused && player_paused())
            player_toggle_pause();
    }
}

void player_update(App *a, const Input *in)
{
    const bool shown = a->frame < g_until || player_paused() || player_ended();
    if (in->down || in->nav || in->touching || in->tapped)
        g_until = a->frame + SHOW_FRAMES;
    if (player_duration_ms() && shown)
        scrub(in);
    if ((in->down & KEY_A) || (shown && hit(PLAY, in)))
        player_toggle_pause();
    static const struct { u32 key; const Rect *at; int by; } seeks[] = {{KEY_DLEFT, &BACK10, -10}, {KEY_DRIGHT, &AHEAD10, 10}, {KEY_DDOWN, NULL, -60}, {KEY_DUP, NULL, 60}};
    for (int i = 0; i < 4; i++)
        if ((in->nav & seeks[i].key) || (shown && seeks[i].at && hit(*seeks[i].at, in)))
            player_seek((s64)player_time_ms() + seeks[i].by * 1000);
    if ((in->down & KEY_Y) || (shown && hit(MUTE, in)))
        player_set_mute(!player_muted());
    if ((in->down & KEY_B) || (shown && hit(LEAVE, in)))
        player_close(a);
    else if ((in->down & KEY_L) || (shown && hit(PREV, in)))
        play_other(a, -1);
    else if ((in->down & KEY_R) || (shown && hit(FOLLOWING, in)))
        play_other(a, 1);
}

static bool controls(const App *a) { return g_scrub || player_paused() || player_ended() || a->frame < g_until; }

static u32 shown_time(void) { return g_scrub ? (u32)(g_scrubAt * player_duration_ms()) : player_time_ms(); }

void player_top(App *a)
{
    const int shown = g_textures ? player_present(&g_screen[0], &g_screen[1]) : 0;
    ui_rect(0, 0, TOP_W, SCREEN_H, RGBA(0, 0, 0, 0xFF));
    if (shown & 1)
        ui_tex_screen(&g_screen[0], 400, 200, 120);
    else if (player_bottom_only())
        ui_text_center(200, 112, 11, FONT_REG, COL_FAINT, T(S_PL_BOTTOM_ONLY));
    else
        ui_spinner(200, 120, 14, COL_ACCENT);
    if (!controls(a))
        return;
    char now[16], total[16], text[64];
    format_name(text, sizeof(text), g_name, false);
    float w = ui_text_width(10.5f, FONT_BOLD, text) + 20;
    ui_rrect(12, 10, w, 22, 11, RGBA(0x0A, 0x09, 0x10, 0xC8));
    ui_text(22, 14, 10.5f, FONT_BOLD, COL_TEXT, text);
    format_clock(now, sizeof(now), shown_time());
    format_clock(total, sizeof(total), player_duration_ms());
    snprintf(text, sizeof(text), "%s / %s", now, total);
    w = ui_text_width(10.5f, FONT_BOLD, text) + 20;
    ui_rrect(388 - w, 10, w, 22, 11, RGBA(0x0A, 0x09, 0x10, 0xC8));
    ui_text(398 - w, 14, 10.5f, FONT_BOLD, COL_TEXT, text);
    if (player_file_audio() && !player_has_audio()) {
        const float h = ui_text_wrap_height(352, 10, FONT_BOLD, T(S_PL_NO_DSP)) + 10;
        ui_rrect(12, 40, 376, h, 8, RGBA(0x0A, 0x09, 0x10, 0xC8));
        ui_text_wrap(24, 44, 352, 10, FONT_BOLD, COL_WARN, T(S_PL_NO_DSP));
    }
}

static void round_button(Rect r, Icon icon, float size, u32 color)
{
    if (pressed(r))
        ui_circle(r.x + r.w / 2, r.y + r.h / 2, r.h / 2, COL_SURFACE2);
    ui_icon(icon, r.x + r.w / 2, r.y + r.h / 2, size, color);
}

void player_bottom(App *a)
{
    ui_rect(0, 0, BOTTOM_W, SCREEN_H, RGBA(0, 0, 0, 0xFF));
    if (player_both() || player_bottom_only())
        ui_tex_screen(&g_screen[1], 320, 160, 120);
    else
        ui_text_center(160, 64, 11, FONT_REG, COL_FAINT, T(S_PL_TOP_ONLY));
    if (!controls(a))
        return;
    const u32 length = player_duration_ms(), now = shown_time();
    const float at = length ? (float)now / length : 0, x = BAR.x + BAR.w * (at > 1 ? 1 : at), y = BAR.y + BAR.h / 2;
    ui_rect(0, 138, BOTTOM_W, SCREEN_H - 138, RGBA(0x13, 0x11, 0x1A, 0xEC));
    progress_bar((Rect){BAR.x, y - 2.5f, BAR.w, 5}, at, COL_ACCENT);
    ui_circle(x, y, g_scrub ? 9 : 7, COL_WHITE);
    const bool list = g_back == SCR_GALLERY;
    round_button(MUTE, player_muted() || !player_has_audio() ? ICON_MUTE : ICON_SOUND, 18, player_has_audio() ? COL_TEXT : COL_FAINT);
    round_button(LEAVE, ICON_CROSS, 18, COL_TEXT);
    round_button(PREV, ICON_PREV_FILE, 20, list ? COL_TEXT : COL_FAINT);
    round_button(FOLLOWING, ICON_NEXT_FILE, 20, list ? COL_TEXT : COL_FAINT);
    round_button(BACK10, ICON_RW, 20, COL_TEXT);
    round_button(AHEAD10, ICON_FF, 20, COL_TEXT);
    ui_circle(PLAY.x + PLAY.w / 2, PLAY.y + PLAY.h / 2, 21, pressed(PLAY) ? COL_ACCENT : COL_WHITE);
    ui_icon(player_ended() ? ICON_REPEAT : player_paused() && !g_scrub ? ICON_PLAY : ICON_PAUSE, PLAY.x + PLAY.w / 2, PLAY.y + PLAY.h / 2, 22, COL_BG);
    char far[48];
    snprintf(far, sizeof(far), "%s", T(S_PL_FAR));
    const float width = ui_key_hint_width("←→", T(S_PL_SEEK)) + ui_key_hint_width("↑↓", far) + ui_key_hint_width("L R", T(S_PL_OTHER)) + 20;
    float hx = 160 - width / 2;
    hx += ui_key_hint(hx, 222, "←→", T(S_PL_SEEK)) + 10;
    hx += ui_key_hint(hx, 222, "↑↓", far) + 10;
    ui_key_hint(hx, 222, "L R", T(S_PL_OTHER));
}
