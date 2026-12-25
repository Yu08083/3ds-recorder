#ifndef HOTKEY_H
#define HOTKEY_H

#include <3ds.h>
#include <stdbool.h>
#include <stddef.h>

#include "i18n.h"

#define HOTKEY_ALLOWED (KEY_L | KEY_R | KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT | KEY_A | KEY_B | KEY_X | KEY_Y | KEY_SELECT)
#define HOTKEY_RECORD "R+SELECT"
#define HOTKEY_CLIP "X+SELECT"

u32 hotkey_mask(const char *text);
void hotkey_text(u32 mask, char *out, size_t size);
void hotkey_label(u32 mask, char *out, size_t size);
int hotkey_names(u32 mask, const char *out[], int limit);
int hotkey_count(u32 mask);
Str hotkey_problem(u32 mask);
bool hotkey_overlap(u32 a, u32 b);
u32 hotkey_free_clip(u32 record);
float hotkey_width(u32 mask);
float hotkey_draw(float x, float y, u32 mask, u32 color);

#endif
