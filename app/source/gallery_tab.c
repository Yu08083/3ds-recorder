#include <math.h>
#include <stdio.h>
#include <string.h>

#include "format.h"
#include "hotkey.h"
#include "prepare.h"
#include "screens.h"
#include "widgets.h"

#define ROW_H 43
#define SLOTS 6

static const Rect VIEW = {0, 30, BOTTOM_W, PAGE_H - 30}, SELECT_BTN = {236, 3, 76, 24}, ALL_BTN = {156, 3, 74, 24};
static const Rect ASK[2] = {{22, 140, 132, 32}, {166, 140, 132, 32}};

static C3D_Tex g_screen[2], g_thumb[SLOTS];
static u32 g_thumbShown[SLOTS], g_version, g_previewVersion, g_clips;
static bool g_open, g_textures, g_select, g_ask, g_askDelete, g_follow;
static int g_at;
static char g_name[32], g_newest[48];
static u32 g_count;
static Scroll g_scroll;

static void open_once(void)
{
    if (g_open)
        return;
    g_open = g_textures = true;
    for (int i = 0; i < 2; i++)
        g_textures = g_textures && C3D_TexInit(&g_screen[i], GAL_TEX_W, GAL_TEX_H, GPU_RGB565);
    for (int i = 0; i < SLOTS; i++)
        g_textures = g_textures && C3D_TexInit(&g_thumb[i], GAL_THUMB_W, GAL_THUMB_H, GPU_RGB565);
    for (int i = 0; i < 2 && g_textures; i++)
        C3D_TexSetFilter(&g_screen[i], GPU_LINEAR, GPU_LINEAR);
    for (int i = 0; i < SLOTS && g_textures; i++)
        C3D_TexSetFilter(&g_thumb[i], GPU_LINEAR, GPU_LINEAR);
    gal_start();
}

void gallery_close(void)
{
    if (g_open)
        gal_stop();
    g_open = false;
}

void gallery_focus(const char *name)
{
    snprintf(g_name, sizeof(g_name), "%s", name);
    g_version = 0;
    g_follow = true;
}

void gallery_enter(App *a)
{
    const bool known = g_open;
    open_once();
    gal_hold(false);
    if (known && (g_count != a->files.count || strcmp(g_newest, a->files.newest) != 0 || g_clips != prepare_clips_done()))
        gal_rescan();
    g_count = a->files.count;
    snprintf(g_newest, sizeof(g_newest), "%s", a->files.newest);
    g_clips = prepare_clips_done();
    g_ask = false;
}

void gallery_leave(App *a)
{
    (void)a;
    gal_lock();
    gal_mark(-1, false);
    gal_unlock();
    g_select = g_ask = false;
}

bool gallery_neighbour(const char *name, int step, GalItem *out)
{
    bool found = false;
    gal_lock();
    const GalList *l = gal_list();
    for (int i = 0; i < l->count && !found; i++)
        if (strcmp(l->items[i].name, name) == 0)
            for (int k = i + step; k >= 0 && k < l->count && !found; k += step)
                if ((found = l->items[k].info && l->items[k].readable))
                    *out = l->items[k];
    gal_unlock();
    return found;
}

static Rect row_rect(int i) { return (Rect){8, VIEW.y + i * ROW_H - g_scroll.pos, 302, ROW_H - 5}; }

static void follow_list(const GalList *l)
{
    if (l->version == g_version)
        return;
    g_version = l->version;
    for (int i = 0; i < l->count && g_name[0]; i++)
        if (strcmp(l->items[i].name, g_name) == 0) {
            g_at = i;
            break;
        }
    if (g_at >= l->count)
        g_at = l->count ? l->count - 1 : 0;
    if (g_follow && l->loaded) {
        scroll_show(&g_scroll, VIEW, g_at * ROW_H, ROW_H - 5, l->count * ROW_H);
        g_follow = false;
    }
}

static void check_deleted(App *a)
{
    const GalDelete d = gal_delete_state();
    if (!d.total)
        return;
    char text[128];
    if (!d.finished) {
        if (d.total > 1 && a->frame % 20 == 0) {
            snprintf(text, sizeof(text), T(S_DELETING_N), d.done + 1, d.total);
            snprintf(a->msg, sizeof(a->msg), "%s", text);
            a->msgUntil = a->frame + 60;
        }
        return;
    }
    a->msg[0] = 0;
    if (d.failed)
        app_say(a, T(S_DEL_FAILED));
    else if (d.total == 1)
        app_say(a, T(S_DELETED));
    else {
        snprintf(text, sizeof(text), T(S_DELETED_N), (unsigned)d.done);
        app_say(a, text);
    }
    gal_delete_seen();
    app_refresh(a, true);
}

static void set_select(bool on)
{
    g_select = on;
    if (!on)
        gal_mark(-1, false);
}

static void ask_update(App *a, const Input *in)
{
    if (in->nav & (KEY_DLEFT | KEY_DRIGHT))
        g_askDelete = !g_askDelete;
    const bool yes = hit(ASK[1], in) || ((in->down & KEY_A) && g_askDelete);
    if (!yes && !hit(ASK[0], in) && !(in->down & (KEY_A | KEY_B)))
        return;
    g_ask = false;
    focus_reset();
    if (!yes)
        return;
    app_log("delete: %s", g_select ? "the selected ones" : g_name);
    if (!gal_delete(g_select ? NULL : g_name))
        return;
    g_select = false;
    app_say(a, T(S_DELETING));
}

void gallery_update(App *a, const Input *in)
{
    check_deleted(a);
    if (prepare_clips_done() != g_clips) {
        g_clips = prepare_clips_done();
        gal_rescan();
        app_refresh(a, true);
    }
    if (g_ask) {
        ask_update(a, in);
        return;
    }
    const bool deleting = gal_delete_state().total != 0;
    enum { NOTHING, PLAY, SEND, BACK } act = NOTHING;
    GalItem chosen;
    gal_lock();
    const GalList *l = gal_list();
    follow_list(l);
    const int n = l->count, before = g_at;
    if (in->nav & KEY_DUP)
        g_at--;
    if (in->nav & KEY_DDOWN)
        g_at++;
    if (in->nav & KEY_DLEFT)
        g_at -= 4;
    if (in->nav & KEY_DRIGHT)
        g_at += 4;
    g_at = g_at >= n ? n - 1 : g_at;
    g_at = g_at < 0 ? 0 : g_at;
    if (g_at != before)
        scroll_show(&g_scroll, VIEW, g_at * ROW_H, ROW_H - 5, n * ROW_H);
    bool use = (in->down & KEY_A) != 0;
    if (in->tapped && in->y >= VIEW.y && in->y < PAGE_H) {
        const int row = (int)((in->y - VIEW.y + g_scroll.pos) / ROW_H);
        if (row < n) {
            use = g_select || row == g_at;
            g_at = row;
        }
    }
    if (n) {
        chosen = l->items[g_at];
        snprintf(g_name, sizeof(g_name), "%s", chosen.name);
        if (use && g_select)
            gal_mark(g_at, !chosen.marked);
        else if (chosen.info && chosen.readable)
            act = use ? PLAY : (in->down & KEY_Y) && !g_select ? SEND : NOTHING;
        if (g_select && ((in->down & KEY_Y) || hit(ALL_BTN, in))) {
            u64 bytes;
            gal_mark(-1, gal_marked(&bytes) < n);
        }
        if ((in->down & KEY_SELECT) || hit(SELECT_BTN, in))
            set_select(!g_select);
        else if ((in->down & KEY_B) && g_select)
            set_select(false);
        else if (in->down & KEY_B)
            act = BACK;
        u64 bytes;
        if ((in->down & KEY_X) && !deleting && (!g_select || gal_marked(&bytes))) {
            g_ask = true;
            g_askDelete = false;
            focus_reset();
        }
    } else if (in->down & KEY_B)
        act = BACK;
    gal_unlock();
    scroll_update(&g_scroll, in, VIEW, n * ROW_H);
    gal_look_at((int)(g_scroll.pos / ROW_H));
    if (n)
        gal_want_preview(g_name);
    if (act == BACK)
        app_go(a, SCR_RECORD);
    else if (act == PLAY)
        player_open(a, &chosen);
    else if (act == SEND)
        phone_open(a, chosen.name);
}

/* ---- drawing */

static void upload(C3D_Tex *texture, const u16 *pixels, size_t bytes)
{
    memcpy(texture->data, pixels, bytes);
    C3D_TexFlush(texture);
}

static void draw_screen(Rect r, C3D_Tex *texture, float width, int state)
{
    if (state > 0) {
        ui_tex(texture, width, 240, r.x, r.y, r.w / width);
        ui_frame(r.x, r.y, r.w, r.h, 2, 1, COL_FAINT);
        return;
    }
    ui_rrect(r.x, r.y, r.w, r.h, 6, COL_SURFACE);
    if (state)
        ui_icon(ICON_WARN, r.x + r.w / 2, r.y + r.h / 2, 18, COL_FAINT);
    else
        ui_spinner(r.x + r.w / 2, r.y + r.h / 2, 9, COL_FAINT);
}

static void draw_empty_top(const App *a, bool loaded)
{
    char key[48], hint[160];
    top_title(T(S_TILE_GALLERY), T(loaded ? S_NO_RECORDINGS : S_GAL_LOADING));
    if (!loaded)
        return;
    hotkey_label(hotkey_mask(a->cfg.hotkey), key, sizeof(key));
    snprintf(hint, sizeof(hint), T(S_NO_RECORDINGS_HINT), key);
    ui_text_wrap(14, 60, 372, 11, FONT_REG, COL_SOFT, hint);
}

static void draw_details(const GalItem *it, float x)
{
    char length[24], size[24], kind[48], lost[24], about[96];
    const Rect box = {x, 66, 103, 38};
    format_mb(size, sizeof(size), it->bytes >> 20);
    const char *labels[4] = {T(S_DURATION), T(S_SIZE), T(S_FPS), T(S_DROPPED)}, *values[4] = {length, size, kind, lost};
    const bool ready = it->info && it->readable;
    if (ready) {
        format_length(length, sizeof(length), it);
        snprintf(kind, sizeof(kind), "%u fps", it->fps);
        snprintf(lost, sizeof(lost), it->ended ? "%lu" : "—", it->dropped);
    }
    for (int i = 0; i < 4; i++) {
        const Rect r = {box.x + i % 2 * 109, box.y + i / 2 * 44, box.w, box.h};
        ui_card(r.x, r.y, r.w, r.h, 7, COL_SURFACE);
        ui_text_fit(r.x + 7, r.y + 4, r.w - 12, 9, FONT_REG, COL_MUTED, labels[i]);
        if (ready || i == 1)
            ui_text(r.x + 7, r.y + 17, ui_text_size(r.w - 12, 13, 9, FONT_BOLD, values[i]), FONT_BOLD, COL_TEXT, values[i]);
    }
    if (it->info && !it->readable) {
        ui_text_wrap(x, 158, 212, 10, FONT_REG, COL_WARN, T(S_UNREADABLE));
        return;
    }
    if (!ready)
        return;
    snprintf(about, sizeof(about), "%s%s%s · %s", it->clip ? T(S_GAL_CLIP) : "", it->clip ? " · " : "",
             T(it->both ? S_BOTH_SCREENS : it->bottomOnly ? S_BOTTOM_SCREEN : S_TOP_SCREEN), T(it->audio ? S_WITH_SOUND : S_NO_SOUND));
    ui_text_fit(x, 156, 212, 10, FONT_REG, COL_SOFT, about);
    if (!it->ended) {
        ui_card(x, 173, 212, 34, 6, COL_WARN_BG);
        ui_icon(ICON_WARN, x + 14, 190, 14, COL_WARN);
        ui_text_wrap_lines(x + 28, 177, 180, 9.5f, FONT_BOLD, COL_WARN, T(S_NOT_CLOSED), 2);
    }
}

void gallery_top(App *a)
{
    gal_lock();
    const GalList *l = gal_list();
    const GalPreview *p = gal_preview();
    if (g_textures && p->version != g_previewVersion && p->top && p->bottom) {
        g_previewVersion = p->version;
        upload(&g_screen[0], p->top, GAL_TEX_W * GAL_TEX_H * 2);
        upload(&g_screen[1], p->bottom, GAL_TEX_W * GAL_TEX_H * 2);
    }
    if (!l->loaded || !l->count) {
        draw_empty_top(a, l->loaded);
        gal_unlock();
        return;
    }
    const GalItem it = l->items[g_at < l->count ? g_at : 0];
    const bool mine = g_textures && strcmp(p->name, it.name) == 0, ok = mine && p->ok, bottom = mine && p->hasBottom;
    gal_unlock();
    if (it.info && it.bottomOnly)
        draw_screen((Rect){12, 14, 152, 114}, &g_screen[1], 320, bottom ? 1 : mine ? -1 : 0);
    else {
        draw_screen((Rect){12, 14, 152, 91.2f}, &g_screen[0], 400, ok ? 1 : mine ? -1 : 0);
        if (!it.info || it.both)
            draw_screen((Rect){27, 112, 122, 91.5f}, &g_screen[1], 320, bottom ? 1 : mine ? -1 : 0);
    }
    char text[64];
    const float x = 176;
    snprintf(text, sizeof(text), T(S_GAL_NTH), g_at + 1, l->count);
    ui_text(x, 11, 10, FONT_REG, COL_MUTED, text);
    format_name(text, sizeof(text), it.name, true);
    ui_text(x, 25, ui_text_size(212, 14, 10, FONT_BOLD, text), FONT_BOLD, COL_TEXT, text);
    ui_text(x, 47, 8.5f, FONT_REG, COL_FAINT, it.name);
    draw_details(&it, x);
    static const char *const keys[3] = {"A", "Y", "X"};
    const Str hints[2][3] = {{S_PLAY, S_PH_HINT, S_DELETE}, {S_SELECT, S_SELECT_ALL, S_DELETE}};
    float width = 20;
    for (int i = 0; i < 3; i++)
        width += ui_key_hint_width(keys[i], T(hints[g_select][i]));
    float hx = fmaxf(12, 388 - width);
    for (int i = 0; i < 3; i++)
        hx += ui_key_hint(hx, 215, keys[i], T(hints[g_select][i])) + 10;
}

static void draw_state(const App *a, const GalItem *it, Rect r, float *room)
{
    char text[64] = "";
    u32 color = COL_SOFT;
    int done = -1;
    const PrepareState state = prepare_state(it->name, &done);
    if (state == PS_READY) {
        snprintf(text, sizeof(text), "MP4");
        color = COL_OK;
    } else if (state == PS_FAILED) {
        snprintf(text, sizeof(text), "%s", T(S_GAL_PREP_FAILED));
        color = COL_FAINT;
    } else if (state == PS_WORKING || (state == PS_QUEUED && done > 0 && a->cfg.convertAuto)) {
        snprintf(text, sizeof(text), "MP4 %d%%", done / 10);
        color = state == PS_WORKING ? COL_SOFT : COL_FAINT;
    }
    if (!text[0])
        return;
    const float px = ui_text_size(*room * 0.6f, 9.5f, 7.5f, FONT_BOLD, text);
    ui_text_right(r.x + r.w - 10, r.y + 21, px, FONT_BOLD, color, text);
    *room -= ui_text_width(px, FONT_BOLD, text) + 6;
}

static void draw_row(const App *a, const GalItem *it, int index)
{
    const Rect r = row_rect(index);
    const int slot = index % SLOTS;
    const float shift = g_select ? 26 : 0, px = r.x + 5 + shift, x = px + 66;
    card(r, 8, index == g_at || it->marked);
    if (g_select) {
        ui_circle(r.x + 17, r.y + r.h / 2, 9, it->marked ? COL_FILL : COL_TRACK);
        if (it->marked)
            ui_icon(ICON_CHECK, r.x + 17, r.y + r.h / 2, 12, COL_WHITE);
    }
    if (it->thumb && g_textures) {
        if (g_thumbShown[slot] != it->thumbId) {
            upload(&g_thumb[slot], it->thumb, GAL_THUMB_W * GAL_THUMB_H * 2);
            g_thumbShown[slot] = it->thumbId;
        }
        ui_tex(&g_thumb[slot], GAL_THUMB_DRAWN_W, GAL_THUMB_DRAWN_H, px, r.y + 2, 0.567f);
    } else {
        ui_rrect(px, r.y + 2, 57, 34, 4, COL_BG);
        if (it->thumbFailed || (it->info && !it->readable))
            ui_icon(ICON_WARN, px + 28, r.y + 19, 14, COL_FAINT);
    }
    char text[96], size[24], length[24];
    format_name(text, sizeof(text), it->name, false);
    ui_text(x, r.y + 3, 12.5f, FONT_BOLD, COL_TEXT, text);
    if (it->info && it->readable) {
        format_length(length, sizeof(length), it);
        ui_text_right(r.x + r.w - 10, r.y + 4, 11.5f, FONT_BOLD, COL_TEXT, length);
    }
    float room = r.x + r.w - 10 - x;
    draw_state(a, it, r, &room);
    format_mb(size, sizeof(size), it->bytes >> 20);
    const bool bad = it->info && !it->readable, cut = it->info && it->readable && !it->ended;
    snprintf(text, sizeof(text), "%s%s%s", bad ? T(S_UNREADABLE) : cut ? T(S_GAL_CUT) : it->info && it->clip ? T(S_GAL_CLIP) : "",
             bad || cut || (it->info && it->clip) ? " · " : "", size);
    ui_text_fit(x, r.y + 21, room, 10, FONT_REG, bad || cut ? COL_WARN : it->info && it->clip ? COL_INFO : COL_MUTED, text);
}

static void draw_ask(const GalList *l)
{
    char title[96], body[256], size[24], when[48];
    u64 bytes = 0;
    const int marked = g_select ? gal_marked(&bytes) : 0;
    const GalItem *it = &l->items[g_at];
    if (g_select) {
        format_mb(size, sizeof(size), bytes >> 20);
        snprintf(title, sizeof(title), T(S_DEL_MANY), (unsigned)marked);
        snprintf(body, sizeof(body), T(S_DEL_MANY_BODY), size);
    } else {
        format_mb(size, sizeof(size), it->bytes >> 20);
        format_name(when, sizeof(when), it->name, true);
        snprintf(title, sizeof(title), "%s", T(S_DEL_TITLE));
        snprintf(body, sizeof(body), T(S_DEL_BODY), when, size);
    }
    ui_rect(0, 0, BOTTOM_W, PAGE_H, COL_SCRIM);
    ui_card(10, 34, 300, 150, 12, COL_SURFACE);
    ui_text_wrap_lines(24, 46, 272, 13.5f, FONT_BOLD, COL_TEXT, title, 2);
    ui_text_wrap_lines(24, 84, 272, 10.5f, FONT_REG, COL_SOFT, body, 4);
    button(ASK[0], T(S_CANCEL), BTN_PLAIN, !g_askDelete);
    button(ASK[1], T(S_DEL_BTN), BTN_DANGER, g_askDelete);
}

void gallery_bottom(App *a)
{
    char text[128], size[24], count[40];
    gal_lock();
    const GalList *l = gal_list();
    const int first = (int)(g_scroll.pos / ROW_H);
    for (int i = first; i < l->count && row_rect(i).y < PAGE_H; i++)
        draw_row(a, &l->items[i], i);
    if (l->count && !g_ask && g_at >= first - 1 && row_rect(g_at).y < PAGE_H)
        focus_ring(row_rect(g_at), 8);
    scroll_bar(&g_scroll, VIEW, l->count * ROW_H);
    ui_rect(0, 0, BOTTOM_W, VIEW.y - 2, COL_BG);
    if (!l->loaded)
        ui_spinner(160, 100, 12, COL_ACCENT);
    u64 bytes = 0;
    const int marked = g_select ? gal_marked(&bytes) : 0;
    format_mb(size, sizeof(size), (g_select ? bytes : l->bytes) >> 20);
    if (g_select)
        snprintf(text, sizeof(text), T(S_SELECTED), (unsigned)marked, size);
    else if (!format_jobs(text, sizeof(text)))
        snprintf(text, sizeof(text), "%s · %s", i18n_recordings(l->count, count, sizeof(count)), size);
    const float room = g_select ? ALL_BTN.x - 16 : SELECT_BTN.x - 16, px = ui_text_size(room, 11, 7.5f, FONT_BOLD, text);
    ui_text(10, 15 - px * 0.68f, px, FONT_BOLD, COL_SOFT, text);
    if (l->count) {
        if (g_select)
            button(ALL_BTN, T(S_SELECT_ALL), BTN_PLAIN, false);
        button(SELECT_BTN, T(g_select ? S_DONE : S_SELECT), g_select ? BTN_PRIMARY : BTN_PLAIN, false);
    }
    if (g_ask && l->count)
        draw_ask(l);
    gal_unlock();
}

#ifdef UI_TOUR
void gallery_tour(int step)
{
    gal_lock();
    set_select(step == 1 || step == 3);
    if (g_select)
        for (int i = 0; i < 3; i++)
            gal_mark(i, i != 1);
    gal_unlock();
    g_ask = step >= 2;
    g_askDelete = step == 3;
}
#endif
