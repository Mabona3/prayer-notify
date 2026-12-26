#include <string.h>
#include <time.h>

#include "logger.h"
#include "option.h"
#include "prayerTimes.h"
#include "state_def.h"
#include "test.h"

extern LogLevel log_level;

static int run_parse(AppContext *app, int argc, char *argv[])
{
    return parse_inputs(app, argc, argv);
}

void test_option_errors_and_valid_args(void)
{
    AppContext app = {0};
    app.sched.prayer_times = create_prayer_times(
        CALCULATION_Jafari, JURISTIC_Shafi, ADJUSTING_MidNight);
    app.sched.prayer_times.time = time(NULL);

    char *missing_level[] = {"prayer-notify", "--log-level"};
    CHECK(run_parse(&app, 2, missing_level) == -1,
          "missing log level value returns -1");
    char *bad_level[] = {"prayer-notify", "--log-level", "Bogus"};
    CHECK(run_parse(&app, 3, bad_level) == -1,
          "unknown log level returns -1");

    char *missing_time[] = {"prayer-notify", "--time"};
    CHECK(run_parse(&app, 2, missing_time) == -1,
          "missing time value returns -1");
    char *bad_time[] = {"prayer-notify", "--time", "not-a-time"};
    CHECK(run_parse(&app, 3, bad_time) == -1,
          "malformed time returns -1");

    char *missing_date[] = {"prayer-notify", "--date"};
    CHECK(run_parse(&app, 2, missing_date) == -1,
          "missing date value returns -1");
    char *bad_date[] = {"prayer-notify", "--date", "not-a-date"};
    CHECK(run_parse(&app, 3, bad_date) == -1,
          "malformed date returns -1");

    char *missing_tz[] = {"prayer-notify", "--timezone"};
    CHECK(run_parse(&app, 2, missing_tz) == -1,
          "missing timezone value returns -1");
    char *bad_tz[] = {"prayer-notify", "--timezone", "abc"};
    CHECK(run_parse(&app, 3, bad_tz) == -1,
          "invalid timezone double returns -1");

    char *missing_lat[] = {"prayer-notify", "--latitude"};
    CHECK(run_parse(&app, 2, missing_lat) == -1,
          "missing latitude value returns -1");
    char *bad_lat[] = {"prayer-notify", "--latitude", "abc"};
    CHECK(run_parse(&app, 3, bad_lat) == -1,
          "invalid latitude double returns -1");

    char *missing_lng[] = {"prayer-notify", "--longitude"};
    CHECK(run_parse(&app, 2, missing_lng) == -1,
          "missing longitude value returns -1");
    char *bad_lng[] = {"prayer-notify", "--longitude", "abc"};
    CHECK(run_parse(&app, 3, bad_lng) == -1,
          "invalid longitude double returns -1");

    char *missing_calc[] = {"prayer-notify", "--calc-method"};
    CHECK(run_parse(&app, 2, missing_calc) == -1,
          "missing calculation method value returns -1");
    char *bad_calc[] = {"prayer-notify", "--calc-method", "Bogus"};
    CHECK(run_parse(&app, 3, bad_calc) == -1,
          "invalid calculation method returns -1");

    char *missing_juristic[] = {"prayer-notify", "--asr-juristic-method"};
    CHECK(run_parse(&app, 2, missing_juristic) == -1,
          "missing juristic method value returns -1");
    char *bad_juristic[] = {"prayer-notify", "--asr-juristic-method",
                            "Bogus"};
    CHECK(run_parse(&app, 3, bad_juristic) == -1,
          "invalid juristic method returns -1");

    char *missing_high_lats[] = {"prayer-notify", "--high-lats-method"};
    CHECK(run_parse(&app, 2, missing_high_lats) == -1,
          "missing high latitude method value returns -1");
    char *bad_high_lats[] = {"prayer-notify", "--high-lats-method", "Bogus"};
    CHECK(run_parse(&app, 3, bad_high_lats) == -1,
          "invalid high latitude method returns -1");

    char *bad_help[] = {"prayer-notify", "--help", "bogus"};
    CHECK(run_parse(&app, 3, bad_help) == -1,
          "unknown help section returns -1");

    char *unknown_option[] = {"prayer-notify", "--unknown"};
    CHECK(run_parse(&app, 2, unknown_option) == 0,
          "unknown option only logs a warning");

    char *valid_args[] = {"prayer-notify",
                          "--timezone",
                          "3.5",
                          "--latitude",
                          "21.4",
                          "--longitude",
                          "39.8",
                          "--calc-method",
                          "Mwl",
                          "--asr-juristic-method",
                          "Hanafi",
                          "--high-lats-method",
                          "AngleBased"};
    CHECK(run_parse(&app, 13, valid_args) == 0,
          "valid numeric and enum options parse");
    CHECK_NEAR(app.sched.prayer_times.timezone, 3.5, 1e-9,
               "timezone option is stored");
    CHECK_NEAR(app.sched.prayer_times.latitude, 21.4, 1e-9,
               "latitude option is stored");
    CHECK_NEAR(app.sched.prayer_times.longitude, 39.8, 1e-9,
               "longitude option is stored");
    CHECK(app.sched.prayer_times.calc_method == CALCULATION_MWL,
          "calculation option is stored");
    CHECK(app.sched.prayer_times.asr_juristic == JURISTIC_Hanafi,
          "juristic option is stored");
    CHECK(app.sched.prayer_times.adjust_high_lats == ADJUSTING_AngleBased,
          "high latitude option is stored");

    char *log_levels[][2] = {
        {"prayer-notify", "Info"}, {"prayer-notify", "Debug"},
        {"prayer-notify", "Warn"}, {"prayer-notify", "Error"},
    };
    LogLevel expected_levels[] = {LOGLEVEL_INFO, LOGLEVEL_DEBUG,
                                  LOGLEVEL_WARN, LOGLEVEL_ERROR};
    for (size_t i = 0; i < sizeof(expected_levels) / sizeof(expected_levels[0]);
         ++i) {
        char *argv[] = {"prayer-notify", "--log-level",
                        log_levels[i][1]};
        CHECK(run_parse(&app, 3, argv) == 0, "valid log level parses");
        CHECK(log_level == expected_levels[i], "log level option is applied");
    }
    set_log_level(LOGLEVEL_ERROR);

    char *date_time_args[] = {"prayer-notify", "--date", "21-06-2024",
                              "--time",        "12:30"};
    CHECK(run_parse(&app, 5, date_time_args) == 0,
          "valid date and time options parse");
    struct tm *date = localtime(&app.sched.prayer_times.time);
    CHECK(date != NULL, "date option produces a valid time");
    if (date != NULL) {
        CHECK(date->tm_year == 124 && date->tm_mon == 5 && date->tm_mday == 21,
              "date option sets the date");
        CHECK(date->tm_hour == 12 && date->tm_min == 30,
              "time option sets the time");
    }
}
