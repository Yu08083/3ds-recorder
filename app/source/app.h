#ifndef APP_H
#define APP_H

#include <3ds.h>
#include <stdbool.h>

#include "config.h"
#include "gallery.h"
#include "recorder.h"

#define REPLAY_NEED_MB 700u

typedef struct {
    u32 down, held, nav;
    bool tapped, touching, dragging, released;
    int x, y, firstX, firstY, dragY;
} Input;

typedef enum {
    SCR_RECORD, SCR_GALLERY, SCR_SETTINGS, SCR_HELP, SCR_CHECKS, SCR_LANGUAGE, SCR_GUIDE, SCR_HOTKEY, SCR_PLAYER, SCR_PHONE,
    SCR_UNINSTALL, SCR_REMOVED, SCR_COUNT
} Screen;
typedef enum { ACT_NONE, ACT_START, ACT_STOP, ACT_UNINSTALL } Action;
typedef enum { WANT_NONE, WANT_RECORD, WANT_SAVE } Want;

typedef struct {
    Screen screen;
    u32 frame;
    float slide;
    bool new3ds, quit, lumaModules;
    Config cfg;
    RecStatus st;
    RecFiles files;
    ModuleFile moduleFile;
    u32 sdFreeMb, lumaVersion;
    char msg[512], msgNext[512], selfPath[256];
    u32 msgUntil, wantUntil, autoUntil;
    bool msgImportant, autoWarned, clipsTold, replayWarned, wantSent, deleteRecordings, removed;
    Action action;
    Want want;
    const char *busy;
} App;

void app_init(App *a, const char *selfPath);
void app_update(App *a, const Input *in);
void app_draw_top(App *a);
void app_draw_bottom(App *a);
void app_exit(App *a);

void app_go(App *a, Screen to);
void app_say(App *a, const char *text);
void app_say_important(App *a, const char *text);
void app_set(App *a, const char *key, const char *value);
void app_run(App *a, Action action);
void app_refresh(App *a, bool files);
void app_record(App *a, bool on);
void app_language(App *a);
void app_first_run_done(App *a);
bool app_recording(const App *a);
bool app_update_ready(const App *a);
void app_hold_reads(bool hold);
bool app_last_picture(const App *a, float x, float y, float scale);

#ifdef UI_TOUR
int app_tour(App *a, int lang, int step, char *name, size_t cap);
#endif

#endif
