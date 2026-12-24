#include "app.h"

#include <signal.h>

#include "arena.h"
#include "athan.h"
#include "config.h"
#include "jsonReader.h"
#include "logger.h"
#include "notify.h"
#include "option.h"
#include "sched_task.h"
#include "writer.h"

Arena *arena;

int app_init(AppContext *app_context, int argc, char *argv[])
{
    init_logger();
    arena = arena_create(MB(1));
    if (arena == NULL) {
        log_msg(LOGLEVEL_ERROR, "arena_create() failed\n");
        return -1;
    }

    // block all signals
    sigset_t set;
    sigemptyset(&set);

    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGTERM);
    sigaddset(&set, SIGUSR1);

    pthread_sigmask(SIG_BLOCK, &set, NULL);

    app_context->sched.prayer_times = create_prayer_times(
        CALCULATION_Jafari, JURISTIC_Shafi, ADJUSTING_MidNight);

    arena_scratch_push(arena, &app_context->scratch_arena);

    if (read_config(app_context)) {
        arena_scratch_pop(&app_context->scratch_arena);
        return -1;
    }

    app_context->sched.prayer_times.time = time(NULL);

    int parse_status;
    if ((parse_status = parse_inputs(app_context, argc, argv)) != 0) {
        arena_scratch_pop(&app_context->scratch_arena);
        return parse_status;
    }

    app_context->sched.temp_fd = check_temp_file();
    if (app_context->sched.temp_fd < 0) {
        log_msg(LOGLEVEL_ERROR, "Another instance is running\n");
        arena_scratch_pop(&app_context->scratch_arena);
        return 1;
    }

    if (get_icon_file(&app_context->scratch_arena, &app_context->notif.icon)) {
        log_msg(LOGLEVEL_ERROR, "get_icon_file failed!");
        arena_scratch_pop(&app_context->scratch_arena);
        return -1;
    }

    int ret = init_notify(app_context);
    if (ret < 0) {
        arena_scratch_pop(&app_context->scratch_arena);
        return -1;
    }

    ret = sched_init(app_context);
    if (ret < 0) {
        arena_scratch_pop(&app_context->scratch_arena);
        return -1;
    }

    return 0;
}

void app_run(AppContext *app_context)
{
    pthread_join(app_context->notif.thread_id, NULL);
    pthread_join(app_context->sched.thread_id, NULL);
}

void app_quit(AppContext *app_context)
{
    uninit_athan(&app_context->athan);
    close_current_writer(app_context->sched.temp_fd);
    deinit_notify(app_context);
    arena_scratch_pop(&app_context->scratch_arena);
    arena_destroy(arena);
    arena_destroy(app_context->sched.reminder_arena.arena);
}
