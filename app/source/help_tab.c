#include <stdio.h>
#include <string.h>

#include "hotkey.h"
#include "screens.h"
#include "widgets.h"

#define TOPICS 10
#define ROWS (TOPICS + 1)
#define ROW_H 30
#define GUIDE_PAGES 4
#define TEXT_TOP 52
#define TEXT_BOTTOM 214

static const Rect VIEW = {0, 0, BOTTOM_W, PAGE_H};
static const Str TITLE[TOPICS] = {S_H1, S_H2, S_H3, S_H4, S_H5, S_H6, S_H7, S_H8, S_H9, S_H10};
static const Str BODY[TOPICS] = {S_H1_BODY, S_H2_BODY, S_H3_BODY, S_H4_BODY, S_H5_BODY, S_H6_BODY, S_H7_BODY, S_H8_BODY, S_H9_BODY, S_H10_BODY};
static const Str GUIDE_TITLE[GUIDE_PAGES] = {S_G1_TITLE, S_G2_TITLE, S_G3_TITLE, S_G4_TITLE};
static const Str GUIDE_BODY[GUIDE_PAGES] = {S_G1_BODY, S_G2_BODY, S_G3_BODY, S_G4_BODY};
static const Rect SKIP = {10, 200, 100, 32}, NEXT = {120, 200, 190, 32};

static int g_row = 1, g_page, g_guide;
static Screen g_after;
static Scroll g_scroll;

static void body_text(const App *a, char *out, size_t size)
{
    char key[48];
    const Str body = BODY[g_row - 1];
    hotkey_label(hotkey_mask(body == S_H8_BODY ? a->cfg.replayHotkey : a->cfg.hotkey), key, sizeof(key));
    snprintf(out, size, T(body), key, key);
}

static int lines_per_page(float px) { return (int)((TEXT_BOTTOM - TEXT_TOP) / (px * 1.3f)); }

static int page_count(const App *a)
{
    char text[2560];
    if (!g_row || BODY[g_row - 1] == S_H2_BODY)
        return 1;
    body_text(a, text, sizeof(text));
    const int each = lines_per_page(11);
    return (ui_text_lines(372, 11, FONT_REG, text) + each - 1) / each;
}

static void open_row(App *a, int row)
{
    if (row == 0)
        guide_open(a, SCR_HELP);
    else if (row == g_row)
        g_page = (g_page + 1) % page_count(a);
    else {
        g_row = row;
        g_page = 0;
    }
}

static Rect row_rect(int i) { return (Rect){8, 4 + i * ROW_H - g_scroll.pos, 302, ROW_H - 4}; }

void help_update(App *a, const Input *in)
{
    const float content = ROWS * ROW_H + 6;
    const int by = in->nav & KEY_DDOWN ? 1 : in->nav & KEY_DUP ? -1 : 0, to = g_row + by;
    if (by && to >= 0 && to < ROWS) {
        g_row = to;
        g_page = 0;
        scroll_show(&g_scroll, VIEW, 4 + to * ROW_H, ROW_H - 4, content);
    }
    const int turn = in->nav & KEY_DRIGHT ? 1 : in->nav & KEY_DLEFT ? -1 : 0;
    if (turn && g_page + turn >= 0 && g_page + turn < page_count(a))
        g_page += turn;
    if (in->tapped && in->y < PAGE_H)
        for (int i = 0; i < ROWS; i++)
            if (hit(row_rect(i), in)) {
                open_row(a, i);
                return;
            }
    scroll_update(&g_scroll, in, VIEW, content);
    if (in->down & KEY_A)
        open_row(a, g_row);
    else if (in->down & KEY_B)
        app_go(a, SCR_RECORD);
}

static void draw_lamps(void)
{
    static const u32 lamp[] = {COL_LED_BLUE, COL_REC, COL_LED_BLUE_FAINT, COL_LED_GREEN, COL_REC, COL_SURFACE2};
    const char *text = T(S_H2_BODY);
    float px = 11.5f;
    while (px > 9 && ui_text_wrap_height(346, px, FONT_REG, text) + 6 * 6 > TEXT_BOTTOM - TEXT_TOP + 12)
        px -= 0.5f;
    float y = TEXT_TOP;
    for (int i = 0; i < 6 && *text; i++) {
        char line[256];
        const size_t length = strcspn(text, "\n");
        snprintf(line, sizeof(line), "%.*s", (int)length, text);
        ui_circle(23, y + px * 0.68f, 5.5f, lamp[i]);
        y += ui_text_wrap(40, y, 346, px, FONT_REG, COL_SOFT, line) + 6;
        text += length + (text[length] == '\n');
    }
}

void help_top(App *a)
{
    char text[2560];
    if (!g_row) {
        top_title(T(S_HELP_TITLE), T(S_GUIDE_OPEN));
        for (int i = 0; i < GUIDE_PAGES; i++) {
            char number[2] = {(char)('1' + i), 0};
            const float y = 58 + i * 38;
            ui_card(14, y, 372, 32, 9, COL_SURFACE);
            ui_circle(34, y + 16, 10, COL_FILL);
            ui_text_center(34, y + 9, 10.5f, FONT_BOLD, COL_WHITE, number);
            ui_text(54, y + 8, 12, FONT_BOLD, COL_TEXT, T(GUIDE_TITLE[i]));
        }
        return;
    }
    snprintf(text, sizeof(text), T(S_HELP_OF), g_row, TOPICS);
    top_title(text, T(TITLE[g_row - 1]));
    if (BODY[g_row - 1] == S_H2_BODY) {
        draw_lamps();
        return;
    }
    body_text(a, text, sizeof(text));
    const int each = lines_per_page(11), pages = page_count(a);
    g_page = g_page < pages ? g_page : pages - 1;
    ui_text_page(14, TEXT_TOP, 372, 11, FONT_REG, COL_SOFT, text, g_page * each, each);
    if (pages < 2)
        return;
    for (int i = 0; i < pages; i++)
        ui_circle(200 + (i - (pages - 1) / 2.0f) * 13, 227, i == g_page ? 4 : 3, i == g_page ? COL_ACCENT : COL_TRACK);
    ui_icon(ICON_BACK, 200 - pages * 6.5f - 14, 227, 12, g_page ? COL_TEXT : COL_FAINT);
    ui_icon(ICON_NEXT, 200 + pages * 6.5f + 14, 227, 12, g_page + 1 < pages ? COL_TEXT : COL_FAINT);
}

void help_bottom(App *a)
{
    (void)a;
    for (int i = 0; i < ROWS; i++) {
        const Rect r = row_rect(i);
        if (r.y > PAGE_H || r.y + r.h < 0)
            continue;
        card(r, 8, i == g_row);
        char number[4];
        snprintf(number, sizeof(number), "%d", i);
        ui_rrect(r.x + 6, r.y + 4, 18, 18, 5, i ? COL_BG : COL_FILL);
        if (i)
            ui_text_center(r.x + 15, r.y + 6, 9, FONT_BOLD, COL_SOFT, number);
        else
            ui_icon(ICON_PLAY, r.x + 15.5f, r.y + 13, 11, COL_WHITE);
        const char *title = T(i ? TITLE[i - 1] : S_GUIDE_OPEN);
        const float px = ui_text_size(r.w - 40, 11, 8, FONT_BOLD, title);
        ui_text(r.x + 32, r.y + r.h / 2 - px * 0.68f, px, FONT_BOLD, COL_TEXT, title);
    }
    focus_ring(row_rect(g_row), 8);
    scroll_bar(&g_scroll, VIEW, ROWS * ROW_H + 6);
}

/* ---- the first-run guide */

void guide_open(App *a, Screen after)
{
    g_after = after;
    g_guide = 0;
    app_go(a, SCR_GUIDE);
}

void guide_update(App *a, const Input *in)
{
    const bool last = g_guide == GUIDE_PAGES - 1, forward = (in->down & KEY_A) || hit(NEXT, in);
    if (((in->nav & KEY_DRIGHT) || forward) && !last)
        g_guide++;
    else if ((in->nav & KEY_DLEFT) && g_guide)
        g_guide--;
    else if (forward || (in->down & KEY_B) || hit(SKIP, in)) {
        app_go(a, g_after);
        app_first_run_done(a);
    }
}

void guide_top(App *a)
{
    char text[1280], key[48];
    const u32 mask = hotkey_mask(a->cfg.hotkey);
    snprintf(text, sizeof(text), T(S_GUIDE_OF), g_guide + 1, GUIDE_PAGES);
    top_title(text, T(GUIDE_TITLE[g_guide]));
    hotkey_label(mask, key, sizeof(key));
    snprintf(text, sizeof(text), T(GUIDE_BODY[g_guide]), key);
    float px = 12;
    while (px > 9 && ui_text_wrap_height(372, px, FONT_REG, text) > 110)
        px -= 0.5f;
    ui_text_wrap(14, 56, 372, px, FONT_REG, COL_SOFT, text);
    ui_card(14, 174, 372, 54, 12, COL_SURFACE);
    if (g_guide == 2) {
        const float x = 60 + ui_key_hint(60, 193, "A", T(S_PLAY)) + 30;
        ui_key_hint(x, 193, "Y", T(S_PH_HINT));
        return;
    }
    if (g_guide < 2)
        hotkey_draw(110 - hotkey_width(mask) / 2, 194, mask, COL_TEXT);
    else
        ui_circle(110, 201, 11, COL_LED_BLUE);
    ui_icon(ICON_NEXT, 200, 201, 16, COL_FAINT);
    if (g_guide == 3)
        ui_icon(ICON_CHECK, 290, 201, 22, COL_OK);
    else {
        ui_circle(284, 201, 11, g_guide ? COL_LED_GREEN : COL_REC);
        ui_text(302, 193, 12, FONT_BOLD, COL_SOFT, g_guide ? "×2" : "REC");
    }
}

void guide_bottom(App *a)
{
    (void)a;
    static const Icon icons[] = {ICON_RECORD, ICON_CHECK, ICON_PHONE, ICON_REPEAT};
    ui_card(10, 10, 300, 178, 14, COL_SURFACE);
    ui_circle(160, 76, 36, COL_FILL);
    ui_icon(icons[g_guide], 160, 76, 40, COL_WHITE);
    const char *title = T(GUIDE_TITLE[g_guide]);
    ui_text_center(160, 124, ui_text_size(280, 14, 10, FONT_BOLD, title), FONT_BOLD, COL_TEXT, title);
    for (int i = 0; i < GUIDE_PAGES; i++)
        ui_circle(160 + (i - 1.5f) * 15, 164, i == g_guide ? 4.5f : 3.5f, i == g_guide ? COL_ACCENT : COL_TRACK);
    button(SKIP, T(S_GUIDE_SKIP), BTN_PLAIN, false);
    button(NEXT, T(g_guide + 1 < GUIDE_PAGES ? S_GUIDE_NEXT : S_GUIDE_DONE), BTN_PRIMARY, false);
}

#ifdef UI_TOUR
void help_tour(int topic, int page)
{
    g_row = topic;
    g_page = page;
    g_scroll.pos = topic > 5 ? 100 : 0;
}
void guide_tour(int page) { g_guide = page; }
#endif
