#include <assert.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../../sysmod/source/config_text.h"

static char out[CONFIG_TEXT_MAX];

static void set(const char *in, const char *key, const char *value, const char *want)
{
    const size_t n = ConfigText_Set(in, key, value, out, sizeof(out));
    if (n != strlen(want) || strcmp(out, want)) {
        printf("FAIL %s=%s: \"%s\", want \"%s\"\n", key, value, out, want);
        exit(1);
    }
}

static void lines(const char *in, const char *want)
{
    char text[512], got[512] = "", *cursor = text, *key, *value;
    snprintf(text, sizeof(text), "%s", in);
    while (ConfigText_Next(&cursor, &key, &value))
        snprintf(got + strlen(got), sizeof(got) - strlen(got), "[%s|%s]", key, value);
    if (strcmp(got, want)) {
        printf("FAIL \"%s\", want \"%s\"\n", got, want);
        exit(1);
    }
}

static void put(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    assert(f && fwrite(text, 1, strlen(text), f) == strlen(text) && !fclose(f));
}

int main(void)
{
    set("fps=30\nled=off\n", "fps", "20", "fps=20\nled=off\n");
    set("fps=30\r\nled=off\r\n", "led", "solid", "fps=30\r\nled=solid\n");
    set("a=1", "b", "2", "a=1\nb=2\n");
    set("a=1", "a", "2", "a=2\n");
    set("", "a", "1", "a=1\n");
    set("a = 1\n a=5\nab=3\n;a=9\n", "A", "7", "A=7\nab=3\n;a=9\n");
    set("hotkey=R+SELECT\nreplay_hotkey=X+SELECT\nreplay=on\n", "replay", "off", "hotkey=R+SELECT\nreplay_hotkey=X+SELECT\nreplay=off\n");
    assert(!ConfigText_Set("a=1\n", "b", "123456789", out, 12));
    assert(ConfigText_Set("a=1\n", "b", "12345", out, 13) == 12 && !strcmp(out, "a=1\nb=12345\n"));
    lines("; note\n hotkey = R + SELECT ; mine\r\n#x=1\n\nfps=20#old\nbroken\nled=\nlast=1", "[hotkey|R + SELECT][fps|20][led|][last|1]");
    lines("", "");

    char dir[] = "/tmp/config-textXXXXXX", path[64], spare[80], text[64];
    assert(mkdtemp(dir));
    snprintf(path, sizeof(path), "%s/config.ini", dir);
    ConfigText_Spare(spare, sizeof(spare), path);
    assert(ConfigText_Read(path, text, sizeof(text)) == 0);
    assert(ConfigText_Write(path, "a=1\n", 4) && ConfigText_Read(path, text, sizeof(text)) == 4 && !strcmp(text, "a=1\n") && access(spare, F_OK));
    assert(ConfigText_Write(path, "a=2\n", 4) && ConfigText_Read(path, text, sizeof(text)) == 4 && !strcmp(text, "a=2\n"));
    put(spare, "a=");
    assert(ConfigText_Read(path, text, sizeof(text)) == 4 && !strcmp(text, "a=2\n"));
    put(spare, "a=3\n");
    assert(!remove(path) && ConfigText_Read(path, text, sizeof(text)) == 4 && !strcmp(text, "a=3\n") && access(spare, F_OK));
    assert(ConfigText_Read(path, text, 4) == -1 && !text[0]);
    assert(!chmod(dir, 0500));
    if (geteuid())
        assert(!ConfigText_Write(path, "a=4\n", 4) && ConfigText_Read(path, text, sizeof(text)) == 4 && !strcmp(text, "a=3\n"));
    char inside[96];
    snprintf(inside, sizeof(inside), "%s/file", path);
    assert(!chmod(dir, 0700) && !remove(path) && !mkdir(path, 0700));
    put(inside, "x");
    assert(!ConfigText_Write(path, "a=5\n", 4) && access(spare, F_OK) && !access(inside, F_OK));
    assert(!remove(inside) && !rmdir(path) && !rmdir(dir));
    puts("config text: edit, parse, safe write and recovery passed");
    return 0;
}
