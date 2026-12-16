#include "notify.h"

#include <assert.h>
#include <glib.h>
#include <libnotify/notification.h>
#include <pthread.h>
#include <stdio.h>

#include "athan.h"
#include "glib-object.h"
#include "glibconfig.h"
#include "logger.h"
#include "state_def.h"

void *notify_thread(void *args);

static void on_notification_closed(__attribute__((unused))
                                   NotifyNotification *notification,
                                   __attribute__((unused)) gpointer user_data)
{
    Athan_ctx *athan = (Athan_ctx *)user_data;
    log_msg(LOGLEVEL_DEBUG, "Notification closed");
    stop_athan(athan);
}

static void on_notification_action(__attribute__((unused))
                                   NotifyNotification *notification,
                                   char *action, gpointer user_data)
{
    Athan_ctx *athan = (Athan_ctx *)user_data;
    if (strcmp(action, "toggle") == 0) {
        toggle_athan(athan);
    } else if (strcmp(action, "reset") == 0) {
        reset_athan(athan);
    }
}

static gboolean notification_update(gpointer data)
{
    NotificationContext *notif = (NotificationContext *)data;
    log_msg(LOGLEVEL_DEBUG, "invoking the update_show function");

    notify_notification_show(notif->notify, NULL);

    return G_SOURCE_REMOVE;
}

void close_notify(NotificationContext *notif)
{
    g_main_loop_quit(notif->main_loop);
}

int init_notify(AppContext *app_context)
{
    if (!notify_init(NOTIFICATION_NAME)) {
        log_msg(LOGLEVEL_ERROR, "failed to init libnotify");
        return -1;
    }

    app_context->notif.main_loop = g_main_loop_new(NULL, false);
    assert(app_context->notif.main_loop);
    if (!app_context->notif.main_loop) {
        log_msg(LOGLEVEL_ERROR, "error creating main loop");
        return -1;
    }

    app_context->notif.main_context =
        g_main_loop_get_context(app_context->notif.main_loop);
    assert(app_context->notif.main_context);
    if (!app_context->notif.main_context) {
        log_msg(LOGLEVEL_ERROR, "error creating main context");
        return -1;
    }

    app_context->notif.notify =
        notify_notification_new(NOTIFICATION_NAME, NULL, NULL);

    if (!app_context->notif.notify) {
        log_msg(LOGLEVEL_ERROR, "notify notification creation failed");
        return -1;
    }

    notify_notification_add_action(app_context->notif.notify, "toggle",
                                   "toggle", on_notification_action,
                                   &app_context->athan, NULL);
    notify_notification_add_action(app_context->notif.notify, "reset", "reset",
                                   on_notification_action, &app_context->athan,
                                   NULL);
    notify_notification_set_hint(app_context->notif.notify, "resident",
                                 g_variant_new_boolean(TRUE));
    notify_notification_set_timeout(app_context->notif.notify,
                                    NOTIFY_EXPIRES_NEVER);

    if (pthread_create(&app_context->notif.thread_id, NULL, notify_thread,
                       app_context)) {
        log_msg(LOGLEVEL_ERROR, "notify thread creation failed");
        return -1;
    }

    g_signal_connect(app_context->notif.notify, "closed",
                     G_CALLBACK(on_notification_closed),
                     ((void *)&app_context->athan));

    return 0;
}

void send_notification(AppContext *app_context, Reminder *reminders)
{
    log_msg(LOGLEVEL_DEBUG, "Sending notification for %s",
            reminders[app_context->notif.current_time].name);

    while (!g_main_loop_is_running(app_context->notif.main_loop));

    if (reminders[app_context->notif.current_time].state != REMINDER_NONE) {
        notify_notification_update(
            app_context->notif.notify, NOTIFICATION_NAME,
            reminders[app_context->notif.current_time].name,
            app_context->notif.icon);
        g_main_context_invoke(app_context->notif.main_context,
                              notification_update, &app_context->notif);
    }

    if (reminders[app_context->notif.current_time].state == REMINDER_ALL) {
        g_main_context_invoke(app_context->notif.main_context,
                              (GSourceFunc)start_athan, &app_context->athan);
    }
}

void deinit_notify(AppContext *app_context)
{
    log_msg(LOGLEVEL_DEBUG, "destroying notification objects");
    notify_uninit();
    g_clear_object(&app_context->notif.notify);
    g_main_context_unref(app_context->notif.main_context);
    g_main_loop_unref(app_context->notif.main_loop);
}

void *notify_thread(void *args)
{
    AppContext *app_context = (AppContext *)args;
    g_main_loop_run(app_context->notif.main_loop);
    return NULL;
}
