#ifndef REMINDERS_H_
#define REMINDERS_H_

#include "state_def.h"

// Return the count of the created reminders
int generate_reminders(AppContext *app_context, Reminder **reminders);

static inline bool reminder_time_equivalent(Reminder_time *t1,
                                            Reminder_time *t2)
{
    return t1->base == t2->base && t1->offset == t2->offset;
}

int reminder_update_times(Reminder *reminders, int reminder_count,
                          struct tm *times_dates);

int get_reminder_name(Reminder *reminder);

#endif  // REMINDERS_H_
