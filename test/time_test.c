#include <math.h>
#include <string.h>
#include <time.h>

#include "test.h"
#include "timeHandle.h"

void test_fix_hour_and_time_diff(void)
{
    CHECK_NEAR(fix_hour(0.0), 0.0, 1e-9, "fix_hour keeps 0");
    CHECK_NEAR(fix_hour(0.5), 0.5, 1e-9, "fix_hour keeps in-range values");
    CHECK_NEAR(fix_hour(24.0), 0.0, 1e-9, "fix_hour wraps 24 to 0");
    CHECK_NEAR(fix_hour(25.5), 1.5, 1e-9, "fix_hour wraps values above 24");
    CHECK_NEAR(fix_hour(-1.0), 23.0, 1e-9, "fix_hour wraps negative values");

    CHECK_NEAR(time_diff(5.0, 12.0), 7.0, 1e-9, "time_diff same day");
    CHECK_NEAR(time_diff(23.0, 1.0), 2.0, 1e-9, "time_diff across midnight");
    CHECK_NEAR(time_diff(12.0, 12.0), 0.0, 1e-9, "time_diff equal times");
}

void test_float_time_parts_and_formats(void)
{
    int hours = -1;
    int minutes = -1;
    get_float_time_parts(12.5, &hours, &minutes);
    CHECK(hours == 12, "12.5 hours gives hour 12");
    CHECK(minutes == 30, "12.5 hours gives minute 30");

    get_float_time_parts(0.0, &hours, &minutes);
    CHECK(hours == 0, "0.0 hours gives hour 0");
    CHECK(minutes == 0, "0.0 hours gives minute 0");

    get_float_time_parts(12.999, &hours, &minutes);
    CHECK(hours == 13, "rounding near the hour bumps the hour");
    CHECK(minutes == 0, "rounding near the hour resets the minute");

    get_float_time_parts(23.999, &hours, &minutes);
    CHECK(hours == 0, "rounding near midnight wraps to hour 0");
    CHECK(minutes == 0, "rounding near midnight gives minute 0");

    char buf[16];
    float_time_to_time24(13.75, buf);
    CHECK(strcmp(buf, "13:45") == 0, "float_time_to_time24 formats 13:45");
    float_time_to_time24(NAN, buf);
    CHECK(strcmp(buf, "NAN") == 0, "float_time_to_time24 handles NaN");

    float_time_to_time12(13.75, false, buf);
    CHECK(strcmp(buf, "01:45 PM") == 0,
          "float_time_to_time12 formats 01:45 PM");
    float_time_to_time12(0.5, false, buf);
    CHECK(strcmp(buf, "00:30 AM") == 0,
          "float_time_to_time12 formats 00:30 AM");
    float_time_to_time12(13.75, true, buf);
    CHECK(strcmp(buf, "01:45 ") == 0,
          "float_time_to_time12 omits suffix when requested");
    float_time_to_time12(NAN, false, buf);
    CHECK(strcmp(buf, "NAN") == 0, "float_time_to_time12 handles NaN");
}

void test_convert_time_and_tm_helpers(void)
{
    Time t = convert_time_hms(0);
    CHECK(t.hours == 0 && t.minutes == 0 && t.seconds == 0,
          "convert_time_hms(0) is 0:0:0");
    t = convert_time_hms(3661);
    CHECK(t.hours == 1 && t.minutes == 1 && t.seconds == 1,
          "convert_time_hms(3661) is 1:1:1");
    t = convert_time_hms(3599);
    CHECK(t.hours == 0 && t.minutes == 59 && t.seconds == 59,
          "convert_time_hms(3599) is 0:59:59");
    t = convert_time_hms(90061);
    CHECK(t.hours == 25 && t.minutes == 1 && t.seconds == 1,
          "convert_time_hms handles more than 24 hours");

    struct tm date = make_tm(2024, 6, 15, 12, 0);
    time_t utime = time_add_min(&date, 90);
    CHECK(utime != (time_t)-1, "time_add_min returns a valid time_t");
    CHECK(date.tm_mday == 15, "time_add_min keeps the day");
    CHECK(date.tm_hour == 13, "time_add_min advances the hour");
    CHECK(date.tm_min == 30, "time_add_min advances the minute");

    date = make_tm(2024, 6, 15, 12, 0);
    time_add_day(&date);
    CHECK(date.tm_year == 124 && date.tm_mon == 5 && date.tm_mday == 16,
          "time_add_day advances the date");
    CHECK(date.tm_hour == 0 && date.tm_min == 0 && date.tm_sec == 0,
          "time_add_day resets the clock to midnight");

    date = make_tm(2024, 6, 15, 12, 0);
    time_sub_day(&date);
    CHECK(date.tm_year == 124 && date.tm_mon == 5 && date.tm_mday == 14,
          "time_sub_day moves the date back");
    CHECK(date.tm_hour == 0 && date.tm_min == 0 && date.tm_sec == 0,
          "time_sub_day resets the clock to midnight");

    struct tm time_part = make_tm(2024, 1, 1, 14, 35);
    time_part.tm_sec = 9;
    struct tm only_date = make_tm(2024, 3, 20, 1, 2);
    only_date.tm_sec = 3;
    set_date_preserve_time(&time_part, &only_date);
    CHECK(time_part.tm_year == 124 && time_part.tm_mon == 2 &&
              time_part.tm_mday == 20,
          "set_date_preserve_time copies the date");
    CHECK(time_part.tm_hour == 14 && time_part.tm_min == 35,
          "set_date_preserve_time preserves hours and minutes");
    CHECK(time_part.tm_sec == 0, "set_date_preserve_time zeroes seconds");
}

void test_time_wrap_and_day_boundaries(void)
{
    int hours = -1;
    int minutes = -1;
    get_float_time_parts(-1.0, &hours, &minutes);
    CHECK(hours == 23 && minutes == 0,
          "negative float hours wrap to the previous day");

    char buf[16];
    float_time_to_time24(23.999, buf);
    CHECK(strcmp(buf, "00:00") == 0,
          "float_time_to_time24 wraps midnight to 00:00");
    float_time_to_time12(12.0, false, buf);
    CHECK(strcmp(buf, "00:00 PM") == 0,
          "float_time_to_time12 formats noon with PM suffix");

    struct tm date = make_tm(2024, 6, 15, 23, 30);
    time_add_min(&date, 60);
    CHECK(date.tm_year == 124 && date.tm_mon == 5 && date.tm_mday == 16,
          "time_add_min rolls over to the next day");
    CHECK(date.tm_hour == 0 && date.tm_min == 30,
          "time_add_min wraps hours at midnight");

    date = make_tm(2024, 12, 31, 15, 45);
    time_add_day(&date);
    CHECK(date.tm_year == 125 && date.tm_mon == 0 && date.tm_mday == 1,
          "time_add_day rolls over to the next year");
    CHECK(date.tm_hour == 0 && date.tm_min == 0 && date.tm_sec == 0,
          "time_add_day zeroes the time across year boundary");

    date = make_tm(2024, 3, 1, 10, 0);
    time_sub_day(&date);
    CHECK(date.tm_year == 124 && date.tm_mon == 1 && date.tm_mday == 29,
          "time_sub_day handles leap-year February");
    CHECK(date.tm_hour == 0 && date.tm_min == 0 && date.tm_sec == 0,
          "time_sub_day zeroes the time across month boundary");
}
