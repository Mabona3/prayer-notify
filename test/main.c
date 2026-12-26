#include <stdio.h>
#include <stdlib.h>

#include "arena.h"
#include "logger.h"
#include "test.h"

extern Arena *arena;

int main(void)
{
    init_logger();
    arena = arena_create(MB(1));
    if (arena == NULL) {
        fprintf(stderr, "Failed to create test arena\n");
        return 1;
    }

    run_test("arena", test_arena);
    run_test("timeHandle fix_hour/time_diff", test_fix_hour_and_time_diff);
    run_test("timeHandle float time parts/formats",
             test_float_time_parts_and_formats);
    run_test("timeHandle convert_time_hms/tm helpers",
             test_convert_time_and_tm_helpers);
    run_test("timeHandle wrap and day boundaries",
             test_time_wrap_and_day_boundaries);
    run_test("prayerTimes math helpers", test_prayer_times_math_helpers);
    run_test("prayerTimes calculation", test_prayer_times_calculation);
    run_test("prayerTimes custom/high latitude",
             test_prayer_times_custom_and_high_latitude);
    run_test("prayerTimes time helpers", test_prayer_times_time_helpers);
    run_test("reminders helpers", test_reminder_helpers);
    run_test("reminders update times", test_reminder_update_times);
    run_test("reminders generate", test_generate_reminders);
    run_test("reminders generate all/duplicate",
             test_generate_reminders_all_and_duplicate);
    run_test("reminders generate duplicate non-first",
             test_generate_reminders_duplicate_nonfirst);
    run_test("config paths", test_config_paths);
    run_test("config paths xdg/home/errors",
             test_config_paths_xdg_home_and_errors);
    run_test("writer temp file", test_writer_temp_file);
    run_test("writer build_config", test_build_config);
    run_test("writer build_config default config",
             test_build_config_default_bug);
    run_test("writer errors and OOM", test_writer_errors_and_oom);
    run_test("jsonReader read_config", test_read_config);
    run_test("jsonReader errors", test_read_config_errors);
    run_test("option errors and valid args",
             test_option_errors_and_valid_args);
    run_test("logger levels", test_logger_levels);
    run_test("athan muted branches", test_athan_muted);

    arena_destroy(arena);
    arena = NULL;

    return test_report();
}
