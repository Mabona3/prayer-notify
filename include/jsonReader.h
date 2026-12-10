#ifndef CONFIGREADER_H
#define CONFIGREADER_H

#include "state_def.h"

// Takes the config file and return JsonData.
int read_config(AppContext *app_context);

// Return the count of the created reminders
int generate_reminders(AppContext *app_context, Reminder **reminders);

#endif  // CONFIGREADER_H
