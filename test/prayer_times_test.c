#define _POSIX_C_SOURCE 200809L

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "prayerTimes.h"
#include "test.h"
#include "timeHandle.h"

void test_prayer_times_math_helpers(void)
{
    CHECK_NEAR(fix_angle(0.0), 0.0, 1e-9, "fix_angle keeps 0");
    CHECK_NEAR(fix_angle(370.0), 10.0, 1e-9, "fix_angle wraps above 360");
    CHECK_NEAR(fix_angle(-10.0), 350.0, 1e-9,
               "fix_angle wraps negative angles");
    CHECK_NEAR(fix_angle(720.0), 0.0, 1e-9, "fix_angle wraps full turns");

    CHECK_NEAR(get_julian_date(2000, 1, 1), 2451544.5, 1e-9,
               "Julian date for 2000-01-01");
    CHECK_NEAR(get_julian_date(2024, 6, 21) - get_julian_date(2024, 6, 20),
               1.0, 1e-9, "Julian date advances by one day");

    double portions[TIMEID_TimesCount] = {24, 12, 6, 0, 48, 1, 240};
    day_portion(portions);
    CHECK_NEAR(portions[TIMEID_Fajr], 1.0, 1e-9,
               "day_portion divides Fajr by 24");
    CHECK_NEAR(portions[TIMEID_Sunrise], 0.5, 1e-9,
               "day_portion divides Sunrise by 24");
    CHECK_NEAR(portions[TIMEID_Dhuhr], 0.25, 1e-9,
               "day_portion divides Dhuhr by 24");
    CHECK_NEAR(portions[TIMEID_Asr], 0.0, 1e-9,
               "day_portion keeps zero");
    CHECK_NEAR(portions[TIMEID_Isha], 10.0, 1e-9,
               "day_portion divides large values");

    PrayerTimes p =
        create_prayer_times(CALCULATION_MWL, JURISTIC_Shafi, ADJUSTING_MidNight);
    CHECK(p.calc_method == CALCULATION_MWL, "create_prayer_times sets method");
    CHECK(p.asr_juristic == JURISTIC_Shafi,
          "create_prayer_times sets juristic method");
    CHECK(p.adjust_high_lats == ADJUSTING_MidNight,
          "create_prayer_times sets high latitude method");
    for (int i = 0; i < TIMEID_TimesCount; ++i) {
        CHECK(p.alterations[i] == 0, "create_prayer_times zeroes alterations");
    }

    p.adjust_high_lats = ADJUSTING_MidNight;
    CHECK_NEAR(night_portion(&p, 18.0), 0.5, 1e-9,
               "night_portion MidNight is 1/2");
    p.adjust_high_lats = ADJUSTING_OneSeventh;
    CHECK_NEAR(night_portion(&p, 18.0), 1.0 / 7.0, 1e-9,
               "night_portion OneSeventh is 1/7");
    p.adjust_high_lats = ADJUSTING_AngleBased;
    CHECK_NEAR(night_portion(&p, 18.0), 0.3, 1e-9,
               "night_portion AngleBased is angle/60");
    p.adjust_high_lats = ADJUSTING_None;
    CHECK_NEAR(night_portion(&p, 18.0), 0.0, 1e-9,
               "night_portion None is 0");
    p.adjust_high_lats = (AdjustingMethod)99;
    CHECK_NEAR(night_portion(&p, 18.0), 0.0, 1e-9,
               "night_portion invalid method returns 0");

    PrayerTimes *heap = create_new_prayer_times(
        CALCULATION_Egypt, JURISTIC_Hanafi, ADJUSTING_None);
    CHECK(heap != NULL, "create_new_prayer_times returns memory");
    CHECK(heap->calc_method == CALCULATION_Egypt &&
              heap->asr_juristic == JURISTIC_Hanafi &&
              heap->adjust_high_lats == ADJUSTING_None,
          "create_new_prayer_times initializes fields");
    free_prayer_times(heap);

    Position sun = sun_position(get_julian_date(2024, 3, 20));
    CHECK(fabs(sun.lng) < 1.0, "sun declination near equinox is near zero");
    CHECK(fabs(sun.lat) < 0.5, "equation of time is small near equinox");
}

void test_prayer_times_calculation(void)
{
    PrayerTimes p =
        create_prayer_times(CALCULATION_Makkah, JURISTIC_Shafi, ADJUSTING_None);
    double times[TIMEID_TimesCount];
    double latitude = 21.4225;
    double longitude = 39.8262;
    double timezone = 3.0;

    get_prayer_times_date(&p, 2024, 3, 20, latitude, longitude, timezone,
                          times);

    for (int i = 0; i < TIMEID_TimesCount; ++i) {
        CHECK(!isnan(times[i]), "calculated prayer time is not NaN");
        CHECK(times[i] >= 0.0 && times[i] < 24.0,
              "calculated prayer time is within a day");
    }
    CHECK(times[TIMEID_Fajr] < times[TIMEID_Sunrise],
          "Fajr is before Sunrise");
    CHECK(times[TIMEID_Sunrise] < times[TIMEID_Dhuhr],
          "Sunrise is before Dhuhr");
    CHECK(times[TIMEID_Dhuhr] < times[TIMEID_Asr], "Dhuhr is before Asr");
    CHECK(times[TIMEID_Asr] < times[TIMEID_Sunset], "Asr is before Sunset");
    CHECK(times[TIMEID_Sunset] <= times[TIMEID_Maghrib],
          "Maghrib is at or after Sunset");
    CHECK(times[TIMEID_Maghrib] < times[TIMEID_Isha],
          "Maghrib is before Isha");
    CHECK(times[TIMEID_Dhuhr] > 11.5 && times[TIMEID_Dhuhr] < 13.5,
          "Makkah Dhuhr is around solar noon");

    PrayerTimes shafi =
        create_prayer_times(CALCULATION_MWL, JURISTIC_Shafi, ADJUSTING_None);
    PrayerTimes hanafi =
        create_prayer_times(CALCULATION_MWL, JURISTIC_Hanafi, ADJUSTING_None);
    double shafi_times[TIMEID_TimesCount];
    double hanafi_times[TIMEID_TimesCount];
    get_prayer_times_date(&shafi, 2024, 6, 21, 30.0444, 31.2357, 2.0,
                          shafi_times);
    get_prayer_times_date(&hanafi, 2024, 6, 21, 30.0444, 31.2357, 2.0,
                          hanafi_times);
    CHECK(hanafi_times[TIMEID_Asr] > shafi_times[TIMEID_Asr],
          "Hanafi Asr is later than Shafi Asr");

    PrayerTimes custom =
        create_prayer_times(CALCULATION_MWL, JURISTIC_Shafi, ADJUSTING_None);
    custom.timezone = 2.0;
    custom.longitude = 15.0;
    custom.alterations[TIMEID_Fajr] = 30;
    double adjusted[TIMEID_TimesCount] = {5, 6, 12, 13, 18, 18, 18};
    adjust_times(&custom, adjusted);
    CHECK_NEAR(adjusted[TIMEID_Fajr], 6.5, 1e-9,
               "adjust_times applies timezone and Fajr alteration");
    CHECK_NEAR(adjusted[TIMEID_Dhuhr], 13.0, 1e-9,
               "adjust_times shifts Dhuhr by timezone and longitude");
    CHECK_NEAR(adjusted[TIMEID_Maghrib], 19.0, 1e-9,
               "adjust_times sets Maghrib from Sunset when configured in minutes");

    PrayerTimes alteration_test =
        create_prayer_times(CALCULATION_MWL, JURISTIC_Shafi, ADJUSTING_None);
    CHECK(set_alteration(&alteration_test, TIMEID_Fajr, 30) == 0,
          "set_alteration accepts a valid alteration value");
    CHECK(alteration_test.alterations[TIMEID_Fajr] == 30,
          "set_alteration stores a valid alteration value");
    CHECK(set_alteration(&alteration_test, TIMEID_Fajr, -1) == 1,
          "set_alteration rejects negative alterations");
    CHECK(set_alteration(&alteration_test, TIMEID_Fajr, 60 * 24) == 1,
          "set_alteration rejects alterations of a full day or more");
    CHECK(set_alteration(&alteration_test, (TimeID)-1, 30) == 1,
          "set_alteration rejects invalid prayer ids");
    CHECK(set_alteration(&alteration_test, TIMEID_TimesCount, 30) == 1,
          "set_alteration rejects an out-of-range prayer id");
    CHECK(set_alteration(NULL, TIMEID_Fajr, 30) == 1,
          "set_alteration rejects a NULL prayer times pointer");
    CHECK(alteration_test.alterations[TIMEID_Fajr] == 30,
          "rejected alterations leave the existing value unchanged");
}

void test_prayer_times_custom_and_high_latitude(void)
{
    double latitude = 30.0444;
    double longitude = 31.2357;
    double timezone = 2.0;
    PrayerTimes custom =
        create_prayer_times(CALCULATION_Custom, JURISTIC_Shafi, ADJUSTING_None);
    double base[TIMEID_TimesCount];
    double times[TIMEID_TimesCount];
    get_prayer_times_date(&custom, 2024, 6, 21, latitude, longitude, timezone,
                          base);

    set_fajr_angle(12.0);
    get_prayer_times_date(&custom, 2024, 6, 21, latitude, longitude, timezone,
                          times);
    CHECK(times[TIMEID_Fajr] > base[TIMEID_Fajr],
          "smaller Fajr angle moves Fajr later");
    CHECK_NEAR(times[TIMEID_Dhuhr], base[TIMEID_Dhuhr], 1e-9,
               "changing Fajr angle leaves Dhuhr unchanged");

    set_maghrib_minutes(10.0);
    get_prayer_times_date(&custom, 2024, 6, 21, latitude, longitude, timezone,
                          times);
    CHECK_NEAR(times[TIMEID_Maghrib] - times[TIMEID_Sunset], 10.0 / 60.0,
               1e-9, "set_maghrib_minutes uses minutes after Sunset");

    set_isha_minutes(90.0);
    get_prayer_times_date(&custom, 2024, 6, 21, latitude, longitude, timezone,
                          times);
    CHECK_NEAR(times[TIMEID_Isha] - times[TIMEID_Maghrib], 90.0 / 60.0, 1e-9,
               "set_isha_minutes uses minutes after Maghrib");

    set_maghrib_angle(5.0);
    set_isha_angle(12.0);
    get_prayer_times_date(&custom, 2024, 6, 21, latitude, longitude, timezone,
                          times);
    for (int i = 0; i < TIMEID_TimesCount; ++i) {
        CHECK(isfinite(times[i]) && times[i] >= 0.0 && times[i] < 24.0,
              "custom angle methods produce valid times");
    }
    CHECK(times[TIMEID_Maghrib] > times[TIMEID_Sunset],
          "Maghrib angle places Maghrib after Sunset");

    AdjustingMethod methods[] = {ADJUSTING_MidNight, ADJUSTING_OneSeventh,
                                 ADJUSTING_AngleBased};
    for (size_t i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i) {
        PrayerTimes high = create_prayer_times(
            CALCULATION_MWL, JURISTIC_Shafi, methods[i]);
        double high_times[TIMEID_TimesCount];
        get_prayer_times_date(&high, 2024, 6, 21, 60.0, 25.0, 3.0,
                              high_times);
        for (int j = 0; j < TIMEID_TimesCount; ++j) {
            CHECK(isfinite(high_times[j]),
                  "high latitude adjustment produces finite times");
            CHECK(high_times[j] >= 0.0 && high_times[j] < 24.0,
                  "high latitude adjusted time is within the current day");
        }
        CHECK(high_times[TIMEID_Maghrib] >= high_times[TIMEID_Sunset],
              "high latitude Maghrib is at or after Sunset");
        CHECK(time_diff(high_times[TIMEID_Maghrib], high_times[TIMEID_Isha]) >
                  0.0,
              "high latitude Isha is after Maghrib before wrapping");
    }
}

void test_prayer_times_time_helpers(void)
{
    const char *old_tz = getenv("TZ");
    char saved_tz[128] = {0};
    int had_tz = old_tz != NULL;
    if (had_tz) snprintf(saved_tz, sizeof(saved_tz), "%s", old_tz);

    setenv("TZ", "UTC", 1);
    tzset();

    CHECK_NEAR(get_effective_timezone_date(2024, 6, 21), 0.0, 1e-9,
               "UTC timezone offset for a date is zero");
    struct tm date = make_tm(2024, 6, 21, 12, 0);
    time_t local_time = mktime(&date);
    CHECK(local_time != (time_t)-1, "test date converts to time_t");
    CHECK_NEAR(get_effective_timezone_time(local_time), 0.0, 1e-9,
               "UTC timezone offset for a timestamp is zero");

    PrayerTimes by_time =
        create_prayer_times(CALCULATION_MWL, JURISTIC_Shafi, ADJUSTING_None);
    by_time.time = local_time;
    double times_t[TIMEID_TimesCount];
    get_prayer_times_time(&by_time, 30.0444, 31.2357, 2.0, times_t);

    PrayerTimes by_date =
        create_prayer_times(CALCULATION_MWL, JURISTIC_Shafi, ADJUSTING_None);
    double times_d[TIMEID_TimesCount];
    get_prayer_times_date(&by_date, 2024, 6, 21, 30.0444, 31.2357, 2.0,
                          times_d);

    for (int i = 0; i < TIMEID_TimesCount; ++i) {
        CHECK_NEAR(times_t[i], times_d[i], 1e-9,
                   "get_prayer_times_time matches get_prayer_times_date");
    }

    if (had_tz) {
        setenv("TZ", saved_tz, 1);
    } else {
        unsetenv("TZ");
    }
    tzset();
}
