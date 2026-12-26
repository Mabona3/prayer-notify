#define _POSIX_C_SOURCE 200809L

#include <cjson/cJSON.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "arena.h"
#include "prayerTimes.h"
#include "state_def.h"
#include "test.h"
#include "writer.h"

extern Arena *arena;

void test_writer_temp_file(void)
{
    CHECK(test_ensure_temp_parent() == 0, "temp parent directory ready");
    long pid = (long)getpid();
    char temp_path[256];

    snprintf(temp_path, sizeof(temp_path),
             "/tmp/prayer-notify/prayer-notify-test-%ld.json", pid);
    setenv("PRAYER_NOTIFY_TEMP", temp_path, 1);

    int fd = check_temp_file();
    CHECK(fd >= 0, "check_temp_file returns a valid descriptor");
    if (fd < 0) return;

    int second_fd = check_temp_file();
    CHECK(second_fd < 0, "check_temp_file prevents a second instance");

    Reminder reminders[2] = {0};
    reminders[0].name = "Fajr";
    reminders[0].time.base = TIMEID_Fajr;
    reminders[0].time.offset = 0;
    reminders[0].stime = make_tm(2024, 6, 15, 5, 10);
    reminders[1].name = "Dhuhr";
    reminders[1].time.base = TIMEID_Dhuhr;
    reminders[1].time.offset = 5;
    reminders[1].stime = make_tm(2024, 6, 15, 12, 35);

    int ret = write_current(fd, reminders, 2, 0);
    CHECK(ret == 0, "write_current succeeds");

    FILE *file = fopen(temp_path, "r");
    CHECK(file != NULL, "temp file exists after write_current");
    if (file != NULL) {
        char content[512] = {0};
        size_t n = fread(content, 1, sizeof(content) - 1, file);
        content[n] = '\0';
        fclose(file);

        CHECK(strstr(content, "\"text\":\"Fajr 05:10\"") != NULL,
              "write_current writes the current reminder text");
        CHECK(strstr(content, "\"tooltip\":\"") != NULL,
              "write_current writes a tooltip field");
        CHECK(strstr(content, "\\n(Dhuhr) Dhuhr") != NULL,
              "write_current prefixes offset reminders with their base time");
        CHECK(strstr(content, "12:35\"}") != NULL,
              "write_current closes the JSON after the last reminder");
    }

    close_current_writer(fd);
    CHECK(access(temp_path, F_OK) != 0,
          "close_current_writer removes the temp file");

    unsetenv("PRAYER_NOTIFY_TEMP");
}

void test_build_config(void)
{
    CHECK(test_ensure_temp_parent() == 0, "temp parent directory ready");
    long pid = (long)getpid();
    char config_path[256];
    snprintf(config_path, sizeof(config_path),
             "/tmp/prayer-notify/prayer-notify-test-config-%ld.json", pid);

    AppContext app = {0};
    int ret = build_config(&app, config_path);
    CHECK(ret == 0, "build_config returns success for a writable path");
    CHECK(access(config_path, F_OK) == 0, "build_config creates the file");

    remove(config_path);
}

void test_build_config_default_bug(void)
{
    CHECK(test_ensure_temp_parent() == 0, "temp parent directory ready");
    long pid = (long)getpid();
    char config_path[256];
    snprintf(config_path, sizeof(config_path),
             "/tmp/prayer-notify/prayer-notify-test-default-%ld.json", pid);
    remove(config_path);

    /*
     * Run in a child process so an abort or sanitizer failure is reported as
     * a failing test instead of killing the whole suite.
     */
    pid_t child = fork();
    CHECK(child >= 0, "fork succeeds for build_config bug test");
    if (child == 0) {
        int ret = build_config(NULL, config_path);
        _exit(ret == 0 ? 0 : 1);
    }
    if (child > 0) {
        int status = 0;
        pid_t waited = waitpid(child, &status, 0);
        CHECK(waited == child, "waitpid returns the child process");
        CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0,
              "build_config(NULL, ...) writes defaults without crashing");

        if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
            FILE *file = fopen(config_path, "r");
            CHECK(file != NULL, "default config file exists");
            if (file != NULL) {
                char buffer[4096] = {0};
                size_t n = fread(buffer, 1, sizeof(buffer) - 1, file);
                buffer[n] = '\0';
                fclose(file);
                cJSON *root = cJSON_Parse(buffer);
                CHECK(root != NULL, "default config is valid JSON");
                if (root != NULL) cJSON_Delete(root);
            }
        }
    }

    remove(config_path);
}

void test_writer_errors_and_oom(void)
{
    long pid = (long)getpid();
    char saved_temp[512];
    const char *old_temp = getenv("PRAYER_NOTIFY_TEMP");
    int had_temp = old_temp != NULL;
    if (had_temp) snprintf(saved_temp, sizeof(saved_temp), "%s", old_temp);

    char bad_path[256];
    snprintf(bad_path, sizeof(bad_path),
             "/proc/prayer-notify-test-no-dir-%ld/temp.json", pid);
    setenv("PRAYER_NOTIFY_TEMP", bad_path, 1);
    CHECK(check_temp_file() == -1,
          "check_temp_file fails when the temp path cannot be opened");

    unsetenv("PRAYER_NOTIFY_TEMP");
    if (had_temp) setenv("PRAYER_NOTIFY_TEMP", saved_temp, 1);

    Reminder reminder = {0};
    reminder.name = "Fajr";
    reminder.time.base = TIMEID_Fajr;
    reminder.stime = make_tm(2024, 6, 15, 5, 10);

    CHECK(write_current(-1, &reminder, 1, 0) == EXIT_FAILURE,
          "write_current returns failure when the write fails");

    ScratchArena hold;
    arena_scratch_push(arena, &hold);
    void *filler = arena_push_aligned(&hold, MB(1) - 16);
    CHECK(filler != NULL, "test can nearly fill the global arena");
    int oom_ret = write_current(-1, &reminder, 1, 0);
    CHECK(oom_ret == -ENOMEM,
          "write_current returns -ENOMEM when buffer allocation fails");
    arena_scratch_pop(&hold);

    AppContext app = {0};
    char bad_config[256];
    snprintf(bad_config, sizeof(bad_config),
             "/proc/prayer-notify-test-no-dir-%ld/config.json", pid);
    CHECK(build_config(&app, bad_config) == -1,
          "build_config fails for an unwritable path");
}
