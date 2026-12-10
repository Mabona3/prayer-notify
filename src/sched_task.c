#include "sched_task.h"

#include "jsonReader.h"
#include "logger.h"
#include "notify.h"
#include "state_def.h"
#include "timeHandle.h"
#include "writer.h"

void *sched_thread(void *args);

int sched_init(AppContext *app_context)
{
    if (pthread_create(&app_context->sched.thread_id, NULL, sched_thread,
                       app_context)) {
        log_msg(LOGLEVEL_ERROR, "sched thread couldn't be created");
        return 1;
    }
    return 0;
}

void *sched_thread(void *args)
{
    AppContext *app_context = (AppContext *)args;
    struct tm times_dates[TIMEID_TimesCount];
    struct tm *date;

    Reminder *reminders = NULL;

    // TODO: fix this
    int reminder_count = generate_reminders(app_context, &reminders);
    // int reminder_count = TIMEID_TimesCount;

    if (reminders == NULL) {
        app_context->sched.state = EXIT_STATE;
    } else {
        app_context->sched.state = RUNNING_STATE;
    }

    sigset_t sigs;
    sigemptyset(&sigs);
    sigaddset(&sigs, SIGINT);
    sigaddset(&sigs, SIGTERM);
    sigaddset(&sigs, SIGUSR1);

    while (app_context->sched.state) {
        update_times(&app_context->sched.prayer_times, times_dates);
        app_context->sched.prayer_times.time = time(NULL);
        for (int current_time = 0; current_time < reminder_count;
             ++current_time) {
            time_t dtime = mktime(&times_dates[current_time]) -
                           app_context->sched.prayer_times.time;
            log_msg(LOGLEVEL_DEBUG, "%s: %ld seconds", TimeName[current_time],
                    dtime);
            if (app_context->sched.state == RUNNING_STATE && dtime > 0) {
                log_msg(LOGLEVEL_DEBUG, "Logging current time %s, %ld",
                        TimeName[current_time], dtime);

                write_current(app_context->sched.temp_fd, times_dates,
                              TimeName[current_time]);

                siginfo_t info;
                int ret = sigtimedwait(&sigs, &info,
                                       &(struct timespec){.tv_sec = dtime});
                if (ret < 0) {
                    if (errno == EAGAIN) {
                        log_msg(LOGLEVEL_DEBUG, "TIMEDOUT from the sleep");
                        app_context->notif.current_time = current_time;
                        send_notification(app_context);
                    } else {
                        app_context->sched.state = EXIT_STATE;
                        log_msg(LOGLEVEL_ERROR, "sigtimedwait error");
                    }
                } else {
                    // TODO: handle reloads
                    if (ret == SIGUSR1) {
                        // app_context->sched.state = RELOAD_STATE;
                        // log_msg(LOGLEVEL_DEBUG,
                        //         "Signalled out from the sleep reloading");

                        app_context->sched.state = RUNNING_STATE;
                        log_msg(LOGLEVEL_DEBUG,
                                "Signalled out from the to reload but reload "
                                "is not working continuing");
                        current_time--;
                        continue;
                    } else {
                        app_context->sched.state = EXIT_STATE;
                        log_msg(LOGLEVEL_DEBUG,
                                "Signalled out from the sleep terminating");
                    }
                    break;
                }

                app_context->sched.prayer_times.time = time(NULL);
            }
            if (app_context->sched.state == EXIT_STATE) break;
            app_context->sched.prayer_times.time = time(NULL);
        }

        // TODO: fix reminder reloads
        if (app_context->sched.state == RELOAD_STATE) {
            app_context->sched.prayer_times.time = time(NULL);
            if (read_config(app_context) == -1) {
                app_context->sched.state = EXIT_STATE;
                break;
            }
            app_context->sched.state = RUNNING_STATE;
        } else if (app_context->sched.state == EXIT_STATE) {
            break;
        } else {
            date = localtime(&app_context->sched.prayer_times.time);
            time_add_day(date);

            app_context->sched.prayer_times.time = mktime(date);
        }
    }

    close_notify(&app_context->notif);
    return NULL;
}
