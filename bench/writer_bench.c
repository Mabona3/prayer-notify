#define _POSIX_C_SOURCE 200809L

#include "bench.h"

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "prayerTimes.h"
#include "state_def.h"
#include "writer.h"

#define BENCH_WRITER_COUNT 12

static char temp_path[256];
static int temp_fd = -1;
static Reminder reminders[BENCH_WRITER_COUNT];

int bench_writer_setup(void)
{
    if (bench_ensure_temp_dir() != 0) return -1;

    long pid = (long)getpid();
    snprintf(temp_path, sizeof(temp_path),
             "/tmp/prayer-notify/prayer-notify-bench-%ld.json", pid);

    temp_fd = open(temp_path, O_CREAT | O_TRUNC | O_RDWR, 0666);
    if (temp_fd < 0) return -1;

    for (int i = 0; i < BENCH_WRITER_COUNT; ++i) {
        reminders[i] = (Reminder){
            .name = (char *)TimeName[i % TIMEID_TimesCount],
            .time = {
                .base = (TimeID)(i % TIMEID_TimesCount),
                .offset = (i % 5) * 5 - 10,
            },
            .stime =
                {
                    .tm_hour = (i * 2) % 24,
                    .tm_min = (i * 7) % 60,
                },
        };
    }

    return 0;
}

void bench_writer_teardown(void)
{
    if (temp_fd >= 0) close(temp_fd);
    remove(temp_path);
}

void bench_write_current(void)
{
    write_current(temp_fd, reminders, BENCH_WRITER_COUNT, 0);
}
