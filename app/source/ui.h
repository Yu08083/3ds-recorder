/* Drawing for the app's screens, in screen pixels. Primitives taken from 3ds-ua-hub. */
#ifndef UI_H
#define UI_H

#include <3ds.h>
#include <citro2d.h>
#include <stdbool.h>

#include "i18n.h"

#define TOP_W 400
#define BOTTOM_W 320
#define SCREEN_H 240

/* Packed like C2D_Color32(), but usable in constant initialisers. */
#define RGBA(r, g, b, a) ((u32)(r) | (u32)(g) << 8 | (u32)(b) << 16 | (u32)(a) << 24)
#define COL_BG          RGBA(0x13, 0x11, 0x1A, 0xFF)
#define COL_BAR         RGBA(0x1B, 0x18, 0x26, 0xFF)
#define COL_SURFACE     RGBA(0x25, 0x21, 0x33, 0xFF)
#define COL_SURFACE2    RGBA(0x35, 0x2F, 0x49, 0xFF)
#define COL_EDGE        RGBA(0x33, 0x2D, 0x47, 0xFF)
#define COL_TRACK       RGBA(0x3F, 0x38, 0x56, 0xFF)
#define COL_TEXT        RGBA(0xEE, 0xEC, 0xF4, 0xFF)
#define COL_SOFT        RGBA(0xCB, 0xC6, 0xDA, 0xFF)
#define COL_MUTED       RGBA(0xA6, 0x9F, 0xBC, 0xFF)
#define COL_FAINT       RGBA(0x69, 0x61, 0x82, 0xFF)
#define COL_ACCENT      RGBA(0xB0, 0x94, 0xFF, 0xFF)
#define COL_FILL        RGBA(0x78, 0x55, 0xDC, 0xFF)
#define COL_REC         RGBA(0xFF, 0x4D, 0x5A, 0xFF)
#define COL_DANGER      RGBA(0xC4, 0x2E, 0x3C, 0xFF)
#define COL_ERR         RGBA(0xFF, 0x8E, 0x98, 0xFF)
#define COL_ERR_BG      RGBA(0x3D, 0x1D, 0x2A, 0xFF)
#define COL_WARN        RGBA(0xFF, 0xB8, 0x66, 0xFF)
#define COL_WARN_BG     RGBA(0x3B, 0x2B, 0x1C, 0xFF)
#define COL_INFO        RGBA(0x9F, 0xBE, 0xFF, 0xFF)
#define COL_INFO_BG     RGBA(0x25, 0x29, 0x45, 0xFF)
#define COL_OK          RGBA(0x67, 0xDC, 0xA0, 0xFF)
#define COL_OK_BG       RGBA(0x1D, 0x38, 0x30, 0xFF)
#define COL_LED_BLUE    RGBA(0x4D, 0x9F, 0xFF, 0xFF)
#define COL_LED_BLUE_FAINT RGBA(0x2B, 0x52, 0x86, 0xFF)
#define COL_LED_GREEN   RGBA(0x2F, 0xBF, 0x71, 0xFF)
#define COL_WHITE       RGBA(0xFF, 0xFF, 0xFF, 0xFF)
#define COL_SCRIM       RGBA(0x0B, 0x0A, 0x10, 0xE0)
#define COL_US_RED      RGBA(0xB2, 0x22, 0x34, 0xFF)
#define COL_US_BLUE     RGBA(0x3C, 0x3B, 0x6E, 0xFF)

typedef enum { FONT_REG, FONT_BOLD } FontWeight;

typedef enum {
    ICON_CHECK, ICON_CROSS, ICON_INFO, ICON_WARN, ICON_GRID, ICON_SLIDERS, ICON_PHONE,
    ICON_BACK, ICON_NEXT, ICON_PLAY, ICON_TRASH, ICON_PAUSE, ICON_RW, ICON_FF, ICON_SOUND, ICON_MUTE,
    ICON_RECORD, ICON_HELP, ICON_PREV_FILE, ICON_NEXT_FILE, ICON_REPEAT,
} Icon;

bool ui_init(void);
void ui_exit(void);
void ui_frame_begin(void); /* clears the per-frame text buffer */
/* The font for a language's script: Japanese and Chinese load their own (a few MB), the others
   use the base font. false when it could not be loaded (the text then shows what the base has). */
bool ui_set_script(Script s);
/* true: all text in the base font, which has every language's name and first-run language screen
   (the language list, where the hovered language previews without loading its font) */
void ui_base_font(bool on);

/* Text. `px` is the em size in screen pixels. Returns the drawn width. */
float ui_text(float x, float y, float px, FontWeight weight, u32 color, const char *str);
float ui_text_center(float cx, float y, float px, FontWeight weight, u32 color, const char *str);
float ui_text_right(float rx, float y, float px, FontWeight weight, u32 color, const char *str);
/* Word-wrapped to `width`; returns the height used. */
/* One line cut with "…" to `width` when it is wider. */
float ui_text_fit(float x, float y, float width, float px, FontWeight weight, u32 color, const char *str);
float ui_text_wrap(float x, float y, float width, float px, FontWeight weight, u32 color, const char *str);
/* At most `max_lines` lines, the last cut with "…" when the text goes on. */
float ui_text_wrap_lines(float x, float y, float width, float px, FontWeight weight, u32 color, const char *str,
                         int max_lines);
float ui_text_wrap_height(float width, float px, FontWeight weight, const char *str);
int ui_text_lines(float width, float px, FontWeight weight, const char *str);
void ui_text_page(float x, float y, float width, float px, FontWeight weight, u32 color, const char *str, int first, int count);
float ui_text_size(float width, float px, float least, FontWeight weight, const char *str);
float ui_text_width(float px, FontWeight weight, const char *str);

/* Shapes. */
void ui_rect(float x, float y, float w, float h, u32 color);
void ui_rrect(float x, float y, float w, float h, float r, u32 color);
void ui_card(float x, float y, float w, float h, float r, u32 color);
void ui_circle(float cx, float cy, float r, u32 color);
/* An outline `t` px thick along a rounded rectangle, nothing inside: the D-pad focus. */
void ui_frame(float x, float y, float w, float h, float r, float t, u32 color);
void ui_icon(Icon icon, float cx, float cy, float size, u32 color);
void ui_spinner(float cx, float cy, float r, u32 color);
/* The top-left w x h pixels of a texture (rows from the top, as gallery.c fills them), scaled. */
void ui_tex(C3D_Tex *tex, float w, float h, float x, float y, float scale);
/* A recorded screen as the LCD stores it (240 rows per column, `cols` columns, in a 256 x 512
   texture), turned upright and centred on (cx, cy). */
void ui_tex_screen(C3D_Tex *tex, float cols, float cx, float cy);

/* A round key cap with a letter (A, B, Y) or a pill (START), then the label. */
float ui_key_hint(float x, float y, const char *key, const char *label);
float ui_key_hint_width(const char *key, const char *label);
/* A key chip (R, ↓, SELECT) for the hotkey; returns its width. */
float ui_key_chip(float x, float y, const char *key);
/* A language's flag (i18n.h Lang), 21 x 13. */
void ui_flag(float x, float y, int lang);
void ui_flag_sized(float x, float y, float w, int lang); /* w wide, 21:13 */
/* Toggle 32 x 18 at (x, y); at: the knob's place, 0 off to 1 on. */
void ui_toggle(float x, float y, float at, bool enabled);
/* Status pill, right edge at x, 19 high. */
void ui_pill(float x, float y, const char *label, u32 fg, u32 bg, bool dot_filled);

#endif
