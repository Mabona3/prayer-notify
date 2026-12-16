#include "sched_task.h"

#include "jsonReader.h"
#include "logger.h"
#include "notify.h"
#include "reminders.h"
#include "state_def.h"
#include "timeHandle.h"
#include "writer.h"

void *sched_thread(void *args);

int sched_init(AppContext *app_context)
{
    if (pthread_create(&app_context->sched.thread_id, NULL, sched_thread,
                       app_context)) {
        log_msg(LOGLEVEL_ERROR, "sched thread couldn't be created");
        return -1;
    }
    return 0;
}

void *sched_thread(void *args)
{
    AppContext *app_context = (AppContext *)args;
    struct tm times_dates[TIMEID_TimesCount];
    struct tm date;

    Reminder *reminders = NULL;

    int reminder_count = generate_reminders(app_context, &reminders);
    if (reminders == NULL || reminder_count < 0) {
        log_msg(LOGLEVEL_ERROR, "Failed to generate reminder");
        close_notify(&app_context->notif);
        return NULL;
    }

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
        if (reminder_update_times(reminders, reminder_count, times_dates) !=
            0) {
            log_msg(LOGLEVEL_ERROR, "failed to update reminder times failed");
            break;
        }
        app_context->sched.prayer_times.time = time(NULL);
        for (int rem = 0; rem < reminder_count; ++rem) {
            time_t dtime =
                reminders[rem].utime - app_context->sched.prayer_times.time;
            log_msg(LOGLEVEL_DEBUG, "%s: %ld seconds", reminders[rem].name,
                    dtime);
            if (app_context->sched.state != RUNNING_STATE || dtime < 0 ||
                reminders[rem].state == REMINDER_NONE) {
                continue;
            }

            log_msg(LOGLEVEL_DEBUG, "Logging current time %s, %ld",
                    reminders[rem].name, dtime);

            write_current(app_context->sched.temp_fd, reminders, reminder_count,
                          rem);

            siginfo_t info;
            int ret =
                sigtimedwait(&sigs, &info, &(struct timespec){.tv_sec = dtime});
            if (ret < 0) {
                if (errno == EAGAIN) {
                    log_msg(LOGLEVEL_DEBUG, "TIMEDOUT from the sleep");
                    app_context->notif.current_time = rem;
                    send_notification(app_context, reminders);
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
                    rem--;
                    app_context->sched.prayer_times.time = time(NULL);
                    continue;
                } else {
                    app_context->sched.state = EXIT_STATE;
                    log_msg(LOGLEVEL_DEBUG,
                            "Signalled out from the sleep terminating");
                }
                break;
            }

            app_context->sched.prayer_times.time = time(NULL);
            if (app_context->sched.state == EXIT_STATE) break;
            app_context->sched.prayer_times.time = time(NULL);
        }

        switch (app_context->sched.state) {
            case EXIT_STATE: {
                close_notify(&app_context->notif);
                return NULL;
            }
            case RUNNING_STATE: {
                localtime_r(&app_context->sched.prayer_times.time, &date);
                time_add_day(&date);
                app_context->sched.prayer_times.time = mktime(&date);
            } break;
            case RELOAD_STATE: {
                app_context->sched.prayer_times.time = time(NULL);
                if (read_config(app_context) == -1) {
                    app_context->sched.state = EXIT_STATE;
                    break;
                }
                app_context->sched.state = RUNNING_STATE;
            } break;
            default: {
                log_msg(LOGLEVEL_ERROR, "Unknown state");
            }
        }
    }
    close_notify(&app_context->notif);
    return NULL;
}
