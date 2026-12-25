#include "recorder.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "../../sysmod/source/shared.h"
#include "../../sysmod/source/autostart.h"
#include "../../sysmod/source/launcher_order.h"
#include "../../sysmod/source/recorder_protocol.h"
#include "shared_addr.h"

Result svcControlService(u32 op, ...);
Result svcMapProcessMemoryEx(Handle dstProcess, u32 destAddress, Handle srcProcess, u32 srcAddress, u32 size, u32 flags);
Result svcUnmapProcessMemoryEx(Handle process, u32 destAddress, u32 size);

#define MAP_VA 0x0E000000u

static FS_Archive g_sd;

static LightLock g_logLock;   /* the UI, server and conversion threads all log */
static LightLock g_mapLock;   /* MAP_VA is one page: one thread maps the module's shared page at a time */
static char g_about[256];

void recorder_init(FS_Archive sd)
{
    g_sd = sd;
    LightLock_Init(&g_logLock);
    LightLock_Init(&g_mapLock);
}
FS_Archive recorder_archive(void) { return g_sd; }

static volatile bool g_logOff;   /* uninstall: app.log is gone and must not come back */

void app_log(const char *fmt, ...)
{
    LightLock_Lock(&g_logLock);
    if (g_logOff) { /* under the lock: a line being written finishes before app.log goes */
        LightLock_Unlock(&g_logLock);
        return;
    }
    FILE *f = fopen(REC_APP_LOG, "a");
    if (!f) {
        LightLock_Unlock(&g_logLock);
        return;
    }
    const time_t now = time(NULL);
    struct tm tm;
    gmtime_r(&now, &tm); /* the console clock is local time */
    fprintf(f, "[%04d-%02d-%02d %02d:%02d:%02d.%03u] ", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour,
            tm.tm_min, tm.tm_sec, (unsigned)(osGetTime() % 1000));
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
    LightLock_Unlock(&g_logLock);
}

const char *app_about(void) { return g_about; }

static AppConsole g_console;
const AppConsole *app_console(void) { return &g_console; }

void app_log_start(void)
{
    struct stat st;
    if (stat(REC_APP_LOG, &st) == 0 && st.st_size > REC_LOG_MAX) { /* the previous part is kept once */
        remove(REC_APP_LOG_OLD);
        rename(REC_APP_LOG, REC_APP_LOG_OLD);
    }
    u8 model = 0xFF, region = 0xFF, lang = 0xFF;
    if (R_SUCCEEDED(cfguInit())) {
        CFGU_GetSystemModel(&model);
        CFGU_SecureInfoGetRegion(&region);
        CFGU_GetSystemLanguage(&lang);
        cfguExit();
    }
    static const char *const langs[] = {"ja", "en", "fr", "de", "it", "es", "zh", "ko", "nl", "pt", "ru", "tw"};
    static const char *const models[] = {"Old 3DS", "Old 3DS XL", "New 3DS", "Old 2DS", "New 3DS XL", "New 2DS XL"};
    static const char *const regions[] = {"JPN", "USA", "EUR", "AUS", "CHN", "KOR", "TWN"};
    const u32 luma = recorder_luma_version(), kv = osGetKernelVersion(), fv = osGetFirmVersion();
    extern u32 __ctru_heap_size;
    snprintf(g_about, sizeof(g_about),
             "app %s%s%s (%s) | %s (model %u) | %s, system language %s | Luma %lu.%lu.%lu | kernel %lu.%lu-%lu, firm %lu.%lu-%lu | "
             "heap %lu KB, linear free %lu KB",
             APP_VERSION, APP_CHANNEL[0] ? " " : "", APP_CHANNEL, envIsHomebrew() ? "3dsx" : "cia", model < 6 ? models[model] : "unknown model",
             (unsigned)model, region < 7 ? regions[region] : "unknown region", lang < 12 ? langs[lang] : "unknown",
             (unsigned long)(luma >> 16),
             (unsigned long)(luma >> 8 & 0xFF), (unsigned long)(luma & 0xFF), (unsigned long)GET_VERSION_MAJOR(kv),
             (unsigned long)GET_VERSION_MINOR(kv), (unsigned long)GET_VERSION_REVISION(kv),
             (unsigned long)GET_VERSION_MAJOR(fv), (unsigned long)GET_VERSION_MINOR(fv),
             (unsigned long)GET_VERSION_REVISION(fv), (unsigned long)(__ctru_heap_size / 1024),
             (unsigned long)(linearSpaceFree() / 1024));
    snprintf(g_console.model, sizeof(g_console.model), "%s", model < 6 ? models[model] : "unknown");
    snprintf(g_console.region, sizeof(g_console.region), "%s", region < 7 ? regions[region] : "unknown");
    snprintf(g_console.sysLang, sizeof(g_console.sysLang), "%s", lang < 12 ? langs[lang] : "");
    g_console.sysLangId = lang < 12 ? lang : -1;
    snprintf(g_console.luma, sizeof(g_console.luma), "%lu.%lu.%lu", (unsigned long)(luma >> 16),
             (unsigned long)(luma >> 8 & 0xFF), (unsigned long)(luma & 0xFF));
    snprintf(g_console.kernel, sizeof(g_console.kernel), "%lu.%lu-%lu", (unsigned long)GET_VERSION_MAJOR(kv),
             (unsigned long)GET_VERSION_MINOR(kv), (unsigned long)GET_VERSION_REVISION(kv));
    s64 mhz = 0, l2 = 0; /* New 3DS only (Luma): did the speed-up take? */
    if (R_SUCCEEDED(svcGetSystemInfo(&mhz, 0x10001, 0)) && R_SUCCEEDED(svcGetSystemInfo(&l2, 0x10001, 2))) {
        const size_t n = strlen(g_about);
        snprintf(g_about + n, sizeof(g_about) - n, " | %lld MHz, L2 %s", (long long)mhz, l2 ? "on" : "off");
    }
    app_log("=== app start: %s", g_about);
}

/* ------------------------------------------------------------------ module process */

static Handle OpenModule(void)
{
    u32 pids[64];
    s32 n = 0;
    if (R_FAILED(svcGetProcessList(&n, pids, 64)))
        return 0;
    for (s32 i = 0; i < n && i < 64; i++) {
        Handle h = 0;
        if (R_FAILED(svcOpenProcess(&h, pids[i])))
            continue;
        char name[9] = {0};
        s64 raw = 0;
        if (R_SUCCEEDED(svcGetProcessInfo(&raw, h, 0x10000)))
            memcpy(name, &raw, 8);
        s64 title = 0;
        if (strcmp(name, REC_PROCESS_NAME) == 0 &&
            R_SUCCEEDED(svcGetProcessInfo(&title, h, 0x10001)) && (u64)title == REC_TITLE_ID)
            return h;
        svcCloseHandle(h);
    }
    return 0;
}

static bool ModuleRunning(void)
{
    Handle h = OpenModule();
    if (h)
        svcCloseHandle(h);
    return h != 0;
}

/* The module's shared page in the module: REC_SHARED_VA for the module this app carries. A module
   from another build has it elsewhere (the address moves with the code: 0x12B000 in 1.2.0), and the
   app could then neither read its state nor restart it with its own (an update stayed on the old
   module, O3DS 2026-11-16): its writable pages are searched for the page once. */
static u32 g_sharedVa = REC_SHARED_VA;

static bool ValidShared(const volatile RecShared *s)
{
    if (s->magic != REC_SHARED_MAGIC || s->version == 0 || s->version > REC_SHARED_VERSION)
        return false;
    if (s->version == REC_SHARED_VERSION && s->buildTag >> 16 != REC_BUILD_TAG >> 16)
        return false;
    return s->state <= REC_STATE_REPLAY && s->cmd <= REC_CMD_SAVE_CLIP;
}

static bool MapPage(Handle module, u32 va)
{
    if (R_FAILED(svcMapProcessMemoryEx(CUR_PROCESS_HANDLE, MAP_VA, module, va, 0x1000, 0)))
        return false;
    const volatile RecShared *s = (const volatile RecShared *)MAP_VA;
    if (ValidShared(s))
        return true;
    svcUnmapProcessMemoryEx(CUR_PROCESS_HANDLE, MAP_VA, 0x1000);
    return false;
}

static bool FindShared(Handle module)
{
    u32 va = 0x00100000u;
    for (int regions = 0; regions < 64 && va < 0x04000000u; regions++) {
        MemInfo mi;
        PageInfo pi;
        if (R_FAILED(svcQueryProcessMemory(&mi, &pi, module, va)) || mi.size == 0)
            return false;
        const u64 end = (u64)mi.base_addr + mi.size;
        const u32 next = end < 0x04000000u ? (u32)end : 0x04000000u;
        if (next <= va)
            return false;
        if ((mi.perm & MEMPERM_READWRITE) == MEMPERM_READWRITE && mi.state != MEMSTATE_FREE)
            for (u32 p = va; p < next; p += 0x1000)
                if (MapPage(module, p)) {
                    app_log("module: shared page at %08lX (this app's module has it at %08lX)", (unsigned long)p,
                            (unsigned long)REC_SHARED_VA);
                    g_sharedVa = p;
                    return true;
                }
        va = next;
    }
    return false;
}

/* Maps the module's shared page at MAP_VA; caller unmaps (UnmapShared), which also lets the next
   thread map it. Two threads at once (prepare's status every 2 s, the UI, the worker's stop): the
   loser got NULL and a command such as REC_CMD_EXIT was lost. */
static volatile RecShared *MapShared(Handle module)
{
    LightLock_Lock(&g_mapLock);
    MemInfo mi;
    PageInfo pi;
    const bool free = R_SUCCEEDED(svcQueryMemory(&mi, &pi, MAP_VA)) && mi.state == MEMSTATE_FREE;
    const bool cached = free && R_SUCCEEDED(svcQueryProcessMemory(&mi, &pi, module, g_sharedVa)) &&
                        (mi.perm & MEMPERM_READWRITE) == MEMPERM_READWRITE && mi.state != MEMSTATE_FREE &&
                        MapPage(module, g_sharedVa);
    if (!cached && (!free || !FindShared(module))) {
        LightLock_Unlock(&g_mapLock);
        return NULL;
    }
    return (volatile RecShared *)MAP_VA;
}

static void UnmapShared(void)
{
    svcUnmapProcessMemoryEx(CUR_PROCESS_HANDLE, MAP_VA, 0x1000);
    LightLock_Unlock(&g_mapLock);
}

bool recorder_take_system_stop(char *name, size_t cap, bool *game)
{
    const FS_Path p = fsMakePath(PATH_ASCII, REC_DIR_FS "/.system_stop");
    Handle f = 0;
    if (R_FAILED(FSUSER_OpenFile(&f, g_sd, p, FS_OPEN_READ, 0)))
        return false;
    char buf[64] = {0};
    u32 got = 0;
    FSFILE_Read(f, &got, 0, buf, sizeof(buf) - 1);
    FSFILE_Close(f);
    FSUSER_DeleteFile(g_sd, p);
    buf[got < sizeof(buf) ? got : sizeof(buf) - 1] = 0;
    char *nl = strchr(buf, '\n'); /* the module adds "game": an extended-memory game rebooted the console */
    *game = nl && strcmp(nl + 1, "game") == 0;
    if (nl)
        *nl = 0;
    snprintf(name, cap, "%s", buf);
    return got > 0;
}

int recorder_take_recovered(char *name, size_t cap)
{
    int n = 0;
    Handle m = OpenModule();
    if (!m)
        return 0;
    volatile RecShared *s = MapShared(m);
    if (s && s->version >= 2 && s->recovered) { /* an older module has no such field */
        n = (int)s->recovered;
        snprintf(name, cap, "%.31s", (const char *)s->recoveredFile);
        s->recovered = 0;
    }
    if (s)
        UnmapShared();
    svcCloseHandle(m);
    return n;
}

static void Status(RecStatus *out, bool beat);

void recorder_status(RecStatus *out) { Status(out, false); }
void recorder_poll(RecStatus *out) { Status(out, true); }

static void Status(RecStatus *out, bool beat)
{
    memset(out, 0, sizeof(*out));
    Handle m = OpenModule();
    if (!m)
        return;
    out->running = true;
    volatile RecShared *s = MapShared(m);
    if (s) {
        out->readable = true;
        out->currentBuild = s->version == REC_SHARED_VERSION && s->buildTag == REC_BUILD_TAG;
        out->state = s->state;
        out->recSeconds = s->recSeconds;
        out->recKb = s->recKb;
        out->framesTop = s->framesTop;
        out->framesBot = s->framesBot;
        out->dropped = s->dropped;
        out->files = s->files;
        out->lastError = s->lastError;
        snprintf(out->lastFile, sizeof(out->lastFile), "%.47s", (const char *)s->lastFile);
        if (s->version >= 3) { /* an older module has no replay buffer */
            out->replayOn = s->replayOn != 0;
            out->replayError = s->replayError;
            out->clips = s->clips;
            if (beat)
                s->appBeat = s->appBeat + 1;
        }
        if (s->version >= 4)
            out->autoState = s->autoState;
        UnmapShared();
    }
    svcCloseHandle(m);
}

static bool PortCommand(u32 action)
{
    Handle session = 0;
    if (svcConnectToPort(&session, YU_REC_PORT) != 0)
        return false;
    u32 *cmd = getThreadCommandBuffer();
    cmd[0] = YU_REC_COMMAND_REQUEST;
    cmd[1] = action;
    const Result rc = svcSendSyncRequest(session);
    const bool ok = R_SUCCEEDED(rc) && cmd[0] == YU_REC_COMMAND_REPLY && cmd[1] == 0;
    svcCloseHandle(session);
    return ok;
}

bool recorder_command(u32 cmd)
{
    Handle m = OpenModule();
    if (!m)
        return false;
    bool sent = false;
    for (int attempt = 0; attempt < 60 && !sent; attempt++) {
        if (attempt)
            svcSleepThread(5 * 1000 * 1000);
        volatile RecShared *s = MapShared(m);
        if (!s) {
            sent = PortCommand(cmd);
            break;
        }
        u32 expected = REC_CMD_NONE;
        sent = __atomic_compare_exchange_n(&s->cmd, &expected, cmd, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST) || expected == cmd;
        if (!sent && cmd == REC_CMD_EXIT && attempt == 59) {
            s->cmd = cmd;
            sent = true;
        }
        UnmapShared();
    }
    svcCloseHandle(m);
    return sent;
}

static Result WithPmApp(Result (*fn)(void *), void *arg)
{
    Result rc = pmAppInit();
    const bool stolen = R_FAILED(rc);
    if (stolen)
        rc = svcControlService(0 /* steal client session */, pmAppGetSessionHandle(), "pm:app");
    if (R_FAILED(rc))
        return rc;
    rc = fn(arg);
    if (stolen)
        svcCloseHandle(*pmAppGetSessionHandle());
    else
        pmAppExit();
    return rc;
}

static Result LaunchFn(void *arg)
{
    (void)arg;
    const FS_ProgramInfo info = {.programId = REC_TITLE_ID, .mediaType = MEDIATYPE_NAND};
    return PMAPP_LaunchTitle(&info, 0);
}

bool recorder_stop(void)
{
    if (!ModuleRunning())
        return true;
    if (!recorder_command(REC_CMD_EXIT))
        return false;
    for (int i = 0; i < 150; i++) { /* up to 15 s: a recording is saved first */
        svcSleepThread(100 * 1000 * 1000);
        if (!ModuleRunning())
            return true;
    }
    return !ModuleRunning();
}

/* ------------------------------------------------------------------ files */

static bool FileExists(const char *path)
{
    Handle f = 0;
    if (R_FAILED(FSUSER_OpenFile(&f, g_sd, fsMakePath(PATH_ASCII, path), FS_OPEN_READ, 0)))
        return false;
    FSFILE_Close(f);
    return true;
}

/* romfs copy vs SD copy of a file the app installs */
static ModuleFile CompareFile(const char *source, const char *path)
{
    FILE *a = fopen(source, "rb");
    if (!a)
        return MODULE_UNREADABLE;
    char full[160];
    snprintf(full, sizeof(full), "sdmc:%s", path);
    FILE *b = fopen(full, "rb");
    ModuleFile result = b || errno != ENOENT ? MODULE_UNREADABLE : MODULE_MISSING;
    const size_t chunk = 8192;
    u8 *bytes = b ? malloc(2 * chunk) : NULL;
    if (bytes) {
        bool any = false;
        for (;;) {
            const size_t na = fread(bytes, 1, chunk, a);
            const size_t nb = fread(bytes + chunk, 1, chunk, b);
            if (ferror(a) || ferror(b))
                break;
            if (na != nb || memcmp(bytes, bytes + chunk, na)) {
                result = MODULE_DIFFERENT;
                break;
            }
            any |= na != 0;
            if (na < chunk) {
                if (any && feof(a) && feof(b))
                    result = MODULE_SAME;
                break;
            }
        }
    }
    free(bytes);
    if (fclose(a) != 0)
        result = MODULE_UNREADABLE;
    if (b && fclose(b) != 0)
        result = MODULE_UNREADABLE;
    return result;
}

typedef struct {
    const char *source, *live, *staged, *backup;
} InstallFile;

static const InstallFile installFiles[] = {
    {"romfs:/rec3ds.cxi", REC_CXI_FS, REC_CXI_FS ".yu-new", REC_CXI_FS ".yu-old"},
    {"romfs:/rec3ds-launch.3gx", REC_LAUNCH_FS, REC_LAUNCH_FS ".yu-new", REC_LAUNCH_FS ".yu-old"}
};

static int FilePresent(const char *path)
{
    Handle f;
    Result rc = FSUSER_OpenFile(&f, g_sd, fsMakePath(PATH_ASCII, path), FS_OPEN_READ, 0);
    if (R_FAILED(rc))
        return R_SUMMARY(rc) == RS_NOTFOUND ? 0 : -1;
    return R_SUCCEEDED(FSFILE_Close(f)) ? 1 : -1;
}

static bool RemoveOwned(const char *path)
{
    Result rc = FSUSER_DeleteFile(g_sd, fsMakePath(PATH_ASCII, path));
    return R_SUCCEEDED(rc) || R_SUMMARY(rc) == RS_NOTFOUND;
}

static bool MoveOwned(const char *from, const char *to)
{
    return R_SUCCEEDED(FSUSER_RenameFile(g_sd, fsMakePath(PATH_ASCII, from), g_sd, fsMakePath(PATH_ASCII, to)));
}

static bool StageFile(const InstallFile *file)
{
    FILE *in = fopen(file->source, "rb");
    if (!in)
        return false;
    char full[160];
    snprintf(full, sizeof(full), "sdmc:%s", file->staged);
    FILE *out = fopen(full, "wb");
    static u8 buf[16384];
    bool ok = out != NULL;
    while (ok) {
        const size_t n = fread(buf, 1, sizeof(buf), in);
        ok = !ferror(in) && fwrite(buf, 1, n, out) == n;
        if (n < sizeof(buf)) {
            ok = ok && feof(in);
            break;
        }
    }
    if (fclose(in) != 0)
        ok = false;
    if (out) {
        if (fflush(out) != 0)
            ok = false;
        if (fclose(out) != 0)
            ok = false;
    }
    return ok && CompareFile(file->source, file->staged) == MODULE_SAME;
}

ModuleFile recorder_module_file(void)
{
    ModuleFile module = CompareFile(installFiles[0].source, installFiles[0].live);
    return module == MODULE_SAME ? CompareFile(installFiles[1].source, installFiles[1].live) : module;
}

static bool PrepareInstall(void)
{
    FSUSER_CreateDirectory(g_sd, fsMakePath(PATH_ASCII, "/luma"), 0);
    FSUSER_CreateDirectory(g_sd, fsMakePath(PATH_ASCII, "/luma/sysmodules"), 0);
    FSUSER_CreateDirectory(g_sd, fsMakePath(PATH_ASCII, "/3ds"), 0);
    FSUSER_CreateDirectory(g_sd, fsMakePath(PATH_ASCII, REC_DIR_FS), 0);
    bool checked = false;
    ModuleFile current = MODULE_UNREADABLE;
    for (size_t i = 0; i < sizeof(installFiles) / sizeof(*installFiles); ++i) {
        const InstallFile *file = &installFiles[i];
        const int backup = FilePresent(file->backup);
        if (backup < 0 || !RemoveOwned(file->staged))
            return false;
        if (backup) {
            if (!checked) {
                current = recorder_module_file();
                if (current == MODULE_UNREADABLE)
                    return false;
                checked = true;
            }
            if (current == MODULE_SAME) {
                if (!RemoveOwned(file->backup))
                    return false;
            } else {
                const int present = FilePresent(file->live);
                if (present < 0 || (present && !MoveOwned(file->live, file->staged)))
                    return false;
                if (!MoveOwned(file->backup, file->live)) {
                    if (present)
                        MoveOwned(file->staged, file->live);
                    return false;
                }
                if (present && !RemoveOwned(file->staged))
                    return false;
            }
        }
    }
    return true;
}

static bool InstallFiles(const char **step)
{
    enum { count = sizeof(installFiles) / sizeof(*installFiles) };
    ModuleFile before[count];
    bool saved[count] = {0}, published[count] = {0};
    *step = "SD";
    if (!PrepareInstall())
        return false;
    for (size_t i = 0; i < count; ++i) {
        const InstallFile *f = &installFiles[i];
        before[i] = CompareFile(f->source, f->live);
        if (before[i] == MODULE_UNREADABLE ||
            (before[i] != MODULE_SAME && !StageFile(f)))
            return false;
    }
    RecStatus status;
    recorder_status(&status);
    if (status.running && (!status.currentBuild || before[0] != MODULE_SAME)) {
        *step = "stop";
        if (!status.readable || (status.state != REC_STATE_IDLE && status.state != REC_STATE_REPLAY &&
                                 status.state != REC_STATE_ERROR) || !recorder_stop())
            return false;
    }
    *step = "SD";
    for (size_t i = 0; i < count; ++i) {
        if (before[i] == MODULE_SAME)
            continue;
        const InstallFile *f = &installFiles[i];
        if (before[i] == MODULE_DIFFERENT && !(saved[i] = MoveOwned(f->live, f->backup)))
            goto rollback;
        if (!(published[i] = MoveOwned(f->staged, f->live)))
            goto rollback;
    }
    for (size_t i = 0; i < count; ++i)
        if (published[i] && CompareFile(installFiles[i].source, installFiles[i].live) != MODULE_SAME)
            goto rollback;
    for (size_t i = 0; i < count; ++i)
        if (saved[i] && !RemoveOwned(installFiles[i].backup))
            return false;
    return true;

rollback:
    for (size_t i = count; i-- > 0;) {
        const InstallFile *f = &installFiles[i];
        if (published[i] && !RemoveOwned(f->live))
            continue;
        if (saved[i])
            MoveOwned(f->backup, f->live);
    }
    return false;
}

bool recorder_luma_modules_on(void)
{
    s64 cfg = 0;
    if (R_FAILED(svcGetSystemInfo(&cfg, 0x10000, 3)))
        return false;
    return (cfg >> 1) & 1; /* singleOptions: LOADEXTFIRMSANDMODULES = 1 */
}

bool recorder_luma_patching_on(void)
{
    s64 cfg = 0;
    if (R_FAILED(svcGetSystemInfo(&cfg, 0x10000, 3)))
        return false;
    return (cfg >> 2) & 1; /* singleOptions: PATCHGAMES = 2 */
}

u32 recorder_luma_version(void)
{
    s64 v = 0;
    if (R_FAILED(svcGetSystemInfo(&v, 0x10000, 0)))
        return 0;
    return (u32)v >> 8; /* major << 24 | minor << 16 | build << 8 */
}

Result recorder_install_and_start(const char **step)
{
    *step = "";
    app_log("start: checking the module file");
    if (!InstallFiles(step))
        return -2;
    if (ModuleRunning())
        return 0;
    if (!recorder_luma_modules_on()) {
        *step = "luma";
        return -3;
    }
    *step = "start";
    app_log("start: launching");
    const Result rc = WithPmApp(LaunchFn, NULL);
    app_log("start: launched, rc %08lX", (unsigned long)rc);
    return rc;
}

void recorder_files(RecFiles *out)
{
    memset(out, 0, sizeof(*out));
    Handle dir = 0;
    if (R_FAILED(FSUSER_OpenDirectory(&dir, g_sd, fsMakePath(PATH_ASCII, REC_FILES_FS))))
        return;
    static FS_DirectoryEntry e[16];
    u32 n = 0;
    while (R_SUCCEEDED(FSDIR_Read(dir, &n, 16, e)) && n > 0) {
        for (u32 i = 0; i < n; i++) {
            if ((e[i].attributes & FS_ATTRIBUTE_DIRECTORY) || strcmp(e[i].shortExt, "R3D") != 0)
                continue;
            char name[48];
            u32 k = 0;
            for (; k + 1 < sizeof(name) && e[i].name[k]; k++)
                name[k] = (char)e[i].name[k]; /* names are ASCII: yyyymmdd_hhmmss.r3d */
            name[k] = 0;
            out->count++;
            out->bytes += e[i].fileSize;
            if (strcmp(name, out->newest) > 0) {
                snprintf(out->newest, sizeof(out->newest), "%s", name);
                out->newestBytes = e[i].fileSize;
            }
        }
    }
    FSDIR_Close(dir);
}

u32 recorder_sd_free_mb(void)
{
    FS_ArchiveResource r;
    if (R_FAILED(FSUSER_GetArchiveResource(&r, SYSTEM_MEDIATYPE_SD)))
        return 0;
    return (u32)((u64)r.freeClusters * r.clusterSize / (1024 * 1024));
}

/* The module's one-time order to Rosalina (sysmod: WriteGameOrder), if one was left behind */
static void RemoveLauncherOrder(void)
{
    static const char *const order = "/luma/plugins/user_param.bin";
    FILE *f = fopen("sdmc:/luma/plugins/user_param.bin", "rb");
    if (!f)
        return;
    RecorderLauncherOrder saved;
    const bool own = fread(&saved, 1, sizeof(saved), f) == sizeof(saved) &&
                     fgetc(f) == EOF && !ferror(f) && RecorderOwnsOrder(&saved);
    fclose(f);
    if (own)
        FSUSER_DeleteFile(g_sd, fsMakePath(PATH_ASCII, order));
}

/* Launch on startup: the exheader override the module put in place (sysmod AutoInstall). Only a
   file that lists the recorder goes: the place the module wrote down, and ptm's on either console.
   Left behind it would do nothing (Luma's pm skips a module whose file is gone), but nothing of
   the recorder's stays. */
static void RemoveAutostartFile(const char *path)
{
    static u8 exh[AUTO_EXH_SIZE + 1];
    char full[96];
    snprintf(full, sizeof(full), "sdmc:%s", path);
    FILE *f = fopen(full, "rb");
    if (!f)
        return;
    const size_t n = fread(exh, 1, sizeof(exh), f);
    fclose(f);
    if (n != AUTO_EXH_SIZE || !auto_has(exh, REC_TITLE_ID))
        return;
    FSUSER_DeleteFile(g_sd, fsMakePath(PATH_ASCII, path));
    char dir[96];
    snprintf(dir, sizeof(dir), "%s", path);
    char *slash = strrchr(dir, '/');
    if (slash) {
        *slash = 0;
        FSUSER_DeleteDirectory(g_sd, fsMakePath(PATH_ASCII, dir)); /* only if empty */
    }
    app_log("uninstall: launch on startup removed (%s)", path);
}

static void RemoveAutostart(void)
{
    char path[80] = {0};
    FILE *f = fopen("sdmc:" REC_DIR_FS "/.autostart", "rb");
    if (f) {
        const size_t n = fread(path, 1, sizeof(path) - 1, f);
        fclose(f);
        path[n] = 0;
        if (strncmp(path, "/luma/titles/", 13) == 0)
            RemoveAutostartFile(path);
    }
    RemoveAutostartFile("/luma/titles/0004013000002202/exheader.bin");
    RemoveAutostartFile("/luma/titles/0004013020002202/exheader.bin");
}

bool recorder_uninstall(bool recordings, const char *selfPath)
{
    if (!recorder_stop())
        return false;
    RemoveAutostart();
    RemoveLauncherOrder();
    FSUSER_DeleteFile(g_sd, fsMakePath(PATH_ASCII, REC_CXI_FS));
    FSUSER_DeleteFile(g_sd, fsMakePath(PATH_ASCII, REC_DIR_FS "/config.ini"));
    LightLock_Lock(&g_logLock);
    g_logOff = true;
    LightLock_Unlock(&g_logLock);
    static const char *const files[] = {REC_DIR_FS "/recorder.log", REC_DIR_FS "/recorder.old.log", REC_DIR_FS "/.system_stop",
                                        REC_DIR_FS "/app.log", REC_DIR_FS "/app.old.log", REC_DIR_FS "/stats.ini",
                                        REC_LAUNCH_FS, REC_DIR_FS "/.plugin_loader_on", REC_DIR_FS "/.launcher-order.tmp",
                                        REC_LAUNCH_FS ".yu-old", REC_LAUNCH_FS ".yu-new",
                                        REC_CXI_FS ".yu-old", REC_CXI_FS ".yu-new",
                                        REC_DIR_FS "/.autostart", REC_DIR_FS "/.boot_try", REC_DIR_FS "/.autostart_failed",
                                        REC_DIR_FS "/no_launcher.txt", REC_DIR_FS "/.launcher_try",
                                        REC_FILES_FS "/.next.tmp", REC_FILES_FS "/.next.info",
                                        /* the replay buffer's 2 x 256 MB: the module removes them only when it exits
                                           cleanly (not after a power-off, nor when it was not running) */
                                        REC_FILES_FS "/.replay0.tmp", REC_FILES_FS "/.replay1.tmp"};
    for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++)
        FSUSER_DeleteFile(g_sd, fsMakePath(PATH_ASCII, files[i]));
    if (recordings)
        FSUSER_DeleteDirectoryRecursively(g_sd, fsMakePath(PATH_ASCII, REC_FILES_FS));
    else
        FSUSER_DeleteDirectory(g_sd, fsMakePath(PATH_ASCII, REC_FILES_FS)); /* only if empty */
    FSUSER_DeleteDirectory(g_sd, fsMakePath(PATH_ASCII, REC_DIR_FS));       /* only if empty */
    bool appLeft = false;
    /* The app removes itself last. romfs keeps the .3dsx (or the CIA's content) open, and an
       open file cannot be deleted. */
    romfsExit();
    if (envIsHomebrew()) {
        const char *self = strncmp(selfPath, "sdmc:", 5) == 0 ? selfPath + 5 : selfPath;
        FSUSER_DeleteFile(g_sd, fsMakePath(PATH_ASCII, self));
        appLeft = FileExists(self);
    } else {
        u64 tid = 0;
        if (R_SUCCEEDED(APT_GetProgramID(&tid)) && R_SUCCEEDED(amInit())) {
            appLeft = R_FAILED(AM_DeleteTitle(MEDIATYPE_SD, tid));
            amExit();
        } else
            appLeft = true;
    }
    const bool ok = !appLeft && !FileExists(REC_CXI_FS);
    if (!ok) /* the app stays: its log too */
        g_logOff = false;
    return ok;
}
