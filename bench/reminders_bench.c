#include "bench.h"

#include <time.h>

#include "arena.h"
#include "reminders.h"
#include "state_def.h"

#define BENCH_REMINDER_COUNT 12

static Arena *reminder_arena;
static AppContext app;
static Reminder configured[2];
static Reminder reminders[BENCH_REMINDER_COUNT];
static struct tm times_dates[TIMEID_TimesCount];

static struct tm make_date(int hour)
{
    struct tm date = {0};
    date.tm_year = 124;
    date.tm_mon = 5;
    date.tm_mday = 15;
    date.tm_hour = hour;
    date.tm_min = 0;
    date.tm_sec = 0;
    date.tm_isdst = -1;
    return date;
}

int bench_reminders_setup(void)
{
    reminder_arena = arena_create(MB(1));
    if (reminder_arena == NULL) return -1;

    arena_scratch_push(reminder_arena, &app.sched.reminder_arena);

    configured[0] = (Reminder){
        .name = "FajrSpecial",
        .time = {.base = TIMEID_Fajr, .offset = 0},
        .state = REMINDER_MUTE,
    };
    configured[1] = (Reminder){
        .name = "AllPrayers",
        .time = {.base = TIMEID_TimesCount, .offset = 10},
        .state = REMINDER_MUTE,
    };
    app.sched.reminder = configured;
    app.sched.reminder_count = 2;

    int hours[TIMEID_TimesCount] = {5, 6, 12, 15, 18, 19, 20};
    for (int i = 0; i < TIMEID_TimesCount; ++i) {
        times_dates[i] = make_date(hours[i]);
    }

    for (int i = 0; i < BENCH_REMINDER_COUNT; ++i) {
        reminders[i] = (Reminder){
            .name = (char *)TimeName[i % TIMEID_TimesCount],
            .time = {
                .base = (TimeID)(i % TIMEID_TimesCount),
                .offset = (i % 5) * 5 - 10,
            },
            .state = (i % 3 == 0) ? REMINDER_ALL : REMINDER_MUTE,
        };
    }

    return 0;
}

void bench_reminders_teardown(void)
{
    if (reminder_arena != NULL) arena_destroy(reminder_arena);
}

void bench_generate_reminders(void)
{
    Reminder *generated = NULL;
    arena_scratch_reset(&app.sched.reminder_arena);
    int count = generate_reminders(&app, &generated);
    (void)count;
    (void)generated;
}

void bench_reminder_update_times(void)
{
    reminder_update_times(reminders, BENCH_REMINDER_COUNT, times_dates);
}
