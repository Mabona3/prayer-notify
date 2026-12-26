#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>

#include "test.h"

int test_tests_run = 0;
int test_tests_failed = 0;
int test_checks_run = 0;
int test_checks_failed = 0;

void run_test(const char *name, void (*test)(void))
{
    printf("[ RUN  ] %s\n", name);
    int failed_before = test_checks_failed;
    ++test_tests_run;
    test();
    if (test_checks_failed == failed_before) {
        printf("[  OK  ] %s\n", name);
    } else {
        printf("[ FAIL ] %s\n", name);
        ++test_tests_failed;
    }
}

struct tm make_tm(int year, int month, int day, int hour, int minute)
{
    struct tm date = {0};
    date.tm_year = year - 1900;
    date.tm_mon = month - 1;
    date.tm_mday = day;
    date.tm_hour = hour;
    date.tm_min = minute;
    date.tm_sec = 0;
    date.tm_isdst = -1;
    return date;
}

void test_remove_temp_parent(void)
{
    rmdir("/tmp/prayer-notify");
    return;
}

int test_ensure_temp_parent(void)
{
    const char *path = "/tmp/prayer-notify";
    if (mkdir(path, 0755) != 0 && errno != EEXIST) return -1;

    struct stat st;
    return (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) ? 0 : -1;
}

int test_report(void)
{
    printf("\n%d tests, %d checks: %d failed, %d passed\n", test_tests_run,
           test_checks_run, test_checks_failed,
           test_checks_run - test_checks_failed);
    if (test_tests_failed > 0) {
        printf("%d test group(s) failed\n", test_tests_failed);
        return 1;
    }
    printf("All tests passed\n");
    test_remove_temp_parent();
    return 0;
}
