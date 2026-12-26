#include "bench.h"

#include <stdio.h>

#include "arena.h"
#include "logger.h"

extern Arena *arena;

int main(void)
{
    init_logger();
    set_log_level(LOGLEVEL_ERROR);

    arena = arena_create(MB(1));
    if (arena == NULL) {
        fprintf(stderr, "Failed to create benchmark arena\n");
        return 1;
    }

    printf("prayer-notify benchmarks (-O2)\n");
    printf("%-44s %12s %15s %15s\n", "benchmark", "iterations", "time/op",
           "throughput");
    printf("--------------------------------------------------------------"
           "---------------------------------------------\n");

    int status = 0;

    bench_prayer_times_setup();
    bench_run("prayerTimes sun_position", bench_sun_position);
    bench_run("prayerTimes get_prayer_times_date",
              bench_prayer_time_normal);
    bench_run("prayerTimes high latitude (MidNight)",
              bench_prayer_time_high_lat_midnight);
    bench_run("prayerTimes high latitude (AngleBased)",
              bench_prayer_time_high_lat_angle);
    bench_run("prayerTimes get_prayer_times_time",
              bench_get_prayer_times_time);
    bench_run("prayerTimes adjust_times (high latitude)",
              bench_adjust_times_high_lat);

    bench_time_setup();
    bench_run("timeHandle update_times", bench_update_times);
    bench_run("timeHandle get_effective_timezone_time",
              bench_get_effective_timezone_time);
    bench_run("timeHandle get_effective_timezone_date",
              bench_get_effective_timezone_date);
    bench_run("timeHandle get_float_time_parts", bench_float_time_parts);
    bench_run("timeHandle float_time_to_time24", bench_float_time_to_time24);

    if (bench_reminders_setup() == 0) {
        bench_run("reminders generate_reminders (2 configured)",
                  bench_generate_reminders);
        bench_run("reminders reminder_update_times (12)",
                  bench_reminder_update_times);
        bench_reminders_teardown();
    } else {
        fprintf(stderr, "Failed to set up reminders benchmark\n");
        status = 1;
    }

    if (bench_writer_setup() == 0) {
        bench_run("writer write_current (12 reminders)", bench_write_current);
        bench_writer_teardown();
    } else {
        fprintf(stderr, "Failed to set up writer benchmark\n");
        status = 1;
    }

    if (bench_config_setup() == 0) {
        bench_run("jsonReader read_config", bench_read_config);
        bench_config_teardown();
    } else {
        fprintf(stderr, "Failed to set up config benchmark\n");
        status = 1;
    }

    arena_destroy(arena);
    return status;
}
