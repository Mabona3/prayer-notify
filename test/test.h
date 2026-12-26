#ifndef TEST_H
#define TEST_H

#include <math.h>
#include <stdio.h>
#include <time.h>

extern int test_tests_run;
extern int test_tests_failed;
extern int test_checks_run;
extern int test_checks_failed;

void run_test(const char *name, void (*test)(void));
struct tm make_tm(int year, int month, int day, int hour, int minute);
int test_ensure_temp_parent(void);
int test_report(void);

#define CHECK(cond, message)                                             \
    do {                                                                 \
        ++test_checks_run;                                               \
        if (!(cond)) {                                                   \
            printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, message); \
            ++test_checks_failed;                                        \
        }                                                                \
    } while (0)

#define CHECK_NEAR(actual, expected, eps, message)                             \
    do {                                                                       \
        double _actual = (double)(actual);                                     \
        double _expected = (double)(expected);                                 \
        ++test_checks_run;                                                     \
        if (!(fabs(_actual - _expected) <= (double)(eps))) {                   \
            printf("    FAIL %s:%d: %s (got %.6f, expected %.6f)\n", __FILE__, \
                   __LINE__, message, _actual, _expected);                     \
            ++test_checks_failed;                                              \
        }                                                                      \
    } while (0)

/* Tests, called by main.c */
void test_arena(void);

void test_fix_hour_and_time_diff(void);
void test_float_time_parts_and_formats(void);
void test_convert_time_and_tm_helpers(void);
void test_time_wrap_and_day_boundaries(void);

void test_prayer_times_math_helpers(void);
void test_prayer_times_calculation(void);
void test_prayer_times_custom_and_high_latitude(void);
void test_prayer_times_time_helpers(void);

void test_reminder_helpers(void);
void test_reminder_update_times(void);
void test_generate_reminders(void);
void test_generate_reminders_all_and_duplicate(void);
void test_generate_reminders_duplicate_nonfirst(void);

void test_config_paths(void);
void test_config_paths_xdg_home_and_errors(void);

void test_writer_temp_file(void);
void test_build_config(void);
void test_build_config_default_bug(void);
void test_writer_errors_and_oom(void);

void test_read_config(void);
void test_read_config_errors(void);

void test_option_errors_and_valid_args(void);
void test_logger_levels(void);
void test_athan_muted(void);

#endif  // TEST_H
