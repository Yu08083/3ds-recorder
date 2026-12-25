#include "widgets.h"

#include <math.h>

static bool g_touching;
static int g_touchX, g_touchY;
static Rect g_focus;
static bool g_focusSet;

static bool inside(Rect r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

void touch_update(const Input *in)
{
    g_touching = in->touching && !in->dragging;
    g_touchX = in->x;
    g_touchY = in->y;
}

bool hit(Rect r, const Input *in) { return in->tapped && inside(r, in->x, in->y); }

bool pressed(Rect r) { return g_touching && inside(r, g_touchX, g_touchY); }

float ease(float *value, float target, float rate)
{
    *value += (target - *value) * rate;
    if (fabsf(target - *value) < 0.01f)
        *value = target;
    return *value;
}

void focus_reset(void) { g_focusSet = false; }

void focus_ring(Rect r, float radius)
{
    if (!g_focusSet || fabsf(g_focus.y - r.y) > SCREEN_H)
        g_focus = r;
    g_focusSet = true;
    ease(&g_focus.x, r.x, 0.45f);
    ease(&g_focus.y, r.y, 0.45f);
    ease(&g_focus.w, r.w, 0.45f);
    ease(&g_focus.h, r.h, 0.45f);
    ui_frame(g_focus.x - 1.5f, g_focus.y - 1.5f, g_focus.w + 3, g_focus.h + 3, radius + 1.5f, 2, COL_ACCENT);
}

void card(Rect r, float radius, bool selected)
{
    ui_card(r.x, r.y, r.w, r.h, radius, pressed(r) || selected ? COL_SURFACE2 : COL_SURFACE);
}

void button(Rect r, const char *label, ButtonStyle style, bool focused)
{
    static const u32 back[] = {COL_SURFACE2, COL_FILL, COL_DANGER, COL_SURFACE}, text[] = {COL_TEXT, COL_WHITE, COL_WHITE, COL_FAINT};
    const float px = ui_text_size(r.w - 12, 11, 8, FONT_BOLD, label);
    ui_rrect(r.x, r.y, r.w, r.h, 8, style != BTN_OFF && pressed(r) ? COL_ACCENT : back[style]);
    ui_text_center(r.x + r.w / 2, r.y + r.h / 2 - px * 0.68f, px, FONT_BOLD, text[style], label);
    if (focused)
        focus_ring(r, 8);
}

void stat_card(Rect r, const char *label, const char *value, const char *sub)
{
    ui_card(r.x, r.y, r.w, r.h, 8, COL_SURFACE);
    ui_text_fit(r.x + 8, r.y + 6, r.w - 14, ui_text_size(r.w - 14, 9.5f, 7.5f, FONT_REG, label), FONT_REG, COL_MUTED, label);
    const float px = ui_text_size(r.w - 14, 14, 9, FONT_BOLD, value);
    ui_text(r.x + 8, r.y + 18 + (14 - px) * 0.6f, px, FONT_BOLD, COL_TEXT, value);
    if (sub)
        ui_text_fit(r.x + 8, r.y + 36, r.w - 14, ui_text_size(r.w - 14, 9.5f, 7.5f, FONT_REG, sub), FONT_REG, COL_MUTED, sub);
}

void check_row(float y, int state, const char *label, const char *value)
{
    static const Icon icon[] = {ICON_CROSS, ICON_CHECK, ICON_INFO};
    static const u32 color[] = {COL_ERR, COL_OK, COL_INFO};
    ui_card(14, y, 372, 28, 8, state == 0 ? COL_ERR_BG : COL_SURFACE);
    ui_icon(icon[state], 29, y + 14, 14, color[state]);
    const float w = ui_text(44, y + 6.5f, 11, FONT_REG, COL_TEXT, label);
    const float room = 372 - 54 - w, px = ui_text_size(room, 10, 7.5f, FONT_REG, value);
    ui_text_right(378, y + 7, px, FONT_REG, state == 0 ? COL_ERR : COL_MUTED, value);
}

Rect header_back(void) { return (Rect){6, 4, 30, 26}; }

void header(const char *title, const char *note)
{
    const Rect r = header_back();
    ui_rrect(r.x, r.y, r.w, r.h, 8, pressed(r) ? COL_SURFACE2 : COL_SURFACE);
    ui_icon(ICON_BACK, r.x + r.w / 2 - 1, r.y + r.h / 2, 14, COL_TEXT);
    ui_text_fit(46, 8.5f, 264, 12.5f, FONT_BOLD, COL_TEXT, title);
    if (note)
        ui_text_right(310, 11, 9.5f, FONT_REG, COL_MUTED, note);
}

void top_title(const char *small, const char *title)
{
    ui_text(14, 11, 10, FONT_REG, COL_MUTED, small);
    ui_text(14, 25, ui_text_size(372, 17, 12, FONT_BOLD, title), FONT_BOLD, COL_TEXT, title);
}

void choice_layout(Rect row, const Choice *c, Rect *out)
{
    float x = row.x + row.w - 5;
    for (int i = c->count - 1; i >= 0; i--) {
        const float w = ui_text_width(10, FONT_BOLD, c->labels[i]) + 14;
        x -= w;
        out[i] = (Rect){x, row.y + 4, w, row.h - 8};
        x -= 2;
    }
}

void choice_draw(Rect row, const Choice *c)
{
    Rect option[3];
    choice_layout(row, c, option);
    const Rect last = option[c->count - 1];
    ui_rrect(option[0].x - 2, option[0].y - 1, last.x + last.w - option[0].x + 4, last.h + 2, 6, COL_BG);
    for (int i = 0; i < c->count; i++) {
        const Rect o = option[i];
        const bool on = i == c->selected;
        if (on || pressed(o))
            ui_rrect(o.x, o.y, o.w, o.h, 5, on ? COL_FILL : COL_SURFACE2);
        ui_text_center(o.x + o.w / 2, o.y + o.h / 2 - 6.8f, 10, FONT_BOLD, on ? COL_WHITE : COL_SOFT, c->labels[i]);
    }
}

void progress_bar(Rect r, float at, u32 color)
{
    at = fminf(1, fmaxf(0, at));
    ui_rrect(r.x, r.y, r.w, r.h, r.h / 2, COL_TRACK);
    if (at * r.w > r.h)
        ui_rrect(r.x, r.y, r.w * at, r.h, r.h / 2, color);
}

void scroll_reset(Scroll *s) { *s = (Scroll){0, -1, 0, false}; }

void scroll_update(Scroll *s, const Input *in, Rect view, float content)
{
    const float end = fmaxf(0, content - view.h);
    if (!in->touching)
        s->grabbed = false;
    else if (in->dragging && inside(view, in->firstX, in->firstY))
        s->grabbed = true;
    if (s->grabbed) {
        s->pos -= in->dragY;
        s->speed = s->speed * 0.4f - in->dragY * 0.6f;
        s->target = -1;
    } else if (s->target >= 0) {
        if (ease(&s->pos, fminf(s->target, end), 0.4f) == fminf(s->target, end))
            s->target = -1;
        s->speed = 0;
    } else if (fabsf(s->speed) > 0.2f) {
        s->pos += s->speed;
        s->speed *= 0.93f;
    }
    s->pos = fminf(end, fmaxf(0, s->pos));
}

void scroll_show(Scroll *s, Rect view, float top, float height, float content)
{
    const float at = s->target >= 0 ? s->target : s->pos, end = fmaxf(0, content - view.h);
    const float to = top - 6 < at ? top - 6 : top + height + 6 > at + view.h ? top + height + 6 - view.h : at;
    s->target = fminf(end, fmaxf(0, to));
}

void scroll_bar(const Scroll *s, Rect view, float content)
{
    if (content <= view.h)
        return;
    const float h = fmaxf(16, view.h * view.h / content), y = view.y + (view.h - h) * s->pos / (content - view.h);
    ui_rrect(view.x + view.w - 3, y, 3, h, 1.5f, COL_FAINT);
}

static const Str TAB_NAME[TAB_COUNT] = {S_GRP_RECORDING, S_TILE_GALLERY, S_TILE_SETTINGS, S_TILE_HELP};
static const Icon TAB_ICON[TAB_COUNT] = {ICON_RECORD, ICON_GRID, ICON_SLIDERS, ICON_HELP};

static Rect tab_rect(int i) { return (Rect){18 + i * 71, PAGE_H, 71, TAB_H}; }

int tab_hit(const Input *in)
{
    for (int i = 0; i < TAB_COUNT; i++)
        if (hit(tab_rect(i), in))
            return i;
    return hit((Rect){0, PAGE_H, 18, TAB_H}, in) ? TAB_COUNT : hit((Rect){302, PAGE_H, 18, TAB_H}, in) ? TAB_COUNT + 1 : -1;
}

void tabs_draw(int active)
{
    static float at = -1;
    if (at < 0)
        at = active;
    ease(&at, active, 0.35f);
    ui_rect(0, PAGE_H, BOTTOM_W, TAB_H, COL_BAR);
    ui_rect(0, PAGE_H, BOTTOM_W, 1, COL_EDGE);
    ui_rrect(18 + at * 71 + 14, PAGE_H, 43, 2.5f, 1.2f, COL_ACCENT);
    for (int i = 0; i < TAB_COUNT; i++) {
        const Rect r = tab_rect(i);
        const u32 color = i == active ? COL_ACCENT : pressed(r) ? COL_TEXT : COL_MUTED;
        ui_icon(TAB_ICON[i], r.x + r.w / 2, r.y + 12.5f, 14, color);
        const char *name = T(TAB_NAME[i]);
        const float px = ui_text_size(r.w - 2, 9.5f, 7, FONT_BOLD, name);
        ui_text_center(r.x + r.w / 2, r.y + 21, px, FONT_BOLD, i == active ? COL_TEXT : color, name);
    }
    ui_rrect(3, PAGE_H + 11, 14, 14, 4, COL_SURFACE2);
    ui_text_center(10, PAGE_H + 12.5f, 8, FONT_BOLD, COL_SOFT, "L");
    ui_rrect(303, PAGE_H + 11, 14, 14, 4, COL_SURFACE2);
    ui_text_center(310, PAGE_H + 12.5f, 8, FONT_BOLD, COL_SOFT, "R");
}
