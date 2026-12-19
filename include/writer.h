#ifndef JSONWRITER_H
#define JSONWRITER_H

#include "state_def.h"

// check for the temp file existence no more than one instance to run and
// work within the file this shall return the file descriptor of the temp
int check_temp_file(void);

// Write the json file into the /tmp/prayer-notify.json
int write_current(int fd, Reminder *times, int reminder_count, int current);

// delete and remove the cache from the temp file
void close_current_writer(int fd);

int build_config(const AppContext *app_context, const char *config_file);

#endif  // !JSONWRITER_H
