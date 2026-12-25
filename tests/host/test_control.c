#include <assert.h>
#include <stdio.h>
#include "../../sysmod/source/control_handler.h"

static uint32_t cmd[64];
static RecShared shared;
static RecControl control;

static uint32_t call(uint32_t header, uint32_t a, uint32_t b)
{
    cmd[0] = header;
    cmd[1] = a;
    cmd[2] = b;
    YuRecorder_Handle(cmd, &shared, &control);
    return cmd[1];
}

static void reset(uint32_t state)
{
    memset(&shared, 0, sizeof(shared));
    memset(&control, 0, sizeof(control));
    shared.state = state;
    control.option[YU_REC_OPT_FPS] = 30;
}

int main(void)
{
    reset(REC_STATE_RECORDING);
    shared.recSeconds = 12;
    shared.lastError = -5;
    assert(call(YU_REC_STATUS_REQUEST, 0, 0) == 0 && cmd[0] == YU_REC_STATUS_REPLY && cmd[2] == YU_REC_MAGIC);
    assert(cmd[3] == YU_REC_PROTOCOL_VERSION && cmd[4] == YU_REC_RECORDING && cmd[5] == 12 && cmd[11] == (uint32_t)-5);

    shared.sdFreeMb = 1234;
    shared.replayError = REC_REPLAY_NO_SPACE;
    snprintf((char *)shared.lastFile, sizeof(shared.lastFile), "20261225_101500.r3d");
    control.hotkey = 0x104;
    memset(cmd, 0xEE, sizeof(cmd));
    assert(call(YU_REC_INFO_REQUEST, 0, 0) == 0 && cmd[0] == YU_REC_INFO_REPLY && cmd[0] == 0x00030880u && cmd[35] == 0xEEEEEEEEu);
    YuRecorderInfo info;
    memcpy(&info, cmd + 2, sizeof(info));
    assert(info.magic == YU_REC_MAGIC && info.revision == YU_REC_INFO_REVISION && info.option[YU_REC_OPT_FPS] == 30);
    assert(info.sdFreeMb == 1234 && info.hotkey == 0x104 && info.replayError == REC_REPLAY_NO_SPACE && control.watched);
    assert(!strcmp(info.lastFile, "20261225_101500.r3d") && !strcmp(info.version, REC_MODULE_VERSION) && !info.lastClip[0]);
    memset((char *)shared.lastFile, 'x', sizeof(shared.lastFile));
    call(YU_REC_INFO_REQUEST, 0, 0);
    memcpy(&info, cmd + 2, sizeof(info));
    assert(strlen(info.lastFile) == sizeof(info.lastFile) - 1);

    static const struct { uint32_t option, good[5], n, bad[3]; } cases[] = {
        {YU_REC_OPT_FPS, {15, 20, 30}, 3, {0, 31, 60}}, {YU_REC_OPT_SCREENS, {0, 1, 2}, 3, {3, 9, 0xFFFFFFFF}},
        {YU_REC_OPT_BOTTOM_FPS, {0, 1, 5, 10, 15}, 5, {2, 30, 20}}, {YU_REC_OPT_LOSSLESS, {0, 1}, 2, {2, 3, 4}},
        {YU_REC_OPT_AUDIO, {0, 1}, 2, {2, 3, 4}}, {YU_REC_OPT_LED, {0, 1, 2}, 3, {3, 4, 5}}, {YU_REC_OPT_REPLAY, {0, 1}, 2, {2, 3, 4}},
    };
    assert(sizeof(cases) / sizeof(*cases) == YU_REC_OPT_COUNT);
    for (size_t i = 0; i < YU_REC_OPT_COUNT; i++) {
        reset(REC_STATE_IDLE);
        control.option[cases[i].option] = 77;
        for (size_t k = 0; k < cases[i].n; k++) {
            assert(call(YU_REC_OPTION_REQUEST, cases[i].option, cases[i].good[k]) == 0 && cmd[0] == YU_REC_OPTION_REPLY);
            assert(control.option[cases[i].option] == cases[i].good[k] && control.pending[cases[i].option] == cases[i].good[k] + 1);
        }
        const uint32_t kept = control.option[cases[i].option];
        for (size_t k = 0; k < 3; k++)
            assert(call(YU_REC_OPTION_REQUEST, cases[i].option, cases[i].bad[k]) == YU_REC_ERROR_INVALID && control.option[cases[i].option] == kept);
    }
    assert(call(YU_REC_OPTION_REQUEST, YU_REC_OPT_COUNT, 0) == YU_REC_ERROR_INVALID);
    reset(REC_STATE_IDLE);
    assert(!call(YU_REC_OPTION_REQUEST, YU_REC_OPT_FPS, 30) && !control.pending[YU_REC_OPT_FPS]);
    assert(!call(YU_REC_OPTION_REQUEST, YU_REC_OPT_FPS, 20) && !call(YU_REC_OPTION_REQUEST, YU_REC_OPT_FPS, 30) && control.pending[YU_REC_OPT_FPS] == 31);
    reset(REC_STATE_ERROR);
    assert(call(YU_REC_OPTION_REQUEST, YU_REC_OPT_AUDIO, 1) == YU_REC_ERROR_STATE);
    reset(REC_STATE_EXITED);
    assert(call(YU_REC_OPTION_REQUEST, YU_REC_OPT_AUDIO, 1) == YU_REC_ERROR_EXITING);

    static const uint8_t allowed[7][6] = {
        [REC_STATE_STARTING] = {0, 1, 0, 0, 0, 0}, [REC_STATE_IDLE] = {0, 1, 1, 0, 1, 0}, [REC_STATE_RECORDING] = {0, 1, 0, 1, 1, 0},
        [REC_STATE_SAVING] = {0, 1, 0, 0, 0, 0}, [REC_STATE_ERROR] = {0, 1, 0, 0, 0, 0}, [REC_STATE_EXITED] = {0}, [REC_STATE_REPLAY] = {0, 1, 1, 0, 1, 1},
    };
    for (uint32_t state = 0; state < 7; state++)
        for (uint32_t action = 0; action < 6; action++) {
            reset(state);
            const uint32_t rc = call(YU_REC_COMMAND_REQUEST, action, 0);
            assert(cmd[0] == YU_REC_COMMAND_REPLY && (rc == 0) == allowed[state][action] && shared.cmd == (rc ? 0 : action));
            assert(control.exitRequested == (rc == 0 && action == REC_CMD_EXIT));
        }
    reset(REC_STATE_IDLE);
    shared.cmd = REC_CMD_RELOAD;
    assert(call(YU_REC_COMMAND_REQUEST, REC_CMD_START, 0) == YU_REC_ERROR_BUSY && shared.cmd == REC_CMD_RELOAD);
    shared.cmd = REC_CMD_NONE;
    assert(!call(YU_REC_COMMAND_REQUEST, REC_CMD_EXIT, 0));
    shared.cmd = REC_CMD_NONE;
    assert(call(YU_REC_COMMAND_REQUEST, REC_CMD_START, 0) == YU_REC_ERROR_EXITING);
    for (uint32_t header = 5; header < 9; header++)
        assert(call(header << 16, 0, 0) == YU_REC_ERROR_INVALID && cmd[0] == (header << 16 | 0x40));
    assert(call(YU_REC_OPTION_REQUEST | 0x40, 0, 0) == YU_REC_ERROR_INVALID);
    puts("control port: status, info, options and commands passed");
    return 0;
}
