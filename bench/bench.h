#ifndef BENCH_H
#define BENCH_H

/* Run a benchmark function, auto-calibrate iterations, and print results. */
void bench_run(const char *name, void (*fn)(void));
int bench_ensure_temp_dir(void);

int bench_config_setup(void);
void bench_config_teardown(void);
void bench_read_config(void);

int bench_writer_setup(void);
void bench_writer_teardown(void);
void bench_write_current(void);

int bench_reminders_setup(void);
void bench_reminders_teardown(void);
void bench_generate_reminders(void);
void bench_reminder_update_times(void);

void bench_prayer_times_setup(void);
void bench_sun_position(void);
void bench_prayer_time_normal(void);
void bench_prayer_time_high_lat_midnight(void);
void bench_prayer_time_high_lat_angle(void);
void bench_get_prayer_times_time(void);
void bench_adjust_times_high_lat(void);

void bench_time_setup(void);
void bench_update_times(void);
void bench_get_effective_timezone_time(void);
void bench_get_effective_timezone_date(void);
void bench_float_time_parts(void);
void bench_float_time_to_time24(void);

#endif  // BENCH_H
