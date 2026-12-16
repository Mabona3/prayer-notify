#ifndef CONFIGREADER_H
#define CONFIGREADER_H

#include "state_def.h"

// Takes the config file and return JsonData.
int read_config(AppContext *app_context);

#endif  // CONFIGREADER_H
