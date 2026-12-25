#include <stdio.h>

#include "format.h"
#include "prepare.h"
#include "qrcodegen.h"
#include "screens.h"
#include "server.h"
#include "widgets.h"

#define QR_VERSION 6

static const Rect STOP = {90, 202, 140, 32};
static u8 g_qr[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_VERSION)];
static bool g_qrOk;
static u64 g_seenAt;
static int g_seen;
static char g_name[32];
static Screen g_back;

static void serve(App *a)
{
    ServerStats s;
    const ServerState state = server_start(g_name, LANGS[a->cfg.lang].code, APP_VERSION, a->new3ds);
    server_stats(&s);
    app_log("download: %s, server %d %s, prepare %d", g_name, state, s.url, prepare_state(g_name, NULL));
    u8 work[sizeof(g_qr)];
    g_qrOk = state == SRV_RUNNING && qrcodegen_encodeText(s.url, work, g_qr, qrcodegen_Ecc_MEDIUM, 1, QR_VERSION, qrcodegen_Mask_AUTO, true);
}

void phone_open(App *a, const char *name)
{
    snprintf(g_name, sizeof(g_name), "%.31s", name);
    g_back = a->screen;
    g_seen = -1;
    prepare_first(g_name);
    gal_hold(true);
    app_go(a, SCR_PHONE);
    serve(a);
}

void phone_close(App *a)
{
    prepare_hold(PREP_HOLD_SEND, false);
    server_stop();
    gal_hold(false);
    app_go(a, g_back);
}

void phone_update(App *a, const Input *in)
{
    ServerStats s;
    server_stats(&s);
    prepare_hold(PREP_HOLD_SEND, s.connections > 0 && prepare_state(g_name, NULL) == PS_READY);
    if ((in->down & KEY_A) && s.state != SRV_RUNNING) {
        server_stop();
        serve(a);
    }
    if ((in->down & KEY_B) || hit(header_back(), in) || (s.state == SRV_RUNNING && hit(STOP, in)))
        phone_close(a);
}

static void draw_code(float x, float y, float box)
{
    ui_rrect(x, y, box, box, 12, COL_WHITE);
    if (!g_qrOk)
        return;
    const int n = qrcodegen_getSize(g_qr);
    const float m = (float)(int)((box - 16) / n), qx = x + (box - m * n) / 2, qy = y + (box - m * n) / 2;
    for (int row = 0; row < n; row++)
        for (int column = 0, run = 0; column <= n; column++) {
            if (column < n && qrcodegen_getModule(g_qr, column, row)) {
                run++;
                continue;
            }
            if (run)
                ui_rect(qx + (column - run) * m, qy + row * m, run * m, m, RGBA(0, 0, 0, 0xFF));
            run = 0;
        }
}

void phone_top(App *a)
{
    (void)a;
    ServerStats s;
    server_stats(&s);
    if (s.state != SRV_RUNNING) {
        const bool wifi = s.state == SRV_NO_WIFI;
        top_title(T(S_TILE_PHONE), T(wifi ? S_PH_NO_WIFI : S_PH_FAILED));
        const float h = ui_text_wrap(14, 58, 372, 11.5f, FONT_REG, COL_SOFT, T(wifi ? S_PH_NO_WIFI_BODY : S_PH_FAILED_BODY));
        ui_text_wrap(14, 70 + h, 372, 10.5f, FONT_REG, COL_MUTED, T(S_PH_SD));
        ui_key_hint(14, 214, "A", T(S_PH_RETRY));
        return;
    }
    draw_code(14, 30, 180);
    const float x = 208, w = 180;
    ui_text_wrap(x, 30, w, 10, FONT_REG, COL_MUTED, T(S_PH_EYEBROW));
    const float y = 34 + ui_text_wrap_height(w, 10, FONT_REG, T(S_PH_EYEBROW));
    const float h = ui_text_wrap(x, y, w, 14, FONT_BOLD, COL_TEXT, T(S_PH_TITLE));
    ui_text_wrap_lines(x, y + h + 8, w, 10.5f, FONT_REG, COL_SOFT, T(S_PH_BODY), 8);
    ui_text(14, 218, 9.5f, FONT_REG, COL_FAINT, s.address);
}

static void draw_preparing(int done)
{
    char text[64];
    ui_text_right(298, 49, 10, FONT_REG, COL_MUTED, T(S_PH_PREPARING));
    progress_bar((Rect){22, 70, 276, 6}, done > 0 ? done / 1000.0f : 0, COL_ACCENT);
    snprintf(text, sizeof(text), "%d%%", done > 0 ? done / 10 : 0);
    ui_text(22, 82, 10, FONT_REG, COL_MUTED, text);
    const u64 now = osGetTime();
    if (g_seen < 0 && done >= 0) {
        g_seen = done;
        g_seenAt = now;
    } else if (g_seen >= 0 && done > g_seen + 10 && now > g_seenAt) {
        const float each = (float)(now - g_seenAt) / (float)(done - g_seen);
        snprintf(text, sizeof(text), T(S_PH_LEFT), (unsigned)((1000 - done) * each / 60000.0f) + 1);
        ui_text_right(298, 82, 10, FONT_REG, COL_MUTED, text);
    }
}

static void draw_sending(const ServerStats *s)
{
    char text[96], sent[24], size[24], rate[32], left[48];
    const bool all = s->fileDone >= s->fileSize;
    const u64 done = all ? s->fileSize : s->fileDone;
    ui_text_right(298, 49, 10, FONT_REG, all ? COL_OK : COL_MUTED, T(all ? S_PH_READY : S_PH_SENDING));
    progress_bar((Rect){22, 70, 276, 6}, (float)done / s->fileSize, all ? COL_OK : COL_ACCENT);
    format_mb(sent, sizeof(sent), done >> 20);
    format_mb(size, sizeof(size), s->fileSize >> 20);
    snprintf(text, sizeof(text), "%s / %s", sent, size);
    ui_text(22, 82, 10, FONT_REG, COL_MUTED, text);
    if (all || !s->kbPerSec)
        return;
    format_rate(rate, sizeof(rate), s->kbPerSec);
    snprintf(left, sizeof(left), T(S_PH_LEFT), (unsigned)((s->fileSize - done) / 1024 / s->kbPerSec / 60) + 1);
    snprintf(text, sizeof(text), "%s · %s", rate, left);
    ui_text_right(298, 82, ui_text_size(180, 10, 8, FONT_REG, text), FONT_REG, COL_MUTED, text);
}

void phone_bottom(App *a)
{
    (void)a;
    ServerStats s;
    server_stats(&s);
    header(T(S_TILE_PHONE), NULL);
    if (s.state != SRV_RUNNING)
        return;
    const bool live = s.connections > 0 || (u32)osGetTime() - s.lastActivityMs < 5000;
    ui_pill(312, 8, T(live ? S_PH_CONNECTED : S_PH_WAITING), live ? COL_OK : COL_SOFT, live ? COL_OK_BG : COL_SURFACE, live);
    char when[48];
    int done = -1;
    const PrepareState state = prepare_state(g_name, &done);
    const bool preparing = state == PS_NONE || state == PS_QUEUED || state == PS_WORKING;
    ui_card(10, 38, 300, 66, 10, COL_SURFACE);
    format_name(when, sizeof(when), g_name, false);
    ui_text(22, 46, 12.5f, FONT_BOLD, COL_TEXT, when);
    if (preparing)
        draw_preparing(done);
    else if (s.file[0] && s.fileSize)
        draw_sending(&s);
    else
        ui_text_wrap_lines(22, 68, 276, 10, FONT_REG, COL_MUTED, T(state == PS_FAILED ? S_PH_PREP_FAILED : S_PH_IDLE), 2);
    const char *note = T(preparing ? S_PH_PREP_BODY : S_PH_SLOW);
    const float h = ui_text_wrap_height(276, 10, FONT_REG, note) + 14;
    ui_card(10, 112, 300, h, 9, preparing ? COL_INFO_BG : COL_WARN_BG);
    ui_text_wrap(22, 119, 276, 10, FONT_REG, preparing ? COL_TEXT : COL_WARN, note);
    ui_text_wrap_lines(22, 120 + h, 276, 9.5f, FONT_REG, COL_MUTED, T(S_PH_SD), (int)((196 - 120 - h) / (9.5f * 1.3f)));
    button(STOP, T(S_PH_STOP), BTN_DANGER, false);
}
