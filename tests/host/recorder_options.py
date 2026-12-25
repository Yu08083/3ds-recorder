import os
import re
import shlex
import shutil
import subprocess
import tempfile
from pathlib import Path


def run():
    repo = Path(__file__).resolve().parents[2]
    code = (repo / "sysmod/source/main.c").read_text(encoding="utf8")
    parts = [re.search(r"^static (?:void|bool) " + name + r"\(void\)\n\{.*?^\}", code, re.M | re.S)[0]
             for name in ("ShareConfig", "OptionsPending", "SaveOptions")]
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        source = root / "test.c"
        source.write_text(SETUP + "\n".join(parts) + CASES, encoding="utf8")
        cc = shlex.split(os.environ["CC"]) if os.environ.get("CC") else [shutil.which("cc") or shutil.which("gcc")]
        binary = root / ("test.exe" if os.name == "nt" else "test")
        subprocess.run([*cc, "-std=gnu11", "-Werror", "-Wall", "-O2", "-I", str(repo / "tests/host/shim"), "-I", str(repo / "sysmod/source"),
                        str(source), "-o", str(binary)], check=True)
        subprocess.run([str(binary)], cwd=temp, check=True)


SETUP = r"""
#include <assert.h>
#include <stdlib.h>
#include <unistd.h>
#include "config_text.h"
#include "control_handler.h"
#define CONFIG_SD "config.ini"
#define Log(...) (logged++)
static unsigned logged;
static bool noMemory;
static RecControl g_control;
static struct { bool top, bottom, lossless, audio, replay; u32 fps, bottomFps, led, hotkey, saveKey; } g_cfg;
static void *memory(size_t size) { return noMemory ? NULL : (malloc)(size); }
#define malloc memory
"""

CASES = r"""
static void put(const char *text)
{
    FILE *f = fopen(CONFIG_SD, "wb");
    assert(f && fwrite(text, 1, strlen(text), f) == strlen(text) && !fclose(f));
}
static bool is(const char *want)
{
    static char text[CONFIG_TEXT_MAX];
    FILE *f = fopen(CONFIG_SD, "rb");
    assert(f);
    text[fread(text, 1, sizeof(text) - 1, f)] = 0;
    fclose(f);
    return strcmp(text, want) == 0;
}
static void choose(u32 option, u32 value)
{
    static volatile RecShared shared = {.state = REC_STATE_IDLE};
    assert(YuRecorder_SetOption(option, value, &shared, &g_control) == 0);
}
int main(void)
{
    g_cfg.top = g_cfg.audio = true; g_cfg.fps = 30; g_cfg.led = 2; g_cfg.hotkey = 0x104; g_cfg.saveKey = 0x404;
    ShareConfig();
    const u32 now[YU_REC_OPT_COUNT] = {30, 1, 0, 0, 1, 2, 0};
    assert(!memcmp(g_control.option, now, sizeof(now)) && g_control.hotkey == 0x104 && g_control.clipHotkey == 0x404 && !OptionsPending());
    put("; mine\nfps=30\nscreens=top\nlang=ja\nreplay_hotkey=Y+SELECT\n");
    choose(YU_REC_OPT_FPS, 15); choose(YU_REC_OPT_SCREENS, 0); choose(YU_REC_OPT_LOSSLESS, 1); choose(YU_REC_OPT_AUDIO, 0);
    choose(YU_REC_OPT_LED, 1); choose(YU_REC_OPT_BOTTOM_FPS, 5); choose(YU_REC_OPT_REPLAY, 1);
    assert(OptionsPending());
    ShareConfig();
    assert(g_control.option[YU_REC_OPT_FPS] == 15 && g_control.option[YU_REC_OPT_REPLAY] == 1);
    SaveOptions();
    assert(!OptionsPending() && !logged);
    assert(is("; mine\nfps=15\nscreens=both\nlang=ja\nreplay_hotkey=Y+SELECT\nbottom_fps=5\nquality=lossless\naudio=off\nled=solid\nreplay=on\n"));
    ShareConfig();
    assert(!memcmp(g_control.option, now, sizeof(now)));
    assert(!remove(CONFIG_SD));
    choose(YU_REC_OPT_REPLAY, 1); SaveOptions();
    assert(!OptionsPending() && !logged && access(CONFIG_SD, F_OK) == 0);
    FILE *f = fopen(CONFIG_SD, "wb");
    for (unsigned i = 0; i < CONFIG_TEXT_MAX / 4; i++)
        fputs("a=1\n", f);
    fclose(f);
    choose(YU_REC_OPT_AUDIO, 0); SaveOptions();
    assert(!OptionsPending() && logged == 1);
    noMemory = true; ShareConfig(); choose(YU_REC_OPT_AUDIO, 0); SaveOptions();
    assert(!OptionsPending() && logged == 2);
    puts("Recorder options: menu settings saved, other lines kept, failures reported once");
    return 0;
}
"""

if __name__ == "__main__":
    run()
