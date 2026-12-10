#include "reminders.h"

bool reminder_time_equivalent(Reminder_time *t1, Reminder_time *t2)
{
    return t1->base == t2->base && t1->offset == t2->offset;
}
