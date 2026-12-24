#include "reminders.h"

#include <assert.h>
#include <stdlib.h>
#include <time.h>

#include "arena.h"
#include "logger.h"
#include "prayerTimes.h"
#include "timeHandle.h"

extern Arena *arena;

static int create_reminder(Reminder **reminder, Reminder *new,
                           int *reminder_count, ScratchArena *scratch_arena);

static void sort_reminders(Reminder *reminder, int reminder_count);
int reminder_time_compare(const Reminder *r1, const Reminder *r2);

int generate_reminders(AppContext *app_context, Reminder **reminders)
{
    int reminder_count = TIMEID_TimesCount;
    *reminders = arena_push_aligned(&app_context->sched.reminder_arena,
                                    reminder_count * sizeof(Reminder));

    // generate the default reminders which is the five prayers, sunrise and
    // sunset with default none to the sunset and sunrise
    for (TimeID id = TIMEID_Fajr; id < TIMEID_TimesCount; ++id) {
        (*reminders)[id] =
            (Reminder){.name = (char *)TimeName[id],
                       .state = (id != TIMEID_Sunset && id != TIMEID_Sunrise)
                                    ? REMINDER_ALL
                                    : REMINDER_NONE,
                       .time = {
                           .base = id,
                           .offset = 0,
                       }};
    }

    for (int i = 0; i < app_context->sched.reminder_count; ++i) {
        int repeated = -1;
        for (int j = 0; j < reminder_count; ++j) {
            if (reminder_time_equivalent(
                    &(*reminders)[j].time,
                    &app_context->sched.reminder[i].time)) {
                (*reminders)[j] = app_context->sched.reminder[i];
                repeated = j;
                break;
            }
        }
        if (repeated != -1) {
            (*reminders)[repeated] = (*reminders)[i];
        } else {
            int ret = create_reminder(
                reminders, app_context->sched.reminder + i, &reminder_count,
                &app_context->sched.reminder_arena);

            if (ret < 0) {
                return ret;
            }
        }
    }

    return reminder_count;
}

int create_reminder(Reminder **reminder, Reminder *new, int *reminder_count,
                    ScratchArena *scratch_arena)
{
    assert(reminder && new && reminder_count);
    if (!reminder || !new || !reminder_count) {
        return -EINVAL;
    }

    assert(new->time.base <= TIMEID_TimesCount);
    if (new->time.base > TIMEID_TimesCount) {
        return -EINVAL;
    }

    if (new->time.base == TIMEID_TimesCount) {
        if (!arena_push_aligned(scratch_arena, sizeof(Reminder) * 5)) {
            log_msg(LOGLEVEL_ERROR,
                    "failed to allocate memory for then new reminder");
            return -ENOMEM;
        }

        int salah[5] = {TIMEID_Fajr, TIMEID_Dhuhr, TIMEID_Asr, TIMEID_Maghrib,
                        TIMEID_Isha};
        int count = 0;
        for (TimeID id = 0; id < 5; ++id) {
            (*reminder)[*reminder_count + count] = *new;
            (*reminder)[*reminder_count + count].time.base = salah[count];
            ++count;
        }
        *reminder_count += 5;
    } else {
        if (!arena_push_aligned(scratch_arena, sizeof(Reminder))) {
            log_msg(LOGLEVEL_ERROR,
                    "failed to allocate memory for then new reminder");
            return -ENOMEM;
        }
        (*reminder)[(*reminder_count)++] = *new;
    }

    return 0;
}

int reminder_update_times(Reminder *reminders, int reminder_count,
                          struct tm *times_dates)
{
    assert(reminders && times_dates);
    if (!reminders || !times_dates) {
        return -EINVAL;
    }

    for (int i = 0; i < reminder_count; ++i) {
        assert(reminders[i].time.base < TIMEID_TimesCount);
        if (reminders[i].time.base >= TIMEID_TimesCount) {
            continue;
        }

        reminders[i].stime = times_dates[reminders[i].time.base];
        reminders[i].utime =
            time_add_min(&reminders[i].stime, reminders[i].time.offset);
    }

    sort_reminders(reminders, reminder_count);

    return 0;
}

int reminder_time_compare(const Reminder *r1, const Reminder *r2)
{
    assert(r1 && r2);

    if (r1->utime > r2->utime) {
        return 1;
    }

    if (r1->utime < r2->utime) {
        return -1;
    }

    if (r1->time.base > r2->time.base) {
        return 1;
    }

    if (r1->time.base < r2->time.base) {
        return -1;
    }

    return 0;
}

void sort_reminders(Reminder *reminder, int reminder_count)
{
    qsort(reminder, reminder_count, sizeof(Reminder),
          (__compar_fn_t)reminder_time_compare);
}
