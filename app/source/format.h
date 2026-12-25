#ifndef FORMAT_H
#define FORMAT_H

#include <3ds.h>
#include <stdbool.h>
#include <stddef.h>

#include "app.h"
#include "gallery.h"

void format_mb(char *out, size_t size, u64 mb);
void format_bytes(char *out, size_t size, u64 bytes);
void format_rate(char *out, size_t size, u32 kbPerSecond);
void format_name(char *out, size_t size, const char *name, bool year);
void format_clock(char *out, size_t size, u32 ms);
void format_length(char *out, size_t size, const GalItem *it);
bool format_jobs(char *out, size_t size);
u32 mb_per_minute(const App *a);
u32 minutes_left(const App *a);

#endif
