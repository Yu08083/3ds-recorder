#ifndef YU_RECORDER_CONTROL_HANDLER_H
#define YU_RECORDER_CONTROL_HANDLER_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "shared.h"
#include "recorder_protocol.h"

typedef struct {
    bool exitRequested, watched;
    uint32_t option[YU_REC_OPT_COUNT], pending[YU_REC_OPT_COUNT], hotkey, clipHotkey;
} RecControl;

static inline bool YuRecorder_OptionValid(uint32_t option, uint32_t value)
{
    switch (option) {
    case YU_REC_OPT_FPS: return value == 30 || value == 20 || value == 15;
    case YU_REC_OPT_BOTTOM_FPS: return value == 0 || value == 15 || value == 10 || value == 5 || value == 1;
    case YU_REC_OPT_SCREENS:
    case YU_REC_OPT_LED: return value <= 2;
    case YU_REC_OPT_LOSSLESS:
    case YU_REC_OPT_AUDIO:
    case YU_REC_OPT_REPLAY: return value <= 1;
    }
    return false;
}

static inline void YuRecorder_CopyText(char *out, size_t size, const volatile char *text)
{
    size_t length = 0;
    for (; length + 1 < size && text[length]; ++length)
        out[length] = text[length];
    memset(out + length, 0, size - length);
}

static inline void YuRecorder_Info(uint32_t *cmd, volatile RecShared *shared, RecControl *control)
{
    YuRecorderInfo info = {.magic = YU_REC_MAGIC, .revision = YU_REC_INFO_REVISION, .hotkey = control->hotkey,
                           .clipHotkey = control->clipHotkey, .sdFreeMb = shared->sdFreeMb, .clips = shared->clips,
                           .replayError = (uint32_t)shared->replayError, .autoState = shared->autoState};
    memcpy(info.option, control->option, sizeof(info.option));
    YuRecorder_CopyText(info.version, sizeof(info.version), REC_MODULE_VERSION);
    YuRecorder_CopyText(info.lastFile, sizeof(info.lastFile), shared->lastFile);
    YuRecorder_CopyText(info.lastClip, sizeof(info.lastClip), shared->lastClip);
    __atomic_store_n(&control->watched, true, __ATOMIC_RELEASE);
    cmd[0] = YU_REC_INFO_REPLY;
    cmd[1] = 0;
    memcpy(cmd + 2, &info, sizeof(info));
}

static inline uint32_t YuRecorder_SetOption(uint32_t option, uint32_t value, volatile RecShared *shared, RecControl *control)
{
    if (!YuRecorder_OptionValid(option, value))
        return YU_REC_ERROR_INVALID;
    if (control->exitRequested || shared->state == REC_STATE_EXITED)
        return YU_REC_ERROR_EXITING;
    if (shared->state == REC_STATE_ERROR)
        return YU_REC_ERROR_STATE;
    if (control->option[option] == value && !__atomic_load_n(&control->pending[option], __ATOMIC_SEQ_CST))
        return 0;
    control->option[option] = value;
    __atomic_store_n(&control->pending[option], value + 1, __ATOMIC_SEQ_CST);
    return 0;
}

static inline void YuRecorder_Handle(uint32_t *cmd, volatile RecShared *shared, RecControl *control)
{
    const uint32_t header = cmd[0];
    if (header == YU_REC_STATUS_REQUEST) {
        cmd[0] = YU_REC_STATUS_REPLY;
        cmd[1] = 0;
        cmd[2] = YU_REC_MAGIC;
        cmd[3] = YU_REC_PROTOCOL_VERSION;
        cmd[4] = shared->state;
        cmd[5] = shared->recSeconds;
        cmd[6] = shared->recKb;
        cmd[7] = shared->framesTop;
        cmd[8] = shared->framesBot;
        cmd[9] = shared->dropped;
        cmd[10] = shared->files;
        cmd[11] = (uint32_t)shared->lastError;
        cmd[12] = shared->replayOn;
        return;
    }
    if (header == YU_REC_INFO_REQUEST) {
        YuRecorder_Info(cmd, shared, control);
        return;
    }
    const uint32_t action = cmd[1], value = cmd[2];
    cmd[0] = ((header >> 16) << 16) | 0x40u;
    cmd[1] = YU_REC_ERROR_INVALID;
    if (header == YU_REC_OPTION_REQUEST) {
        cmd[1] = YuRecorder_SetOption(action, value, shared, control);
        return;
    }
    if (header != YU_REC_COMMAND_REQUEST || action < YU_REC_CMD_EXIT || action > YU_REC_CMD_SAVE_CLIP)
        return;
    if (control->exitRequested || shared->state == REC_STATE_EXITED) {
        cmd[1] = YU_REC_ERROR_EXITING;
        return;
    }
    const uint32_t state = shared->state;
    const bool idle = state == REC_STATE_IDLE;
    const bool recording = state == REC_STATE_RECORDING;
    const bool replay = state == REC_STATE_REPLAY;
    if ((action == YU_REC_CMD_START && !(idle || replay)) ||
        (action == YU_REC_CMD_STOP && !recording) ||
        (action == YU_REC_CMD_SAVE_CLIP && !replay) ||
        (action == YU_REC_CMD_RELOAD && !(idle || recording || replay))) {
        cmd[1] = YU_REC_ERROR_STATE;
        return;
    }
    uint32_t expected = REC_CMD_NONE;
    if (!__atomic_compare_exchange_n(&shared->cmd, &expected, action, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {
        cmd[1] = YU_REC_ERROR_BUSY;
        return;
    }
    if (action == YU_REC_CMD_EXIT)
        control->exitRequested = true;
    cmd[1] = 0;
}

#endif
