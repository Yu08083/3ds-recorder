#ifndef SCREENS_H
#define SCREENS_H

#include "app.h"

void record_update(App *a, const Input *in);
void record_top(App *a);
void record_bottom(App *a);

void gallery_enter(App *a);
void gallery_leave(App *a);
void gallery_close(void);
void gallery_update(App *a, const Input *in);
void gallery_top(App *a);
void gallery_bottom(App *a);
bool gallery_neighbour(const char *name, int step, GalItem *out);
void gallery_focus(const char *name);

void settings_update(App *a, const Input *in);
void settings_top(App *a);
void settings_bottom(App *a);
void settings_autostart_poll(App *a);

void help_update(App *a, const Input *in);
void help_top(App *a);
void help_bottom(App *a);
void guide_open(App *a, Screen after);
void guide_update(App *a, const Input *in);
void guide_top(App *a);
void guide_bottom(App *a);

void language_open(App *a, bool first);
void language_update(App *a, const Input *in);
void language_top(App *a);
void language_bottom(App *a);

void checks_update(App *a, const Input *in);
void checks_top(App *a);
void checks_bottom(App *a);

void hotkey_open(App *a, bool clip);
void hotkey_update(App *a, const Input *in);
void hotkey_top(App *a);
void hotkey_bottom(App *a);

void uninstall_open(App *a);
void uninstall_update(App *a, const Input *in);
void uninstall_top(App *a);
void uninstall_bottom(App *a);
void removed_update(App *a, const Input *in);
void removed_top(App *a);
void removed_bottom(App *a);

void player_open(App *a, const GalItem *it);
void player_open_name(App *a, const char *name, u64 bytes);
void player_close(App *a);
void player_update(App *a, const Input *in);
void player_top(App *a);
void player_bottom(App *a);

void phone_open(App *a, const char *name);
void phone_close(App *a);
void phone_update(App *a, const Input *in);
void phone_top(App *a);
void phone_bottom(App *a);

#ifdef UI_TOUR
void gallery_tour(int step);
void settings_tour(int focus);
void help_tour(int topic, int page);
void guide_tour(int page);
void record_tour(int focus);
void hotkey_tour(int state);
#endif

#endif
