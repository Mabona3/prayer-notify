#define _POSIX_C_SOURCE 200809L

#include "bench.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "arena.h"
#include "jsonReader.h"
#include "state_def.h"

static char bench_dir[256];
static char bench_path[320];
static char saved_env[512];
static int had_saved_env;
static AppContext app;

int bench_config_setup(void)
{
    if (bench_ensure_temp_dir() != 0) return -1;

    long pid = (long)getpid();
    snprintf(bench_dir, sizeof(bench_dir),
             "/tmp/prayer-notify/prayer-notify-bench-config-%ld", pid);
    snprintf(bench_path, sizeof(bench_path), "%s/config.json", bench_dir);

    if (mkdir(bench_dir, 0755) != 0) return -1;

    const char *json =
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
        "{\"name\": \"AllPrayers\", \"time\": \"all +10\", \"state\": \"enabled\"},"
        "{\"name\": \"Dhuhr\", \"time\": \"Dhuhr +5\", \"state\": \"enabled\"},"
        "{\"name\": \"Asr\", \"time\": \"Asr -5\", \"state\": \"mute\"},"
        "{\"name\": \"Maghrib\", \"time\": \"Maghrib +3\", \"state\": \"enabled\"}"
        "]"
        "}";

    FILE *file = fopen(bench_path, "w");
    if (file == NULL) {
        rmdir(bench_dir);
        return -1;
    }
    size_t len = strlen(json);
    int write_ok = fwrite(json, 1, len, file) == len;
    if (fclose(file) != 0 || !write_ok) {
        remove(bench_path);
        rmdir(bench_dir);
        return -1;
    }

    const char *current = getenv("PRAYER_NOTIFY_CONFIG");
    had_saved_env = current != NULL;
    if (had_saved_env) snprintf(saved_env, sizeof(saved_env), "%s", current);
    if (setenv("PRAYER_NOTIFY_CONFIG", bench_dir, 1) != 0) {
        remove(bench_path);
        rmdir(bench_dir);
        return -1;
    }

    return 0;
}

void bench_config_teardown(void)
{
    if (had_saved_env) {
        setenv("PRAYER_NOTIFY_CONFIG", saved_env, 1);
    } else {
        unsetenv("PRAYER_NOTIFY_CONFIG");
    }
    remove(bench_path);
    rmdir(bench_dir);
}

void bench_read_config(void)
{
    if (read_config(&app) == 0 &&
        app.sched.reminder_arena.arena != NULL) {
        arena_destroy(app.sched.reminder_arena.arena);
        app.sched.reminder_arena.arena = NULL;
    }
}
