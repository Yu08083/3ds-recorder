#ifndef YU_RECORDER_CONTROL_H
#define YU_RECORDER_CONTROL_H

#include <stdbool.h>
#include "control_handler.h"

extern RecControl g_control;

bool Control_Start(void);
void Control_Stop(void);

#endif
