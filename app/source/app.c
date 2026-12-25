#include "app.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../sysmod/source/shared.h"
#include "format.h"
#include "hotkey.h"
#include "i18n.h"
#include "player.h"
#include "prepare.h"
#include "screens.h"
#include "server.h"
#include "ui.h"
#include "widgets.h"

#ifdef UI_TOUR
enum { LIVE = false };
#else
enum { LIVE = true };
#endif

typedef struct {
    RecFiles files;
    u32 sdFreeMb;
    ModuleFile moduleFile;
    bool lumaModules;
} Snapshot;

static Thread g_info, g_worker;
static LightLock g_lock;
static LightEvent g_wake;
static Snapshot g_snap;
static volatile u32 g_snapSerial;
static volatile bool g_infoQuit, g_moduleWanted, g_hold, g_workDone;
static u32 g_snapSeen;
static u16 *g_picture;
static char g_pictureName[48];
static bool g_pictureOk, g_textureOk;
static u32 g_pictureSerial, g_pictureSeen;
static C3D_Tex g_texture;
static Action g_workAction;
static Result g_workResult;
static const char *g_workStep = "";
static bool g_workOk;

/* ---- background reads of the SD card */

static void read_snapshot(Snapshot *s, bool module)
{
    recorder_files(&s->files);
    s->sdFreeMb = recorder_sd_free_mb();
    if (module)
        s->moduleFile = recorder_module_file();
    s->lumaModules = recorder_luma_modules_on();
}

static void read_picture(const char *newest, u16 *work)
{
    LightLock_Lock(&g_lock);
    const bool same = strcmp(newest, g_pictureName) == 0;
    LightLock_Unlock(&g_lock);
    if (same || !work || !g_picture)
        return;
    const bool ok = newest[0] && gal_last_thumb(newest, work);
    LightLock_Lock(&g_lock);
    snprintf(g_pictureName, sizeof(g_pictureName), "%s", newest);
    g_pictureOk = ok;
    if (ok)
        memcpy(g_picture, work, GAL_LAST_W * GAL_LAST_H * 2);
    g_pictureSerial++;
    LightLock_Unlock(&g_lock);
}

static void info_main(void *arg)
{
    (void)arg;
    u16 *work = malloc(GAL_LAST_W * GAL_LAST_H * 2);
    while (!g_infoQuit) {
        if (!g_hold) {
            const bool module = g_moduleWanted;
            g_moduleWanted = false;
            LightLock_Lock(&g_lock);
            Snapshot s = g_snap;
            LightLock_Unlock(&g_lock);
            read_snapshot(&s, module);
            LightLock_Lock(&g_lock);
            g_snap = s;
            g_snapSerial++;
            LightLock_Unlock(&g_lock);
            read_picture(s.files.newest, work);
        }
        LightEvent_WaitTimeout(&g_wake, 2000000000LL);
    }
    free(work);
}

static void take_snapshot(App *a)
{
    LightLock_Lock(&g_lock);
    g_snapSeen = g_snapSerial;
    a->files = g_snap.files;
    if (LIVE || !a->frame) {
        a->sdFreeMb = g_snap.sdFreeMb;
        a->moduleFile = g_snap.moduleFile;
        a->lumaModules = g_snap.lumaModules;
    }
    LightLock_Unlock(&g_lock);
}

void app_hold_reads(bool hold)
{
    g_hold = hold;
    if (!hold)
        LightEvent_Signal(&g_wake);
}

bool app_last_picture(const App *a, float x, float y, float scale)
{
    LightLock_Lock(&g_lock);
    const bool ok = g_textureOk && g_pictureOk && strcmp(g_pictureName, a->files.newest) == 0;
    if (ok && g_pictureSerial != g_pictureSeen) {
        memcpy(g_texture.data, g_picture, GAL_LAST_W * GAL_LAST_H * 2);
        C3D_TexFlush(&g_texture);
        g_pictureSeen = g_pictureSerial;
    }
    LightLock_Unlock(&g_lock);
    if (ok)
        ui_tex(&g_texture, GAL_LAST_DRAWN_W, GAL_LAST_DRAWN_H, x, y, scale);
    return ok;
}

/* ---- messages, screens, settings */

static u32 message_frames(const char *text) { return 60 * (4 + (u32)strlen(text) / 100); }

void app_say(App *a, const char *text)
{
    app_log("toast: %s", text);
    if (a->msgImportant && a->msg[0] && a->frame <= a->msgUntil) {
        snprintf(a->msgNext, sizeof(a->msgNext), "%s", text);
        return;
    }
    snprintf(a->msg, sizeof(a->msg), "%s", text);
    a->msgImportant = false;
    a->msgUntil = a->frame + message_frames(text);
}

void app_say_important(App *a, const char *text)
{
    app_log("toast: %s", text);
    snprintf(a->msg, sizeof(a->msg), "%s", text);
    a->msgImportant = true;
    a->msgUntil = a->frame + 60 * 10;
}

static bool first_run(const App *a) { return a->screen == SCR_GUIDE || (a->screen == SCR_LANGUAGE && !a->cfg.guideSeen); }

static void messages_update(App *a)
{
    if (a->msgImportant && first_run(a))
        a->msgUntil = a->frame + 60 * 10;
    if (a->msgNext[0] && a->frame > a->msgUntil) {
        snprintf(a->msg, sizeof(a->msg), "%s", a->msgNext);
        a->msgNext[0] = 0;
        a->msgImportant = false;
        a->msgUntil = a->frame + message_frames(a->msg);
    }
}

void app_go(App *a, Screen to)
{
    static const char *const names[SCR_COUNT] = {"record", "gallery", "settings", "help", "checks", "language", "guide", "hotkey",
                                                 "player", "download", "uninstall", "removed"};
    if (to == a->screen && a->frame)
        return;
    app_log("screen: %s", names[to]);
    if (a->screen == SCR_GALLERY)
        gallery_leave(a);
    a->slide = to < TAB_COUNT && a->screen < TAB_COUNT && a->frame ? (to > a->screen ? 1 : -1) : 0;
    a->screen = to;
    focus_reset();
    if (to == SCR_GALLERY)
        gallery_enter(a);
}

void app_set(App *a, const char *key, const char *value)
{
    app_log("setting: %s=%s", key, value);
    if (!config_set(key, value))
        app_log("setting: config.ini could not be written");
    config_load(&a->cfg);
    recorder_command(REC_CMD_RELOAD);
}

void app_language(App *a)
{
    i18n_set_lang(a->cfg.lang);
    if (!ui_set_script(LANGS[a->cfg.lang].script))
        app_log("font for %s: not loaded", LANGS[a->cfg.lang].code);
}

/* ---- the recorder */

bool app_recording(const App *a) { return a->st.running && a->st.state == REC_STATE_RECORDING; }

bool app_update_ready(const App *a)
{
    return a->st.running && a->st.readable && (!a->st.currentBuild || a->moduleFile != MODULE_SAME) &&
           (a->st.state == REC_STATE_IDLE || a->st.state == REC_STATE_REPLAY || a->st.state == REC_STATE_ERROR);
}

static void tell_system_stop(App *a)
{
    char file[48], when[48], text[512];
    bool game = false;
    if (!recorder_take_system_stop(file, sizeof(file), &game))
        return;
    format_name(when, sizeof(when), file, true);
    snprintf(text, sizeof(text), T(game ? S_MSG_GAME_STOP : S_MSG_SYSTEM_STOP), when);
    app_log("system stop: %s%s", file, game ? " (an extended-memory game closed)" : "");
    app_say_important(a, text);
}

void app_first_run_done(App *a)
{
    if (a->cfg.guideSeen)
        return;
    a->cfg.guideSeen = true;
    config_set("guide", "done");
    tell_system_stop(a);
}

static void tell_recovered(App *a)
{
    char file[32], when[48], text[512];
    if (!a->st.running || !recorder_take_recovered(file, sizeof(file)))
        return;
    format_name(when, sizeof(when), file, true);
    snprintf(text, sizeof(text), T(S_MSG_RECOVERED), when);
    app_say_important(a, text);
    LightEvent_Signal(&g_wake);
}

static void tell_replay(App *a)
{
    if (!a->clipsTold && a->cfg.guideSeen && prepare_clips(NULL) > 0) {
        char text[256];
        a->clipsTold = true;
        snprintf(text, sizeof(text), T(S_MSG_CLIPS), prepare_clips(NULL));
        app_say(a, text);
    }
    const s32 error = a->st.replayOn ? a->st.replayError : REC_REPLAY_OK;
    if (!a->replayWarned && (error == REC_REPLAY_NO_SPACE || error == REC_REPLAY_WRITE_ERROR)) {
        a->replayWarned = true;
        app_say(a, T(error == REC_REPLAY_NO_SPACE ? S_MSG_REPLAY_SPACE : S_MSG_REPLAY_WRITE));
    }
}

void app_record(App *a, bool on)
{
    a->want = on ? WANT_RECORD : WANT_SAVE;
    a->wantSent = false;
    a->wantUntil = a->frame + 60 * (on ? 10 : 20);
    if (on && !a->st.running)
        app_run(a, ACT_START);
}

static void want_update(App *a)
{
    if (a->want == WANT_NONE)
        return;
    const u32 state = a->st.running ? a->st.state : REC_STATE_EXITED;
    const bool on = a->want == WANT_RECORD, ready = state == REC_STATE_IDLE || state == REC_STATE_REPLAY;
    if (on ? state == REC_STATE_RECORDING : a->wantSent && ready) {
        char key[48], text[256];
        hotkey_label(hotkey_mask(a->cfg.hotkey), key, sizeof(key));
        snprintf(text, sizeof(text), T(on ? S_MSG_REC_ON : S_MSG_REC_SAVED), key);
        app_say(a, text);
        a->want = WANT_NONE;
        LightEvent_Signal(&g_wake);
    } else if (!a->wantSent && (on ? ready : state == REC_STATE_RECORDING)) {
        a->wantSent = recorder_command(on ? REC_CMD_START : REC_CMD_STOP);
        if (on)
            a->wantUntil = a->frame + 60 * 5;
    } else if (a->frame > a->wantUntil + (state == REC_STATE_STARTING ? 60 * 110 : 0) || state == REC_STATE_ERROR || state == REC_STATE_EXITED) {
        app_say(a, T(!a->st.readable || !a->wantSent ? S_MSG_NO_ANSWER : on ? S_MSG_REC_FAILED : S_MSG_NO_ANSWER));
        a->want = WANT_NONE;
    }
}

void app_refresh(App *a, bool files)
{
    if (LIVE) {
        recorder_poll(&a->st);
        settings_autostart_poll(a);
        tell_recovered(a);
        tell_replay(a);
        want_update(a);
    }
    if (files)
        LightEvent_Signal(&g_wake);
    if (g_snapSerial != g_snapSeen)
        take_snapshot(a);
}

/* ---- blocking work on its own thread */

static void work_main(void *arg)
{
    const App *a = arg;
    if (g_workAction == ACT_START)
        g_workResult = recorder_install_and_start(&g_workStep);
    else if (g_workAction == ACT_STOP)
        g_workOk = recorder_stop();
    else
        g_workOk = recorder_uninstall(a->deleteRecordings, a->selfPath);
    g_workDone = true;
}

void app_run(App *a, Action action)
{
    static const Str text[] = {S_COUNT, S_STATE_STARTING, S_STATE_STOPPING, S_UN_WORKING};
    a->action = action;
    a->busy = T(text[action]);
}

static void work_finished(App *a)
{
    const Action action = a->action;
    a->action = ACT_NONE;
    a->busy = NULL;
    app_log("action %d done: rc %08lX, ok %d, step '%s'", action, g_workResult, g_workOk, g_workStep);
    if (action == ACT_UNINSTALL) {
        a->removed = g_workOk;
        app_go(a, SCR_REMOVED);
        return;
    }
    if (action == ACT_START) {
        g_moduleWanted = true;
        if (R_FAILED(g_workResult)) {
            char text[256];
            snprintf(text, sizeof(text), T(S_MSG_START_FAILED), g_workStep, (u32)g_workResult);
            app_say(a, text);
            a->want = WANT_NONE;
        } else {
            if (a->want == WANT_NONE)
                app_say(a, T(S_MSG_STARTED));
            if (a->screen == SCR_CHECKS)
                app_go(a, SCR_RECORD);
        }
    } else
        app_say(a, T(g_workOk ? S_MSG_STOPPED : S_MSG_STOP_FAILED));
    if (a->want != WANT_NONE)
        a->wantUntil = a->frame + 60 * 10;
    app_refresh(a, true);
}

static void work_update(App *a)
{
    if (!g_worker) {
        if (a->action == ACT_UNINSTALL)
            app_exit(a);
        g_workAction = a->action;
        g_workDone = false;
        g_workStep = "";
        s32 priority = 0x30;
        svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
        g_worker = threadCreate(work_main, a, 16 * 1024, priority + 1, -2, false);
        app_log("action %d: worker %s", g_workAction, g_worker ? "started" : "NOT created");
        if (g_worker)
            return;
        work_main(a);
    }
    if (!g_workDone)
        return;
    if (g_worker) {
        threadJoin(g_worker, U64_MAX);
        threadFree(g_worker);
        g_worker = NULL;
    }
    work_finished(a);
}

/* ---- start and end */

void app_init(App *a, const char *selfPath)
{
    memset(a, 0, sizeof(*a));
    snprintf(a->selfPath, sizeof(a->selfPath), "%s", selfPath);
    APT_CheckNew3DS(&a->new3ds);
    config_load(&a->cfg);
    app_language(a);
    a->lumaVersion = recorder_luma_version();
    LightLock_Init(&g_lock);
    LightEvent_Init(&g_wake, RESET_ONESHOT);
    read_snapshot(&g_snap, true);
    take_snapshot(a);
    recorder_status(&a->st);
    s32 priority = 0x30;
    svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
    g_picture = malloc(GAL_LAST_W * GAL_LAST_H * 2);
    g_textureOk = C3D_TexInit(&g_texture, GAL_LAST_W, GAL_LAST_H, GPU_RGB565);
    if (g_textureOk)
        C3D_TexSetFilter(&g_texture, GPU_LINEAR, GPU_LINEAR);
    g_info = threadCreate(info_main, NULL, 16 * 1024, priority + 2, -2, false);
    prepare_start(a->new3ds, a->new3ds && a->cfg.mp4Slices, LIVE && a->cfg.convertAuto);
    const bool outdated = app_update_ready(a), start = a->lumaModules && (!a->st.running || outdated);
    if (a->cfg.guideSeen)
        tell_system_stop(a);
    app_log("app: %s, lang %s, guide %s, module %s (state %lu, file %d), Luma modules %s, SD free %lu MB, %lu recordings (%llu MB)%s",
            a->new3ds ? "New 3DS" : "Old 3DS", LANGS[a->cfg.lang].code, a->cfg.guideSeen ? "seen" : "first run",
            a->st.running ? "running" : "not running", a->st.state, a->moduleFile, a->lumaModules ? "on" : "OFF", a->sdFreeMb,
            a->files.count, a->files.bytes >> 20, outdated ? ", outdated module: restarting it" : "");
    if (start && LIVE) {
        if (!a->st.running && a->cfg.replay) {
            app_log("setting: replay=off (the recorder starts after a power-on)");
            config_set("replay", "off");
            config_load(&a->cfg);
        }
        app_run(a, ACT_START);
    }
    if (!a->cfg.guideSeen && !a->cfg.langSet) {
        a->cfg.lang = i18n_lang_from_system(app_system_language());
        i18n_set_lang(a->cfg.lang);
        language_open(a, true);
    } else if (!a->cfg.guideSeen)
        guide_open(a, a->st.running || start ? SCR_RECORD : SCR_CHECKS);
    else
        app_go(a, a->st.running || start ? SCR_RECORD : SCR_CHECKS);
}

void app_exit(App *a)
{
    if (a->screen == SCR_PHONE)
        server_stop();
    if (a->screen == SCR_PLAYER)
        player_stop();
    gallery_close();
    if (g_info) {
        g_infoQuit = true;
        LightEvent_Signal(&g_wake);
        threadJoin(g_info, U64_MAX);
        threadFree(g_info);
        g_info = NULL;
    }
    prepare_stop();
}

/* ---- every frame */

typedef struct {
    void (*update)(App *, const Input *);
    void (*top)(App *), (*bottom)(App *);
} ScreenCode;

static const ScreenCode SCREENS[SCR_COUNT] = {
    [SCR_RECORD] = {record_update, record_top, record_bottom},     [SCR_GALLERY] = {gallery_update, gallery_top, gallery_bottom},
    [SCR_SETTINGS] = {settings_update, settings_top, settings_bottom}, [SCR_HELP] = {help_update, help_top, help_bottom},
    [SCR_CHECKS] = {checks_update, checks_top, checks_bottom},     [SCR_LANGUAGE] = {language_update, language_top, language_bottom},
    [SCR_GUIDE] = {guide_update, guide_top, guide_bottom},         [SCR_HOTKEY] = {hotkey_update, hotkey_top, hotkey_bottom},
    [SCR_PLAYER] = {player_update, player_top, player_bottom},     [SCR_PHONE] = {phone_update, phone_top, phone_bottom},
    [SCR_UNINSTALL] = {uninstall_update, uninstall_top, uninstall_bottom}, [SCR_REMOVED] = {removed_update, removed_top, removed_bottom},
};

static bool tabs_update(App *a, const Input *in)
{
    if (a->screen >= TAB_COUNT)
        return false;
    int to = tab_hit(in);
    if ((in->down & KEY_L) || to == TAB_COUNT)
        to = (a->screen + TAB_COUNT - 1) % TAB_COUNT;
    else if ((in->down & KEY_R) || to == TAB_COUNT + 1)
        to = (a->screen + 1) % TAB_COUNT;
    if (to < 0 || to == (int)a->screen)
        return to >= 0;
    app_go(a, to);
    return true;
}

void app_update(App *a, const Input *in)
{
    a->frame++;
    touch_update(in);
    messages_update(a);
    ease(&a->slide, 0, 0.3f);
    if (a->action != ACT_NONE) {
        work_update(a);
        return;
    }
    if (a->frame % (a->want != WANT_NONE ? 6 : 20) == 0)
        app_refresh(a, a->frame % 120 == 0);
    if (!tabs_update(a, in))
        SCREENS[a->screen].update(a, in);
}

static void draw_message(const App *a)
{
    if (!a->msg[0] || a->frame > a->msgUntil || (a->msgImportant && first_run(a)))
        return;
    const float h = ui_text_wrap_height(330, 10, FONT_REG, a->msg) + 14, y = 232 - h;
    ui_rrect(13, y - 1, 374, h + 2, 9, COL_ACCENT);
    ui_rrect(14, y, 372, h, 8, COL_INFO_BG);
    ui_icon(ICON_INFO, 30, y + 13.5f, 14, COL_ACCENT);
    ui_text_wrap(46, y + 6, 332, 10, FONT_REG, COL_TEXT, a->msg);
}

void app_draw_top(App *a)
{
    ui_base_font(a->screen == SCR_LANGUAGE);
    SCREENS[a->screen].top(a);
    draw_message(a);
}

void app_draw_bottom(App *a)
{
    ui_base_font(a->screen == SCR_LANGUAGE);
    C2D_ViewTranslate(a->slide * 40, 0);
    SCREENS[a->screen].bottom(a);
    C2D_ViewTranslate(-a->slide * 40, 0);
    if (a->screen < TAB_COUNT)
        tabs_draw(a->screen);
    if (a->busy) {
        ui_rect(0, 0, BOTTOM_W, SCREEN_H, COL_SCRIM);
        ui_spinner(160, 98, 14, COL_ACCENT);
        ui_text_center(160, 126, 12, FONT_BOLD, COL_TEXT, a->busy);
    }
}

#ifdef UI_TOUR
static const Str TOUR_MESSAGES[] = {
    S_MSG_STARTED, S_MSG_STOP_FAILED, S_MSG_SYSTEM_STOP, S_MSG_GAME_STOP, S_MSG_RECOVERED, S_MSG_AUTO_PATCHING, S_MSG_AUTO_SD_ERROR,
    S_MSG_AUTO_FAILED, S_MSG_AUTO_LATER, S_MSG_REPLAY_ON, S_MSG_REPLAY_WRITE, S_MSG_REPLAY_SPACE, S_MSG_CLIPS, S_MSG_REC_ON, S_MSG_REC_FAILED, S_MSG_NO_ANSWER,
};
enum {
    TOUR_LANGUAGE, TOUR_GUIDE, TOUR_CHECKS = TOUR_GUIDE + 4, TOUR_RECORD = TOUR_CHECKS + 2, TOUR_GALLERY = TOUR_RECORD + 4, TOUR_SETTINGS = TOUR_GALLERY + 4,
    TOUR_HELP = TOUR_SETTINGS + 13, TOUR_HOTKEY = TOUR_HELP + 22, TOUR_LIST = TOUR_HOTKEY + 3, TOUR_UNINSTALL, TOUR_REMOVED, TOUR_PLAYER = TOUR_REMOVED + 2,
    TOUR_PHONE, TOUR_BUSY, TOUR_MESSAGE, TOUR_END = TOUR_MESSAGE + sizeof(TOUR_MESSAGES) / sizeof(*TOUR_MESSAGES)
};

static void tour_state(App *a, int step)
{
    const int kind = step - TOUR_RECORD;
    a->lumaModules = step != TOUR_CHECKS;
    a->lumaVersion = 13 << 16 | 6 << 8;
    a->want = WANT_NONE;
    a->busy = step == TOUR_BUSY ? T(S_STATE_STARTING) : NULL;
    a->cfg.replay = kind == 2;
    a->st = (RecStatus){.running = step != TOUR_CHECKS && step != TOUR_CHECKS + 1 && kind != 3, .readable = true, .currentBuild = true, .state = kind == 1 ? REC_STATE_RECORDING : REC_STATE_IDLE,
                        .recSeconds = 754, .recKb = 1834567, .framesTop = 20311, .framesBot = 19874, .dropped = 37};
    a->moduleFile = step == TOUR_CHECKS ? MODULE_MISSING : MODULE_SAME;
    a->sdFreeMb = 14731;
    a->msg[0] = a->msgNext[0] = 0;
}

int app_tour(App *a, int lang, int step, char *name, size_t cap)
{
    if (step >= TOUR_END)
        return 0;
    if (a->screen == SCR_PLAYER)
        player_close(a);
    if (a->screen == SCR_PHONE)
        phone_close(a);
    if (a->cfg.lang != (Lang)lang || !step) {
        a->cfg.lang = (Lang)lang;
        app_language(a);
    }
    a->cfg.guideSeen = step != TOUR_LANGUAGE;
    app_refresh(a, false);
    tour_state(a, step);
    int wait = 12;
    if (step == TOUR_LANGUAGE || step == TOUR_LIST) {
        language_open(a, step == TOUR_LANGUAGE);
        snprintf(name, cap, step == TOUR_LANGUAGE ? "language-first" : "language");
    } else if (step < TOUR_CHECKS) {
        guide_open(a, SCR_RECORD);
        guide_tour(step - TOUR_GUIDE);
        snprintf(name, cap, "guide-%d", step - TOUR_GUIDE + 1);
    } else if (step < TOUR_RECORD) {
        app_go(a, SCR_CHECKS);
        snprintf(name, cap, "checks-%d", step - TOUR_CHECKS + 1);
    } else if (step < TOUR_GALLERY) {
        app_go(a, SCR_RECORD);
        record_tour(step == TOUR_RECORD + 2);
        wait = step == TOUR_RECORD ? 60 : 12;
        snprintf(name, cap, "record-%d", step - TOUR_RECORD + 1);
    } else if (step < TOUR_SETTINGS) {
        app_go(a, SCR_GALLERY);
        gallery_tour(step - TOUR_GALLERY);
        wait = step == TOUR_GALLERY ? 60 : 12;
        snprintf(name, cap, "gallery-%d", step - TOUR_GALLERY + 1);
    } else if (step < TOUR_HELP) {
        app_go(a, SCR_SETTINGS);
        settings_tour(step - TOUR_SETTINGS);
        snprintf(name, cap, "settings-%02d", step - TOUR_SETTINGS + 1);
    } else if (step < TOUR_HOTKEY) {
        app_go(a, SCR_HELP);
        help_tour((step - TOUR_HELP) / 2, (step - TOUR_HELP) % 2 * 9);
        snprintf(name, cap, "help-%02d-%s", (step - TOUR_HELP) / 2, (step - TOUR_HELP) % 2 ? "last" : "first");
    } else if (step < TOUR_LIST) {
        hotkey_open(a, step == TOUR_HOTKEY + 1);
        hotkey_tour(step - TOUR_HOTKEY);
        snprintf(name, cap, "hotkey-%d", step - TOUR_HOTKEY + 1);
    } else if (step == TOUR_UNINSTALL) {
        uninstall_open(a);
        snprintf(name, cap, "uninstall");
    } else if (step < TOUR_PLAYER) {
        a->removed = step == TOUR_REMOVED;
        app_go(a, SCR_REMOVED);
        snprintf(name, cap, "removed%s", a->removed ? "" : "-partly");
    } else if (step == TOUR_PLAYER || step == TOUR_PHONE) {
        app_go(a, SCR_GALLERY);
        if (step == TOUR_PLAYER)
            player_open_name(a, a->files.newest, a->files.newestBytes);
        else
            phone_open(a, a->files.newest);
        wait = 40;
        snprintf(name, cap, step == TOUR_PLAYER ? "player" : "phone");
    } else {
        app_go(a, SCR_RECORD);
        snprintf(name, cap, step == TOUR_BUSY ? "busy" : "message-%02d", step - TOUR_MESSAGE + 1);
    }
    if (step >= TOUR_MESSAGE) {
        const Str text = TOUR_MESSAGES[step - TOUR_MESSAGE];
        if (text == S_MSG_CLIPS)
            snprintf(a->msg, sizeof(a->msg), T(text), 3);
        else
            snprintf(a->msg, sizeof(a->msg), T(text), text == S_MSG_REC_ON || text == S_MSG_REPLAY_ON ? "R + SELECT" : "2026/12/25 · 10:15");
        a->msgImportant = false;
        a->msgUntil = a->frame + 600;
    }
    return wait;
}
#endif
