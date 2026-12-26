#include <stdbool.h>
#include <string.h>
#include <time.h>

#include "arena.h"
#include "prayerTimes.h"
#include "reminders.h"
#include "state_def.h"
#include "test.h"

/* Defined in reminders.c but not exposed through the header. */
int reminder_time_compare(const Reminder *r1, const Reminder *r2);

void test_reminder_helpers(void)
{
    Reminder_time t1 = {.base = TIMEID_Fajr, .offset = 10};
    Reminder_time t2 = {.base = TIMEID_Fajr, .offset = 10};
    Reminder_time t3 = {.base = TIMEID_Fajr, .offset = 11};
    CHECK(reminder_time_equivalent(&t1, &t2), "equal reminder times match");
    CHECK(!reminder_time_equivalent(&t1, &t3),
          "different reminder offsets do not match");

    Reminder r1 = {.utime = 100, .time.base = TIMEID_Fajr};
    Reminder r2 = {.utime = 200, .time.base = TIMEID_Fajr};
    Reminder r3 = {.utime = 100, .time.base = TIMEID_Dhuhr};
    CHECK(reminder_time_compare(&r1, &r2) < 0, "earlier utime sorts first");
    CHECK(reminder_time_compare(&r2, &r1) > 0, "later utime sorts last");
    CHECK(reminder_time_compare(&r1, &r3) < 0,
          "equal utime falls back to base time");
    CHECK(reminder_time_compare(&r1, &r1) == 0,
          "identical reminders compare equal");
}

void test_reminder_update_times(void)
{
    struct tm times_dates[TIMEID_TimesCount];
    int hours[TIMEID_TimesCount] = {5, 6, 12, 15, 18, 19, 20};
    for (int i = 0; i < TIMEID_TimesCount; ++i) {
        times_dates[i] = make_tm(2024, 6, 15, hours[i], 0);
    }

    Reminder reminders[3] = {
        {.name = "DhuhrPlus10",
         .time = {.base = TIMEID_Dhuhr, .offset = 10}},
        {.name = "FajrMinus5",
         .time = {.base = TIMEID_Fajr, .offset = -5}},
        {.name = "Asr",
         .time = {.base = TIMEID_Asr, .offset = 0}},
    };

    int ret = reminder_update_times(reminders, 3, times_dates);
    CHECK(ret == 0, "reminder_update_times succeeds");
    CHECK(strcmp(reminders[0].name, "FajrMinus5") == 0,
          "earliest offset reminder sorts first");
    CHECK(strcmp(reminders[1].name, "DhuhrPlus10") == 0,
          "middle reminder sorts second");
    CHECK(strcmp(reminders[2].name, "Asr") == 0,
          "latest reminder sorts last");
    CHECK(reminders[0].stime.tm_hour == 4 && reminders[0].stime.tm_min == 55,
          "negative offset moves reminder time backwards");
    CHECK(reminders[1].stime.tm_hour == 12 && reminders[1].stime.tm_min == 10,
          "positive offset moves reminder time forwards");
    CHECK(reminders[0].utime <= reminders[1].utime &&
              reminders[1].utime <= reminders[2].utime,
          "reminder utimes are sorted in ascending order");
}

void test_generate_reminders(void)
{
    Arena *a = arena_create(MB(1));
    CHECK(a != NULL, "reminder test arena created");
    if (a == NULL) return;

    AppContext app = {0};
    arena_scratch_push(a, &app.sched.reminder_arena);
    app.sched.reminder_count = 0;

    Reminder *reminders = NULL;
    int count = generate_reminders(&app, &reminders);
    CHECK(count == TIMEID_TimesCount,
          "default reminders include all seven times");
    if (reminders != NULL) {
        for (TimeID id = TIMEID_Fajr; id < TIMEID_TimesCount; ++id) {
            CHECK(strcmp(reminders[id].name, TimeName[id]) == 0,
                  "default reminder name matches prayer name");
            CHECK(reminders[id].time.base == id,
                  "default reminder base matches prayer");
            CHECK(reminders[id].time.offset == 0,
                  "default reminder offset is zero");
            ReminderState expected =
                (id == TIMEID_Sunrise || id == TIMEID_Sunset) ? REMINDER_NONE
                                                              : REMINDER_ALL;
            CHECK(reminders[id].state == expected,
                  "default reminder state matches expectation");
        }
    }

    /* A configured custom reminder is added on top of the defaults. */
    AppContext app_custom = {0};
    arena_scratch_push(a, &app_custom.sched.reminder_arena);
    app_custom.sched.reminder = arena_push_aligned(
        &app_custom.sched.reminder_arena, sizeof(Reminder));
    app_custom.sched.reminder_count = 1;
    app_custom.sched.reminder[0] = (Reminder){
        .name = "EarlyDhuhr",
        .time = {.base = TIMEID_Dhuhr, .offset = -10},
        .state = REMINDER_MUTE,
    };

    Reminder *custom_reminders = NULL;
    int custom_count = generate_reminders(&app_custom, &custom_reminders);
    CHECK(custom_count == TIMEID_TimesCount + 1,
          "configured reminder adds an extra reminder");
    bool found = false;
    if (custom_reminders != NULL) {
        for (int i = 0; i < custom_count; ++i) {
            if (strcmp(custom_reminders[i].name, "EarlyDhuhr") == 0) {
                found = true;
                CHECK(custom_reminders[i].time.base == TIMEID_Dhuhr &&
                          custom_reminders[i].time.offset == -10,
                      "configured reminder keeps its base and offset");
                CHECK(custom_reminders[i].state == REMINDER_MUTE,
                      "configured reminder keeps its state");
            }
        }
    }
    CHECK(found, "configured reminder is present in the generated list");

    arena_destroy(a);
}

void test_generate_reminders_duplicate_nonfirst(void)
{
    Arena *a = arena_create(MB(1));
    CHECK(a != NULL, "duplicate non-first test arena created");
    if (a == NULL) return;

    AppContext app = {0};
    arena_scratch_push(a, &app.sched.reminder_arena);
    app.sched.reminder = arena_push_aligned(&app.sched.reminder_arena,
                                            sizeof(Reminder));
    CHECK(app.sched.reminder != NULL, "configured duplicate allocated");
    if (app.sched.reminder == NULL) {
        arena_destroy(a);
        return;
    }
    app.sched.reminder_count = 1;
    app.sched.reminder[0] = (Reminder){
        .name = "DhuhrSpecial",
        .time = {.base = TIMEID_Dhuhr, .offset = 0},
        .state = REMINDER_MUTE,
    };

    Reminder *reminders = NULL;
    int count = generate_reminders(&app, &reminders);
    CHECK(count == TIMEID_TimesCount, "duplicate keeps reminder count");
    bool found = false;
    if (reminders != NULL && count == TIMEID_TimesCount) {
        CHECK(strcmp(reminders[TIMEID_Dhuhr].name, "DhuhrSpecial") == 0,
              "duplicate non-first reminder replaces the Dhuhr entry");
        CHECK(reminders[TIMEID_Dhuhr].state == REMINDER_MUTE,
              "duplicate non-first reminder keeps configured state");
        CHECK(reminders[TIMEID_Dhuhr].time.base == TIMEID_Dhuhr,
              "duplicate non-first reminder keeps Dhuhr base time");
        for (int i = 0; i < count; ++i) {
            if (strcmp(reminders[i].name, "DhuhrSpecial") == 0) found = true;
        }
    }
    CHECK(found, "duplicate non-first reminder is present in the list");

    arena_destroy(a);
}

void test_generate_reminders_all_and_duplicate(void)
{
    Arena *a = arena_create(MB(1));
    CHECK(a != NULL, "all/duplicate test arena created");
    if (a == NULL) return;

    AppContext app = {0};
    arena_scratch_push(a, &app.sched.reminder_arena);
    app.sched.reminder = arena_push_aligned(&app.sched.reminder_arena,
                                            sizeof(Reminder) * 2);
    CHECK(app.sched.reminder != NULL, "configured reminders allocated");
    if (app.sched.reminder == NULL) {
        arena_destroy(a);
        return;
    }
    app.sched.reminder_count = 2;
    app.sched.reminder[0] = (Reminder){
        .name = "FajrSpecial",
        .time = {.base = TIMEID_Fajr, .offset = 0},
        .state = REMINDER_MUTE,
    };
    app.sched.reminder[1] = (Reminder){
        .name = "AllMute",
        .time = {.base = TIMEID_TimesCount, .offset = 10},
        .state = REMINDER_MUTE,
    };

    Reminder *reminders = NULL;
    int count = generate_reminders(&app, &reminders);
    CHECK(count == TIMEID_TimesCount + 5,
          "all reminder expands into five prayer reminders");
    if (reminders != NULL) {
        CHECK(strcmp(reminders[0].name, "FajrSpecial") == 0,
              "duplicate default reminder replaces the default entry");
        CHECK(reminders[0].state == REMINDER_MUTE,
              "duplicate default reminder keeps configured state");

        TimeID salah[5] = {TIMEID_Fajr, TIMEID_Dhuhr, TIMEID_Asr,
                           TIMEID_Maghrib, TIMEID_Isha};
        for (int i = 0; i < 5; ++i) {
            bool matched = false;
            for (int j = 0; j < count; ++j) {
                if (strcmp(reminders[j].name, "AllMute") == 0 &&
                    reminders[j].time.base == salah[i] &&
                    reminders[j].time.offset == 10) {
                    matched = true;
                    CHECK(reminders[j].state == REMINDER_MUTE,
                          "expanded all reminder keeps configured state");
                }
            }
            CHECK(matched, "expanded all reminder covers each prayer");
        }
    }

    arena_destroy(a);
}
