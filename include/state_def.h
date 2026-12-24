#ifndef STATE_DEF_H
#define STATE_DEF_H

#include <assert.h>
#include <glib.h>
#include <libnotify/notification.h>

#include "arena.h"
#include "athan.h"
#include "prayerTimes.h"

typedef enum {
    REMINDER_NONE,  // no notification or sound
    REMINDER_MUTE,  // no sound only
    REMINDER_ALL,   // sound and notification
    REMINDER_COUNT,
} ReminderState;

static_assert(REMINDER_COUNT == 3, "refactor reminder count");

static const char *reminder_state_names[REMINDER_COUNT] = {
    [REMINDER_NONE] = "disabled",  // no notification or sound
    [REMINDER_MUTE] = "mute",      // no sound only
    [REMINDER_ALL] = "enabled",    // sound and notification
};

typedef struct {
    TimeID base;
    int offset;
} Reminder_time;

// TODO: use the path in creating the ma_sound
// athan is null if it is mute
typedef struct {
    char *name;
    char *path;
    Reminder_time time;
    ReminderState state;
    time_t utime;
    struct tm stime;
} Reminder;

typedef struct {
    char *icon;
    pthread_t thread_id;
    TimeID current_time;
    GMainLoop *main_loop;
    GMainContext *main_context;
    NotifyNotification *notify;
} NotificationContext;

typedef enum {
    EXIT_STATE,
    RUNNING_STATE,
    RELOAD_STATE,
} AppState;

typedef struct {
    ScratchArena reminder_arena;
    pthread_t thread_id;
    PrayerTimes prayer_times;
    int reminder_count;
    Reminder *reminder;
    int temp_fd;
    AppState state;
} SchedContext;

typedef struct {
    NotificationContext notif;
    SchedContext sched;
    ScratchArena scratch_arena;
    Athan_ctx athan;
} AppContext;

#endif  // STATE_DEF_H
