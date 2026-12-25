#include "config.h"

#include <stdlib.h>
#include <sys/stat.h>

#include "../../sysmod/source/config_text.h"

void config_load(Config *c)
{
    c->fps = 30;
    c->screens = SCREENS_BOTH;
    c->lossless = false;
    c->audio = true;
    c->led = 2;
    snprintf(c->hotkey, sizeof(c->hotkey), "R+SELECT");
    c->lang = LANG_EN;
    c->bottomFps = 0;
    c->convertAuto = true;
    c->guideSeen = false;
    c->langSet = false;
    c->replay = false;
    c->autostart = false;
    c->lidWork = true;
    c->mp4Slices = true;
    snprintf(c->replayHotkey, sizeof(c->replayHotkey), "X+SELECT");   /* the module's default too */
    static char text[CONFIG_TEXT_MAX];
    char *cursor = text, *line, *v;
    if (ConfigText_Read(CONFIG_PATH, text, sizeof(text)) <= 0)
        return;
    while (ConfigText_Next(&cursor, &line, &v)) {
        if (strcasecmp(line, "fps") == 0) {
            int fps = atoi(v);
            if (fps == 30 || fps == 20 || fps == 15)
                c->fps = fps;
        } else if (strcasecmp(line, "screens") == 0)
            c->screens = strcasecmp(v, "top") == 0      ? SCREENS_TOP
                         : strcasecmp(v, "bottom") == 0 ? SCREENS_BOTTOM
                                                        : SCREENS_BOTH;
        else if (strcasecmp(line, "bottom_fps") == 0) {
            const int b = atoi(v);
            c->bottomFps = b == 15 || b == 10 || b == 5 || b == 1 ? b : 0;
        } else if (strcasecmp(line, "convert") == 0)
            c->convertAuto = strcasecmp(v, "manual") != 0;
        else if (strcasecmp(line, "quality") == 0)
            c->lossless = strcasecmp(v, "lossless") == 0;
        else if (strcasecmp(line, "audio") == 0)
            c->audio = strcasecmp(v, "off") != 0;
        else if (strcasecmp(line, "led") == 0)
            c->led = strcasecmp(v, "off") == 0 ? 0 : strcasecmp(v, "solid") == 0 ? 1 : 2;
        else if (strcasecmp(line, "hotkey") == 0 && *v)
            snprintf(c->hotkey, sizeof(c->hotkey), "%s", v);
        else if (strcasecmp(line, "lang") == 0) {
            c->lang = i18n_lang_from_code(v);
            c->langSet = true;
        }
        else if (strcasecmp(line, "replay") == 0)
            c->replay = strcasecmp(v, "on") == 0;
        else if (strcasecmp(line, "autostart") == 0)
            c->autostart = strcasecmp(v, "on") == 0;
        else if (strcasecmp(line, "lid_work") == 0)
            c->lidWork = strcasecmp(v, "off") != 0;
        else if (strcasecmp(line, "mp4_threads") == 0)
            c->mp4Slices = strcmp(v, "1") != 0;
        else if (strcasecmp(line, "replay_hotkey") == 0 && *v)
            snprintf(c->replayHotkey, sizeof(c->replayHotkey), "%s", v);
        else if (strcasecmp(line, "guide") == 0)
            c->guideSeen = strcasecmp(v, "done") == 0;
    }
}

bool config_set(const char *key, const char *value)
{
    static char in[CONFIG_TEXT_MAX], out[CONFIG_TEXT_MAX];
    const long length = ConfigText_Read(CONFIG_PATH, in, sizeof(in));
    if (length < 0)
        return false;
    if (!length) {
        mkdir("sdmc:/3ds", 0777);
        mkdir("sdmc:/3ds/recorder", 0777);
    }
    const size_t size = ConfigText_Set(length ? in : CONFIG_DEFAULTS, key, value, out, sizeof(out));
    return size && ConfigText_Write(CONFIG_PATH, out, size);
}
