#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "arena.h"
#include "jsonReader.h"
#include "prayerTimes.h"
#include "state_def.h"
#include "test.h"

extern Arena *arena;

void test_read_config(void)
{
    CHECK(test_ensure_temp_parent() == 0, "temp parent directory ready");
    long pid = (long)getpid();
    char config_dir[256];
    char config_path[320];
    snprintf(config_dir, sizeof(config_dir),
             "/tmp/prayer-notify/prayer-notify-test-jsonreader-%ld", pid);
    snprintf(config_path, sizeof(config_path), "%s/config.json", config_dir);

    CHECK(mkdir(config_dir, 0755) == 0, "test config directory created");
    setenv("PRAYER_NOTIFY_CONFIG", config_dir, 1);

    const char *valid_json =
        "{"
        "\"prayer\": {"
        "\"Juristic\": \"Hanafi\","
        "\"Calculation\": \"Mwl\","
        "\"Adjusting\": \"AngleBased\","
        "\"lng\": 39.8,"
        "\"lat\": 21.4"
        "},"
        "\"alteration\": {"
        "\"Fajr\": 5, \"Sunrise\": 1, \"Dhuhr\": 2, \"Asr\": 3,"
        "\"Sunset\": 4, \"Maghrib\": 6, \"Isha\": 7"
        "},"
        "\"reminders\": ["
        "{\"name\": \"Tahajjud\", \"time\": \"Fajr -30\", \"state\": \"mute\"},"
        "{\"name\": \"AllPrayers\", \"time\": \"all +10\", \"state\": "
        "\"enabled\"},"
        "{\"name\": \"TooLongNameExceedingTwentyChars\", \"time\": \"Dhuhr "
        "+5\", \"state\": \"enabled\"},"
        "{\"name\": \"Bad\", \"time\": \"invalid +5\", \"state\": \"enabled\"}"
        "]"
        "}";

    FILE *file = fopen(config_path, "w");
    CHECK(file != NULL, "test config file created");
    if (file == NULL) {
        unsetenv("PRAYER_NOTIFY_CONFIG");
        rmdir(config_dir);
        return;
    }
    fwrite(valid_json, 1, strlen(valid_json), file);
    fclose(file);

    AppContext app = {0};
    app.sched.prayer_times = create_prayer_times(
        CALCULATION_Jafari, JURISTIC_Shafi, ADJUSTING_MidNight);
    int ret = read_config(&app);
    CHECK(ret == 0, "read_config succeeds with a valid config file");

    PrayerTimes *pt = &app.sched.prayer_times;
    CHECK(pt->asr_juristic == JURISTIC_Hanafi,
          "read_config sets juristic method");
    CHECK(pt->calc_method == CALCULATION_MWL,
          "read_config sets calculation method");
    CHECK(pt->adjust_high_lats == ADJUSTING_AngleBased,
          "read_config sets high latitude method");
    CHECK_NEAR(pt->longitude, 39.8, 1e-9, "read_config sets longitude");
    CHECK_NEAR(pt->latitude, 21.4, 1e-9, "read_config sets latitude");
    CHECK(
        pt->alterations[TIMEID_Fajr] == 5 && pt->alterations[TIMEID_Isha] == 7,
        "read_config stores alteration values");

    CHECK(app.sched.reminder_count == 3,
          "read_config skips reminders with invalid times");
    if (app.sched.reminder != NULL && app.sched.reminder_count == 3) {
        Reminder *r = app.sched.reminder;
        CHECK(strcmp(r[0].name, "Tahajjud") == 0,
              "read_config parses reminder name");
        CHECK(r[0].time.base == TIMEID_Fajr && r[0].time.offset == -30,
              "read_config parses negative offset");
        CHECK(r[0].state == REMINDER_MUTE, "read_config parses reminder state");
        CHECK(r[1].time.base == TIMEID_TimesCount && r[1].time.offset == 10,
              "read_config parses the 'all' base");
        CHECK(r[1].state == REMINDER_ALL,
              "read_config parses the enabled state");
        CHECK(strcmp(r[2].name, "Custom") == 0,
              "read_config falls back to Custom for long names");
        CHECK(r[2].time.base == TIMEID_Dhuhr && r[2].time.offset == 5,
              "read_config parses positive offset");
    }

    if (app.sched.reminder_arena.arena != NULL) {
        arena_destroy(app.sched.reminder_arena.arena);
    }
    unsetenv("PRAYER_NOTIFY_CONFIG");
    remove(config_path);
    rmdir(config_dir);
}

static int write_config_file(const char *path, const char *contents)
{
    FILE *file = fopen(path, "w");
    if (file == NULL) return -1;
    fwrite(contents, 1, strlen(contents), file);
    fclose(file);
    return 0;
}

void test_read_config_errors(void)
{
    CHECK(test_ensure_temp_parent() == 0, "temp parent directory ready");
    long pid = (long)getpid();
    char config_dir[256];
    char config_path[320];

    snprintf(config_dir, sizeof(config_dir),
             "/tmp/prayer-notify/prayer-notify-test-jsonerrors-%ld", pid);
    snprintf(config_path, sizeof(config_path), "%s/config.json", config_dir);
    CHECK(mkdir(config_dir, 0755) == 0, "json error test dir created");
    setenv("PRAYER_NOTIFY_CONFIG", config_dir, 1);

    /* Use an isolated arena so scratch leaks in error paths do not affect
     * later tests. */
    Arena *saved_arena = arena;
    Arena *local_arena = arena_create(MB(1));
    CHECK(local_arena != NULL, "local jsonReader test arena created");
    if (local_arena == NULL) {
        unsetenv("PRAYER_NOTIFY_CONFIG");
        rmdir(config_dir);
        return;
    }
    arena = local_arena;

    /* Missing config file should be created from valid defaults. */
    AppContext default_app = {0};
    CHECK(read_config(&default_app) == 0,
          "read_config creates a default config when the file is missing");
    CHECK(access(config_path, F_OK) == 0,
          "read_config creates the missing config file");
    CHECK(default_app.sched.reminder_count == 0,
          "default config has no reminders");

    AppContext parsed_default_app = {0};
    CHECK(read_config(&parsed_default_app) == 0,
          "read_config parses the default config it created");
    CHECK(
        parsed_default_app.sched.prayer_times.calc_method == CALCULATION_Egypt,
        "default config selects the Egypt calculation method");
    CHECK(parsed_default_app.sched.prayer_times.asr_juristic == JURISTIC_Shafi,
          "default config selects the Shafii juristic method");
    CHECK(parsed_default_app.sched.reminder_count == 0,
          "parsed default config has no reminders");
    if (parsed_default_app.sched.reminder_arena.arena != NULL) {
        arena_destroy(parsed_default_app.sched.reminder_arena.arena);
    }
    if (default_app.sched.reminder_arena.arena != NULL) {
        arena_destroy(default_app.sched.reminder_arena.arena);
    }
    remove(config_path);

    const char *invalid_prayer_json =
        "{"
        "\"prayer\": {"
        "\"Juristic\": \"Shafii\","
        "\"Calculation\": \"Mwl\","
        "\"Adjusting\": \"MidNight\","
        "\"lng\": 200.0,"
        "\"lat\": 0.0"
        "},"
        "\"alteration\": {"
        "\"Fajr\": 0, \"Sunrise\": 0, \"Dhuhr\": 0, \"Asr\": 0,"
        "\"Sunset\": 0, \"Maghrib\": 0, \"Isha\": 0"
        "},"
        "\"reminders\": []"
        "}";
    CHECK(write_config_file(config_path, invalid_prayer_json) == 0,
          "out-of-range prayer config file written");
    AppContext invalid_prayer_app = {0};
    CHECK(read_config(&invalid_prayer_app) == -1,
          "read_config rejects out-of-range coordinates");

    const char *invalid_json = "{ this is not valid json";
    CHECK(write_config_file(config_path, invalid_json) == 0,
          "invalid JSON config file written");
    AppContext bad_app = {0};
    bad_app.sched.prayer_times = create_prayer_times(
        CALCULATION_Jafari, JURISTIC_Shafi, ADJUSTING_MidNight);
    CHECK(read_config(&bad_app) == -1,
          "read_config returns -1 for malformed JSON");

    const char *error_entries_json =
        "{"
        "\"prayer\": {"
        "\"Juristic\": \"Shafii\","
        "\"Calculation\": \"Mwl\","
        "\"Adjusting\": \"MidNight\","
        "\"lng\": 0.0,"
        "\"lat\": 0.0"
        "},"
        "\"alteration\": {"
        "\"Fajr\": 0, \"Sunrise\": 0, \"Dhuhr\": 0, \"Asr\": 0,"
        "\"Sunset\": 0, \"Maghrib\": 0, \"Isha\": 0"
        "},"
        "\"reminders\": ["
        "{\"name\": \"Spaces\", \"time\": \"  Dhuhr   + 15  \","
        " \"state\": \"disabled\"},"
        "{\"name\": \"NoOperator\", \"time\": \"Fajr 5\","
        " \"state\": \"enabled\"},"
        "{\"name\": \"BadNumber\", \"time\": \"Fajr +abc\","
        " \"state\": \"enabled\"},"
        "{\"name\": \"EmptyTime\", \"time\": \"\", \"state\": \"enabled\"},"
        "{\"time\": \"Asr +2\"},"
        "{\"name\": \"NoState\", \"time\": \"Sunrise+1\"},"
        "{\"name\": \"AllNoOffset\", \"time\": \"all\","
        " \"state\": \"enabled\"},"
        "{\"name\": \"BadState\", \"time\": \"Dhuhr +1\","
        " \"state\": \"bogus\"},"
        "{\"name\": 123, \"time\": \"Asr +3\", \"state\": \"mute\"},"
        "{\"name\": \"EmptyOffset\", \"time\": \"Fajr -\","
        " \"state\": \"enabled\"}"
        "]"
        "}";
    CHECK(write_config_file(config_path, error_entries_json) == 0,
          "error-entry config file written");

    AppContext app = {0};
    app.sched.prayer_times = create_prayer_times(
        CALCULATION_Jafari, JURISTIC_Shafi, ADJUSTING_MidNight);
    int ret = read_config(&app);
    CHECK(ret == 0, "read_config succeeds when bad reminders are skipped");
    CHECK(app.sched.reminder_count == 6,
          "read_config skips malformed reminders and keeps valid ones");
    if (app.sched.reminder != NULL && app.sched.reminder_count == 6) {
        Reminder *r = app.sched.reminder;
        CHECK(strcmp(r[0].name, "Spaces") == 0,
              "read_config parses trimmed reminder time");
        CHECK(r[0].time.base == TIMEID_Dhuhr && r[0].time.offset == 15,
              "read_config parses whitespace around offset");
        CHECK(r[0].state == REMINDER_NONE, "read_config parses disabled state");
        CHECK(strcmp(r[1].name, "Custom") == 0,
              "read_config uses Custom when name field is missing");
        CHECK(r[1].time.base == TIMEID_Asr && r[1].time.offset == 2,
              "read_config keeps reminder without name");
        CHECK(r[1].state == REMINDER_NONE,
              "read_config defaults missing state to disabled");
        CHECK(strcmp(r[2].name, "NoState") == 0,
              "read_config keeps reminder with missing state");
        CHECK(r[2].time.base == TIMEID_Sunrise && r[2].time.offset == 1,
              "read_config parses offset without space before sign");
        CHECK(r[2].state == REMINDER_NONE,
              "read_config defaults invalid state to disabled");
        CHECK(r[3].time.base == TIMEID_TimesCount && r[3].time.offset == 0,
              "read_config parses 'all' without an offset");
        CHECK(r[3].state == REMINDER_ALL,
              "read_config parses enabled state fallback case");
        CHECK(strcmp(r[4].name, "BadState") == 0,
              "read_config keeps reminder with unknown state");
        CHECK(r[4].state == REMINDER_NONE,
              "read_config defaults unknown state to disabled");
        CHECK(strcmp(r[5].name, "Custom") == 0,
              "read_config uses Custom for a non-string name");
        CHECK(r[5].time.base == TIMEID_Asr && r[5].time.offset == 3,
              "read_config keeps reminder with non-string name");
        CHECK(r[5].state == REMINDER_MUTE,
              "read_config parses mute state for non-string name reminder");
    }

    if (app.sched.reminder_arena.arena != NULL) {
        arena_destroy(app.sched.reminder_arena.arena);
    }
    if (bad_app.sched.reminder_arena.arena != NULL) {
        arena_destroy(bad_app.sched.reminder_arena.arena);
    }

    arena = saved_arena;
    arena_destroy(local_arena);
    unsetenv("PRAYER_NOTIFY_CONFIG");
    remove(config_path);
    rmdir(config_dir);
}
