#define _POSIX_C_SOURCE 200809L

#include "config.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "arena.h"
#include "test.h"

extern Arena *arena;

static void save_env(const char *name, char *buf, size_t size, int *was_set)
{
    const char *value = getenv(name);
    *was_set = value != NULL;
    if (value != NULL) snprintf(buf, size, "%s", value);
    buf[size - 1] = '\0';
}

static void restore_env(const char *name, const char *value, int was_set)
{
    if (was_set) {
        setenv(name, value, 1);
    } else {
        unsetenv(name);
    }
}

void test_config_paths(void)
{
    CHECK(test_ensure_temp_parent() == 0, "temp parent directory ready");
    long pid = (long)getpid();
    char config_dir[256];
    snprintf(config_dir, sizeof(config_dir),
             "/tmp/prayer-notify/prayer-notify-test-config-%ld", pid);

    setenv("PRAYER_NOTIFY_CONFIG", config_dir, 1);

    ScratchArena scratch;
    arena_scratch_push(arena, &scratch);

    char *config_file = NULL;
    int ret = get_config_file(&scratch, &config_file);
    CHECK(ret == 0, "get_config_file succeeds with PRAYER_NOTIFY_CONFIG");
    if (config_file != NULL) {
        char expected[512];
        snprintf(expected, sizeof(expected), "%s/config.json", config_dir);
        CHECK(strcmp(config_file, expected) == 0,
              "get_config_file appends config.json");
    }

    struct stat st;
    CHECK(stat(config_dir, &st) == 0 && S_ISDIR(st.st_mode),
          "get_config_file creates the parent directory");

    char *icon = NULL;
    CHECK(get_icon_file(&scratch, &icon) != 0,
          "get_icon_file fails when icon.jpg is missing");

    char icon_path[512];
    snprintf(icon_path, sizeof(icon_path), "%s/icon.jpg", config_dir);
    FILE *icon_file = fopen(icon_path, "w");
    CHECK(icon_file != NULL, "test can create a fake icon file");
    if (icon_file != NULL) fclose(icon_file);
    int icon_ret = get_icon_file(&scratch, &icon);
    CHECK(icon_ret == 0, "get_icon_file succeeds when icon.jpg exists");
    if (icon_ret == 0 && icon != NULL) {
        CHECK(strcmp(icon, icon_path) == 0,
              "get_icon_file returns the icon path");
    }

    char *audio = NULL;
    CHECK(get_audio_file(&scratch, &audio) != 0,
          "get_audio_file fails when audio.mp3 is missing");

    arena_scratch_pop(&scratch);

    setenv("PRAYER_NOTIFY_TEMP", "/tmp/prayer-notify/custom-temp.json", 1);
    arena_scratch_push(arena, &scratch);
    char *temp_file = NULL;
    ret = get_temp_file(&scratch, &temp_file);
    CHECK(ret == 0 && temp_file != NULL,
          "get_temp_file succeeds with PRAYER_NOTIFY_TEMP");
    if (temp_file != NULL) {
        CHECK(strcmp(temp_file, "/tmp/prayer-notify/custom-temp.json") == 0,
              "get_temp_file uses PRAYER_NOTIFY_TEMP verbatim");
    }
    arena_scratch_pop(&scratch);

    unsetenv("PRAYER_NOTIFY_TEMP");
    setenv("TEMP", "/var/tmp", 1);
    arena_scratch_push(arena, &scratch);
    temp_file = NULL;
    ret = get_temp_file(&scratch, &temp_file);
    CHECK(ret == 0 && temp_file != NULL, "get_temp_file succeeds with TEMP");
    if (temp_file != NULL) {
        CHECK(strcmp(temp_file, "/var/tmp/prayer-notify.json") == 0,
              "get_temp_file appends the default file name");
    }
    arena_scratch_pop(&scratch);

    unsetenv("TEMP");
    unsetenv("PRAYER_NOTIFY_CONFIG");
    clearerr(stdout);
    remove(icon_path);
    rmdir(config_dir);
}

void test_config_paths_xdg_home_and_errors(void)
{
    CHECK(test_ensure_temp_parent() == 0, "temp parent directory ready");
    long pid = (long)getpid();
    char saved_pnc[512], saved_xdg[512], saved_home[512];
    char saved_temp[512], saved_pnt[512];
    int had_pnc, had_xdg, had_home, had_temp, had_pnt;
    save_env("PRAYER_NOTIFY_CONFIG", saved_pnc, sizeof(saved_pnc), &had_pnc);
    save_env("XDG_CONFIG_HOME", saved_xdg, sizeof(saved_xdg), &had_xdg);
    save_env("HOME", saved_home, sizeof(saved_home), &had_home);
    save_env("TEMP", saved_temp, sizeof(saved_temp), &had_temp);
    save_env("PRAYER_NOTIFY_TEMP", saved_pnt, sizeof(saved_pnt), &had_pnt);

    char dir[256];
    char sub[320];
    char expected[512];
    ScratchArena scratch;
    char *out = NULL;
    int ret;

    /* XDG_CONFIG_HOME fallback */
    snprintf(dir, sizeof(dir), "/tmp/prayer-notify/prayer-notify-test-xdg-%ld",
             pid);
    CHECK(mkdir(dir, 0755) == 0, "test XDG directory created");
    unsetenv("PRAYER_NOTIFY_CONFIG");
    setenv("XDG_CONFIG_HOME", dir, 1);
    arena_scratch_push(arena, &scratch);
    out = NULL;
    ret = get_config_file(&scratch, &out);
    CHECK(ret == 0, "get_config_file succeeds with XDG_CONFIG_HOME");
    if (out != NULL) {
        snprintf(expected, sizeof(expected), "%s/prayer-notify/config.json",
                 dir);
        CHECK(strcmp(out, expected) == 0,
              "XDG_CONFIG_HOME path resolves correctly");
    }
    snprintf(sub, sizeof(sub), "%s/prayer-notify", dir);
    struct stat st;
    CHECK(stat(sub, &st) == 0 && S_ISDIR(st.st_mode),
          "XDG config parent directory created");
    arena_scratch_pop(&scratch);
    rmdir(sub);
    rmdir(dir);

    /* HOME fallback */
    snprintf(dir, sizeof(dir), "/tmp/prayer-notify/prayer-notify-test-home-%ld",
             pid);
    CHECK(mkdir(dir, 0755) == 0, "test HOME directory created");
    snprintf(sub, sizeof(sub), "%s/.config", dir);
    CHECK(mkdir(sub, 0755) == 0, "test HOME/.config directory created");
    unsetenv("PRAYER_NOTIFY_CONFIG");
    unsetenv("XDG_CONFIG_HOME");
    setenv("HOME", dir, 1);
    arena_scratch_push(arena, &scratch);
    out = NULL;
    ret = get_config_file(&scratch, &out);
    CHECK(ret == 0, "get_config_file succeeds with HOME fallback");
    if (out != NULL) {
        snprintf(expected, sizeof(expected),
                 "%s/.config/prayer-notify/config.json", dir);
        CHECK(strcmp(out, expected) == 0,
              "HOME config path resolves correctly");
    }
    snprintf(sub, sizeof(sub), "%s/.config/prayer-notify", dir);
    CHECK(stat(sub, &st) == 0 && S_ISDIR(st.st_mode),
          "HOME config parent directory created");
    arena_scratch_pop(&scratch);
    rmdir(sub);
    snprintf(sub, sizeof(sub), "%s/.config", dir);
    rmdir(sub);
    rmdir(dir);

    /* Missing all config env variables */
    unsetenv("PRAYER_NOTIFY_CONFIG");
    unsetenv("XDG_CONFIG_HOME");
    unsetenv("HOME");
    arena_scratch_push(arena, &scratch);
    out = NULL;
    CHECK(get_config_file(&scratch, &out) == -1,
          "get_config_file fails when no home directory env exists");
    arena_scratch_pop(&scratch);

    /* Config file allocation failure */
    setenv("HOME", "/", 1);
    Arena *small = arena_create(1);
    CHECK(small != NULL, "small arena created for config OOM test");
    if (small != NULL) {
        ScratchArena small_scratch;
        arena_scratch_push(small, &small_scratch);
        out = NULL;
        CHECK(get_config_file(&small_scratch, &out) == -1 && out == NULL,
              "get_config_file returns -1 when scratch allocation fails");
        arena_scratch_pop(&small_scratch);
        arena_destroy(small);
    }

    /* Failure to create the parent directory */
    char bad_dir[256];
    snprintf(bad_dir, sizeof(bad_dir), "/proc/prayer-notify-test-no-dir-%ld",
             pid);
    setenv("PRAYER_NOTIFY_CONFIG", bad_dir, 1);
    arena_scratch_push(arena, &scratch);
    out = NULL;
    ret = get_config_file(&scratch, &out);
    CHECK(ret == -1, "get_config_file fails when parent dir cannot be made");
    CHECK(out == NULL, "get_config_file clears output after parent failure");
    arena_scratch_pop(&scratch);

    /* get_temp_file error and fallback branches */
    arena_scratch_push(arena, &scratch);
    CHECK(get_temp_file(&scratch, NULL) == -1,
          "get_temp_file rejects NULL output pointer");
    arena_scratch_pop(&scratch);

    unsetenv("PRAYER_NOTIFY_TEMP");
    unsetenv("TEMP");
    arena_scratch_push(arena, &scratch);
    out = NULL;
    ret = get_temp_file(&scratch, &out);
    CHECK(ret == 0 && out != NULL,
          "get_temp_file succeeds with default /tmp fallback");
    if (out != NULL) {
        CHECK(strcmp(out, "/tmp/prayer-notify.json") == 0,
              "get_temp_file defaults to /tmp/prayer-notify.json");
    }
    arena_scratch_pop(&scratch);

    setenv("PRAYER_NOTIFY_TEMP", "/tmp/prayer-notify/long-temp-name-test.json",
           1);
    small = arena_create(1);
    CHECK(small != NULL, "small arena created for temp OOM test");
    if (small != NULL) {
        ScratchArena small_scratch;
        arena_scratch_push(small, &small_scratch);
        out = NULL;
        CHECK(get_temp_file(&small_scratch, &out) == -1,
              "get_temp_file returns -1 when scratch allocation fails");
        arena_scratch_pop(&small_scratch);
        arena_destroy(small);
    }

    restore_env("PRAYER_NOTIFY_CONFIG", saved_pnc, had_pnc);
    restore_env("XDG_CONFIG_HOME", saved_xdg, had_xdg);
    restore_env("HOME", saved_home, had_home);
    restore_env("TEMP", saved_temp, had_temp);
    restore_env("PRAYER_NOTIFY_TEMP", saved_pnt, had_pnt);
}
