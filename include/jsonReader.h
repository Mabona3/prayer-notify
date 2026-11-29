#ifndef CONFIGREADER_H
#define CONFIGREADER_H

#include "arena.h"
#include "prayerTimes.h"

// Takes the config file and return JsonData.
int read_config(PrayerTimes *prayerTimes, ScratchArena *scratch);

#endif  // CONFIGREADER_H
