#ifndef YU_RECORDER_CONFIG_TEXT_H
#define YU_RECORDER_CONFIG_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define CONFIG_TEXT_MAX 8192

static const char CONFIG_DEFAULTS[] = "; 3DS Recorder settings (read when the recorder starts)\n"
                                      "; hotkey: buttons joined by +  (A B X Y L R START SELECT UP DOWN LEFT RIGHT)\n"
                                      "hotkey=R+SELECT\n"
                                      "; fps: 30, 20 or 15\n"
                                      "fps=30\n"
                                      "; screens: both, top or bottom\n"
                                      "screens=both\n"
                                      "; quality: auto or lossless\n"
                                      "quality=auto\n"
                                      "; led: pulse, solid or off\n"
                                      "led=pulse\n"
                                      "; audio: on or off\n"
                                      "audio=on\n";

static inline char *ConfigText_Trim(char *text)
{
    text += strspn(text, " \t");
    size_t length = strlen(text);
    while (length && strchr(" \t\r", text[length - 1]))
        text[--length] = 0;
    return text;
}

static inline bool ConfigText_Next(char **cursor, char **key, char **value)
{
    while (**cursor) {
        char *line = *cursor, *end = line + strcspn(line, "\n");
        *cursor = *end ? end + 1 : end;
        *end = 0;
        line += strspn(line, " \t");
        char *equals = strchr(line, '=');
        if (*line == ';' || *line == '#' || !equals)
            continue;
        *equals++ = 0;
        equals[strcspn(equals, ";#")] = 0;
        *key = ConfigText_Trim(line);
        *value = ConfigText_Trim(equals);
        return true;
    }
    return false;
}

static inline size_t ConfigText_Set(const char *in, const char *key, const char *value, char *out, size_t size)
{
    const size_t keyLength = strlen(key);
    size_t used = 0;
    bool done = false;
    for (const char *line = in; *line || !done;) {
        const size_t text = strcspn(line, "\n"), length = text + (line[text] == '\n');
        const char *name = line + strspn(line, " \t"), *after = name + keyLength;
        const bool match = !*line || (strncasecmp(name, key, keyLength) == 0 && after[strspn(after, " \t")] == '=');
        if (match && !done) {
            const int written = snprintf(out + used, size - used, "%s%s=%s\n", used && out[used - 1] != '\n' ? "\n" : "", key, value);
            if (written < 0 || (size_t)written >= size - used)
                return 0;
            used += (size_t)written;
            done = true;
        } else if (!match) {
            if (length >= size - used)
                return 0;
            memcpy(out + used, line, length);
            used += length;
        }
        line += length;
    }
    out[used] = 0;
    return used;
}

static inline bool ConfigText_Exists(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (file)
        fclose(file);
    return file != NULL;
}

static inline void ConfigText_Spare(char *out, size_t size, const char *path) { snprintf(out, size, "%s.new", path); }

static inline long ConfigText_Read(const char *path, char *out, size_t size)
{
    char spare[96];
    ConfigText_Spare(spare, sizeof(spare), path);
    FILE *file = fopen(path, "rb");
    if (!file && rename(spare, path) == 0)
        file = fopen(path, "rb");
    if (!file)
        return 0;
    const size_t length = fread(out, 1, size, file);
    const bool failed = ferror(file) || length >= size;
    fclose(file);
    out[failed ? 0 : length] = 0;
    return failed ? -1 : (long)length;
}

static inline bool ConfigText_Write(const char *path, const char *text, size_t length)
{
    char spare[96];
    ConfigText_Spare(spare, sizeof(spare), path);
    FILE *file = fopen(spare, "wb");
    if (!file)
        return false;
    const bool written = fwrite(text, 1, length, file) == length && fflush(file) == 0;
    if (fclose(file) != 0 || !written) {
        remove(spare);
        return false;
    }
    remove(path);
    if (rename(spare, path) == 0)
        return true;
    const bool kept = ConfigText_Exists(path), left = ConfigText_Exists(spare);
    if (kept && left)
        remove(spare);
    return kept && !left;
}

#endif
