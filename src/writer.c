#include "writer.h"

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include "arena.h"
#include "config.h"
#include "logger.h"
#include "prayerTimes.h"
#include "state_def.h"

static const char *default_config =
    "{\n"
    "\"\t\"prayer\": {\"\n"
    "\t\"lat\": 0.0,\n"
    "\t\"lng\": 0.0,\n"
    "\t\"Juristic\": \"Shafii\"\n"
    "\t\"Calculation\": \"Egypt\"\n"
    "\t\"Adjusting\": \"MidNight\"\n"
    "},\n"
    "\"alteration\": {\n"
    "\"Fajr\": 0,\n"
    "\"Sunrise\": 0,\n"
    "\"Dhuhr\": 0,\n"
    "\"Asr\": 0,\n"
    "\"Sunset\": 0,\n"
    "\"Maghrib\": 0,\n"
    "\"Isha\": 0\n"
    "},\n"
    "\"reminders\": [\n"
    "]\n"
    "}";

void close_current_writer(int fd)
{
    if (close(fd) != 0) {
        log_msg(LOGLEVEL_ERROR, "Error closing the file: %s", strerror(errno));
    }

    char *temp_file = NULL;
    ScratchArena scratch;
    arena_scratch_push(&scratch);
    if (get_temp_file(&scratch, &temp_file)) {
        log_msg(LOGLEVEL_ERROR, "Error getting temp file");
    } else if (remove(temp_file) != EXIT_SUCCESS) {
        log_msg(LOGLEVEL_ERROR, "Error removing %s: '%s'", temp_file,
                strerror(errno));
    } else {
        log_msg(LOGLEVEL_DEBUG, "file %s removed successfully", temp_file);
    }

    arena_scratch_pop(&scratch);
    return;
}

int write_current(int fd, Reminder *reminders, int reminder_count, int current)
{
    char pre[12] = "";
    int pre_size = 0;

    if (reminders[current].time.offset != 0) {
        pre_size =
            snprintf(pre, 12, "(%s) ", TimeName[reminders[current].time.base]);
    }

    int buffer_size =
        snprintf(NULL, 0, "{\"text\":\"%s%s %02d:%02d\",\"tooltip\":\"",
                 reminders[current].name, pre, reminders[current].stime.tm_hour,
                 reminders[current].stime.tm_min);

    for (int i = 0; i < reminder_count; i++) {
        pre[0] = '\0';
        pre_size = 0;
        if (reminders[i].time.offset != 0) {
            pre_size =
                snprintf(pre, 12, "(%s) ", TimeName[reminders[i].time.base]);
        }
        buffer_size += snprintf(
            NULL, 0, "%s%.*s %02d:%02d%s", pre, 25 - pre_size,
            reminders[i].name, reminders[i].stime.tm_hour,
            reminders[i].stime.tm_min, i == reminder_count - 1 ? "\"}" : "\\n");
    }
    ++buffer_size;

    ScratchArena scratch;
    arena_scratch_push(&scratch);
    char *buffer = arena_push(&scratch, buffer_size);
    if (buffer == NULL) {
        log_msg(LOGLEVEL_ERROR, "failed to allocate memory");
        arena_scratch_pop(&scratch);
        return -ENOMEM;
    }

    if (reminders[current].time.offset != 0) {
        pre_size =
            snprintf(pre, 12, "(%s) ", TimeName[reminders[current].time.base]);
    }
    int count = snprintf(
        buffer, buffer_size, "{\"text\":\"%s%s %02d:%02d\",\"tooltip\":\"", pre,
        reminders[current].name, reminders[current].stime.tm_hour,
        reminders[current].stime.tm_min);

    for (int i = 0; i < reminder_count; i++) {
        pre[0] = '\0';
        pre_size = 0;
        if (reminders[i].time.offset != 0) {
            pre_size =
                snprintf(pre, 12, "(%s) ", TimeName[reminders[i].time.base]);
        }
        count += snprintf(
            buffer + count, buffer_size - count, "%s%.*s %02d:%02d%s", pre,
            25 - pre_size, reminders[i].name, reminders[i].stime.tm_hour,
            reminders[i].stime.tm_min, i == reminder_count - 1 ? "\"}" : "\\n");
    }
    buffer[count] = '\0';

    ftruncate(fd, count);
    lseek(fd, 0, SEEK_SET);

    if (write(fd, buffer, count) == -1) {
        log_msg(LOGLEVEL_ERROR, "Error writing to the writer file '%s'",
                strerror(errno));
        arena_scratch_pop(&scratch);
        return EXIT_FAILURE;
    }

    fsync(fd);

    arena_scratch_pop(&scratch);
    return EXIT_SUCCESS;
}

int check_temp_file(void)
{
    char *temp_file = NULL;
    ScratchArena scratch;
    arena_scratch_push(&scratch);
    if (get_temp_file(&scratch, &temp_file)) {
        log_msg(LOGLEVEL_ERROR, "Error retreiving the temp file");
        arena_scratch_pop(&scratch);
        return -1;
    }

    int fd = open(temp_file, O_CREAT | O_RDWR, 0666);
    if (fd < 0) {
        log_msg(LOGLEVEL_ERROR, "Couldn't open file %s", temp_file);
        arena_scratch_pop(&scratch);
        return -1;
    }

    if (flock(fd, LOCK_EX | LOCK_NB) == -1) {
        if (errno != EWOULDBLOCK) {
            perror("flock");
        }
        close(fd);
        fd = -1;
    }

    arena_scratch_pop(&scratch);
    return fd;
}

int build_config(const AppContext *app_context, const char *config_file)
{
    FILE *file = fopen(config_file, "w");
    if (!file) {
        log_msg(LOGLEVEL_ERROR, "Could not create file '%s': %s", config_file,
                strerror(errno));
        return -1;
    }

    if (app_context == NULL) {
        if (fwrite(default_config, 1, strlen(default_config), file) < 0) {
            log_msg(LOGLEVEL_ERROR, "Failed to write the config file '%s': %s",
                    config_file, strerror(errno));
            fclose(file);
            return -1;
        }
    }

    fclose(file);
    return 0;
}
