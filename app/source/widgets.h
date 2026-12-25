#ifndef WIDGETS_H
#define WIDGETS_H

#include <3ds.h>
#include <stdbool.h>

#include "app.h"
#include "ui.h"

typedef struct { float x, y, w, h; } Rect;
typedef struct { float pos, target, speed; bool grabbed; } Scroll;
typedef enum { BTN_PLAIN, BTN_PRIMARY, BTN_DANGER, BTN_OFF } ButtonStyle;
typedef struct { const char *labels[3]; int count, selected; } Choice;

#define TAB_COUNT 4
#define TAB_H 36
#define PAGE_H (SCREEN_H - TAB_H)

void touch_update(const Input *in);
bool hit(Rect r, const Input *in);
bool pressed(Rect r);
float ease(float *value, float target, float rate);

void focus_reset(void);
void focus_ring(Rect r, float radius);
void card(Rect r, float radius, bool selected);
void button(Rect r, const char *label, ButtonStyle style, bool focused);
void stat_card(Rect r, const char *label, const char *value, const char *sub);
void check_row(float y, int state, const char *label, const char *value);
void header(const char *title, const char *note);
void top_title(const char *small, const char *title);
Rect header_back(void);
void choice_layout(Rect row, const Choice *c, Rect *out);
void choice_draw(Rect row, const Choice *c);
void progress_bar(Rect r, float at, u32 color);

void scroll_reset(Scroll *s);
void scroll_update(Scroll *s, const Input *in, Rect view, float content);
void scroll_show(Scroll *s, Rect view, float top, float height, float content);
void scroll_bar(const Scroll *s, Rect view, float content);

int tab_hit(const Input *in);
void tabs_draw(int active);

#endif
