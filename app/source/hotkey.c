#include "hotkey.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "ui.h"

static const struct { u32 key; const char *name, *label; } KEYS[] = {
    {KEY_L, "L", "L"}, {KEY_R, "R", "R"}, {KEY_DUP, "UP", "↑"}, {KEY_DDOWN, "DOWN", "↓"},
    {KEY_DLEFT, "LEFT", "←"}, {KEY_DRIGHT, "RIGHT", "→"}, {KEY_A, "A", "A"}, {KEY_B, "B", "B"},
    {KEY_X, "X", "X"}, {KEY_Y, "Y", "Y"}, {KEY_SELECT, "SELECT", "SELECT"},
};
#define KEY_COUNT (int)(sizeof(KEYS) / sizeof(*KEYS))

u32 hotkey_mask(const char *text)
{
    u32 mask = 0;
    char buf[64];
    snprintf(buf, sizeof(buf), "%s", text);
    for (char *t = strtok(buf, "+ \t"); t; t = strtok(NULL, "+ \t"))
        for (int i = 0; i < KEY_COUNT; i++)
            if (strcasecmp(t, KEYS[i].name) == 0)
                mask |= KEYS[i].key;
    return mask;
}

static void join(u32 mask, char *out, size_t size, bool label)
{
    size_t used = 0;
    out[0] = 0;
    for (int i = 0; i < KEY_COUNT; i++)
        if ((mask & KEYS[i].key) && used < size)
            used += (size_t)snprintf(out + used, size - used, "%s%s", !used ? "" : label ? " + " : "+", label ? KEYS[i].label : KEYS[i].name);
}

void hotkey_text(u32 mask, char *out, size_t size) { join(mask, out, size, false); }
void hotkey_label(u32 mask, char *out, size_t size) { join(mask, out, size, true); }

int hotkey_names(u32 mask, const char *out[], int limit)
{
    int n = 0;
    for (int i = 0; i < KEY_COUNT && n < limit; i++)
        if (mask & KEYS[i].key)
            out[n++] = KEYS[i].label;
    return n;
}

int hotkey_count(u32 mask) { return __builtin_popcount(mask & HOTKEY_ALLOWED); }

Str hotkey_problem(u32 mask)
{
    if ((mask & KEY_L) && (mask & KEY_R))
        return S_HK_ERR_LR;
    if (!(mask & ~(KEY_L | KEY_DDOWN | KEY_SELECT)))
        return S_HK_ERR_ROSALINA;
    return mask & ~(KEY_A | KEY_B | KEY_X | KEY_Y) ? S_COUNT : S_HK_ERR_FACE;
}

bool hotkey_overlap(u32 a, u32 b) { return a && b && ((a & b) == a || (a & b) == b); }

u32 hotkey_free_clip(u32 record)
{
    static const char *const tries[] = {HOTKEY_CLIP, "Y+SELECT", "L+X", "R+Y"};
    for (int i = 0; i < 4; i++)
        if (!hotkey_overlap(hotkey_mask(tries[i]), record))
            return hotkey_mask(tries[i]);
    return hotkey_mask(HOTKEY_CLIP);
}

float hotkey_width(u32 mask)
{
    const char *names[4];
    const int n = hotkey_names(mask, names, 4);
    float w = 0;
    for (int i = 0; i < n; i++)
        w += ui_text_width(9, FONT_BOLD, names[i]) + 10 + (i ? ui_text_width(10, FONT_BOLD, "+") + 6 : 0);
    return w;
}

float hotkey_draw(float x, float y, u32 mask, u32 color)
{
    const char *names[4];
    const int n = hotkey_names(mask, names, 4);
    const float start = x;
    for (int i = 0; i < n; i++) {
        if (i)
            x += ui_text(x + 3, y + 0.5f, 10, FONT_BOLD, color, "+") + 6;
        x += ui_key_chip(x, y, names[i]);
    }
    return x - start;
}
