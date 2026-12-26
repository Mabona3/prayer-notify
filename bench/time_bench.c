#include "bench.h"

#include <time.h>

#include "prayerTimes.h"
#include "timeHandle.h"

static PrayerTimes prayer_times;
static struct tm times_dates[TIMEID_TimesCount];
static time_t fixed_time;

void bench_time_setup(void)
{
    prayer_times =
        create_prayer_times(CALCULATION_MWL, JURISTIC_Shafi, ADJUSTING_None);
    prayer_times.latitude = 30.0444;
    prayer_times.longitude = 31.2357;
    prayer_times.timezone = 2.0;
    fixed_time = time(NULL);
    prayer_times.time = fixed_time;
}

void bench_update_times(void)
{
    update_times(&prayer_times, times_dates);
}

void bench_get_effective_timezone_time(void)
{
    (void)get_effective_timezone_time(fixed_time);
}

void bench_get_effective_timezone_date(void)
{
    (void)get_effective_timezone_date(2024, 6, 21);
}

void bench_float_time_parts(void)
{
    int hours = 0;
    int minutes = 0;
    get_float_time_parts(13.4567, &hours, &minutes);
}

void bench_float_time_to_time24(void)
{
    char buffer[16];
    float_time_to_time24(13.4567, buffer);
}
