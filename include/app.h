#ifndef APP_H
#define APP_H

#include "state_def.h"

extern Arena *arena;

int app_init(AppContext *app_context, int argc, char *argv[]);
void app_run(AppContext *app_context);
void app_quit(AppContext *app_context);

#endif  // APP_H
