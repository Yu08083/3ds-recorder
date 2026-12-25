#include "format.h"

#include <stdio.h>
#include <string.h>

#include "i18n.h"
#include "prepare.h"

#define MB_PER_MINUTE_30 320u

void format_mb(char *out, size_t size, u64 mb)
{
    if (mb >= 0xFFFFFFu)
        snprintf(out, size, "—");
    else if (mb >= 1024)
        snprintf(out, size, "%lu%c%lu %s", (u32)(mb / 1024), i18n_decimal(), (u32)(mb % 1024 * 10 / 1024), T(S_GB));
    else
        snprintf(out, size, "%lu %s", (u32)mb, T(S_MB));
}

void format_bytes(char *out, size_t size, u64 bytes)
{
    const u64 half = 1 << 19;
    const u32 tenths = (u32)((bytes * 10 + half) >> 20);
    if (tenths >= 100)
        format_mb(out, size, (bytes + half) >> 20);
    else
        snprintf(out, size, "%lu%c%lu %s", tenths / 10, i18n_decimal(), tenths % 10, T(S_MB));
}

void format_rate(char *out, size_t size, u32 kb)
{
    snprintf(out, size, "≈ %lu%c%lu %s", kb / 1024, i18n_decimal(), kb % 1024 * 10 / 1024, T(S_MBS));
}

void format_name(char *out, size_t size, const char *name, bool year)
{
    int y, mo, d, h, mi;
    char date[24];
    if (sscanf(name, "%4d%2d%2d_%2d%2d", &y, &mo, &d, &h, &mi) != 5 || mo < 1 || mo > 12)
        snprintf(out, size, "%s", name);
    else
        snprintf(out, size, "%s · %02d:%02d", i18n_date(y, mo, d, year, date, sizeof(date)), h, mi);
}

void format_clock(char *out, size_t size, u32 ms)
{
    const u32 t = ms / 1000;
    if (t >= 3600)
        snprintf(out, size, "%lu:%02lu:%02lu", t / 3600, t / 60 % 60, t % 60);
    else
        snprintf(out, size, "%02lu:%02lu", t / 60, t % 60);
}

void format_length(char *out, size_t size, const GalItem *it)
{
    char clock[16];
    format_clock(clock, sizeof(clock), it->durationMs);
    snprintf(out, size, "%s%s", it->ended ? "" : "≈ ", clock);
}

bool format_jobs(char *out, size_t size)
{
    int done = -1, n = prepare_clips(&done);
    const bool joins = n <= 0;
    if (joins)
        n = prepare_joins(&done);
    if (n <= 0)
        return false;
    char one[80];
    if (done >= 0)
        snprintf(one, sizeof(one), T(joins ? S_JOIN_PCT : S_CLIP_PCT), done / 10);
    else
        snprintf(one, sizeof(one), "%s", T(joins ? S_JOIN_WAIT : S_CLIP_WAIT));
    snprintf(out, size, n > 1 ? T(S_CLIP_MORE) : "%s", one, n - 1);
    return true;
}

u32 mb_per_minute(const App *a)
{
    const u32 mb = MB_PER_MINUTE_30 * (u32)a->cfg.fps / 30u;
    return a->cfg.screens == SCREENS_BOTTOM ? mb / 2 : mb;
}

u32 minutes_left(const App *a) { return a->sdFreeMb / mb_per_minute(a); }
