#include "bench.h"

#include <time.h>

#include "prayerTimes.h"

static PrayerTimes normal_times;
static PrayerTimes high_lat_midnight;
static PrayerTimes high_lat_angle;
static PrayerTimes time_based;
static double output[TIMEID_TimesCount];

void bench_prayer_times_setup(void)
{
    normal_times =
        create_prayer_times(CALCULATION_MWL, JURISTIC_Shafi, ADJUSTING_None);
    normal_times.latitude = 30.0444;
    normal_times.longitude = 31.2357;
    normal_times.timezone = 2.0;

    high_lat_midnight = create_prayer_times(CALCULATION_MWL, JURISTIC_Shafi,
                                            ADJUSTING_MidNight);
    high_lat_midnight.latitude = 60.0;
    high_lat_midnight.longitude = 25.0;
    high_lat_midnight.timezone = 3.0;

    high_lat_angle = create_prayer_times(CALCULATION_MWL, JURISTIC_Shafi,
                                         ADJUSTING_AngleBased);
    high_lat_angle.latitude = 60.0;
    high_lat_angle.longitude = 25.0;
    high_lat_angle.timezone = 3.0;

    time_based =
        create_prayer_times(CALCULATION_MWL, JURISTIC_Shafi, ADJUSTING_None);
    time_based.time = time(NULL);

    /* Populate julian_date and other fields used by adjust_times(). */
    get_prayer_times_date(&high_lat_angle, 2024, 6, 21, 60.0, 25.0, 3.0,
                          output);
}

void bench_sun_position(void)
{
    Position position = sun_position(2460482.5);
    (void)position;
}

void bench_prayer_time_normal(void)
{
    get_prayer_times_date(&normal_times, 2024, 6, 21, 30.0444, 31.2357, 2.0,
                          output);
}

void bench_prayer_time_high_lat_midnight(void)
{
    get_prayer_times_date(&high_lat_midnight, 2024, 6, 21, 60.0, 25.0, 3.0,
                          output);
}

void bench_prayer_time_high_lat_angle(void)
{
    get_prayer_times_date(&high_lat_angle, 2024, 6, 21, 60.0, 25.0, 3.0,
                          output);
}

void bench_get_prayer_times_time(void)
{
    get_prayer_times_time(&time_based, 30.0444, 31.2357, 2.0, output);
}

void bench_adjust_times_high_lat(void)
{
    double times[TIMEID_TimesCount] = {2.0, 3.9, 13.3, 18.1,
                                       22.8, 22.8, 25.3};
    adjust_times(&high_lat_angle, times);
}
