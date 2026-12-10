#include "jsonReader.h"

#include <assert.h>
#include <cjson/cJSON.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arena.h"
#include "config.h"
#include "logger.h"
#include "prayerTimes.h"
#include "reminders.h"
#include "state_def.h"

#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))

#define JSON_RETURN_WITH_ERROR(json, file) \
    do {                                   \
        cJSON_Delete(json);                \
        fclose(file);                      \
        return -1;                         \
    } while (0)

// PrayerTimes is the struct type that holds the data
// json is the cJson struct that holds the json file data
// location is the field in PrayerTimes struct that should be retrieved
// tmp is a tmp cJson that holds the retrieved from the cjson.
// name is the name of the field that should be retrieved from the struct
#define JSON_RETRIEVE_DOUBLE(jsondata, json, location, tmp, name) \
    do {                                                          \
        (jsondata)->location = NAN;                               \
        tmp = cJSON_GetObjectItemCaseSensitive(json, name);       \
        if (cJSON_IsNumber(tmp)) {                                \
            (jsondata)->location = tmp->valuedouble;              \
        } else {                                                  \
            log_msg(LOGLEVEL_ERROR, "parsing '%s' failed", name); \
            JSON_RETURN_WITH_ERROR(json, file);                   \
        }                                                         \
        log_msg(LOGLEVEL_DEBUG, "%s option is set to %lf", name,  \
                (jsondata)->location);                            \
    } while (0)

// PrayerTimes is the struct type that holds the data
// json is the cJson struct that holds the json file data
// location is the field in PrayerTimes struct that should be retrieved
// tmp is a tmp cJson that holds the retrieved from the cjson.
// arr is an array that holds the string that should compared to find the enum
// name is the name of the field that should be retrieved from the struct
#define JSON_RETRIEVE_ENUM_ARRAY(jsondata, json, location, tmp, arr, type,   \
                                 name)                                       \
    do {                                                                     \
        tmp = cJSON_GetObjectItemCaseSensitive(json, name);                  \
        jsondata->location = (type)ARRAY_SIZE(arr);                          \
        if (cJSON_IsString(tmp)) {                                           \
            for (unsigned int i = 0; i < ARRAY_SIZE(arr); ++i) {             \
                if (strcmp(arr[i], tmp->valuestring) == 0) {                 \
                    jsondata->location = (type)i;                            \
                    break;                                                   \
                }                                                            \
            }                                                                \
            if ((jsondata)->location == (type)ARRAY_SIZE(arr)) {             \
                log_msg(LOGLEVEL_ERROR,                                      \
                        "Error parsing config file '%s': Invalid value\n",   \
                        name);                                               \
                JSON_RETURN_WITH_ERROR(json, file);                          \
            }                                                                \
        } else {                                                             \
            log_msg(LOGLEVEL_ERROR,                                          \
                    "Error parsing config file '%s': Invalid type\n", name); \
            JSON_RETURN_WITH_ERROR(json, file);                              \
        }                                                                    \
    } while (0)

static inline int json_retrieve_enum_array(const cJSON *json, const char **arr,
                                           const int n, const char *name)
{
    cJSON *tmp = cJSON_GetObjectItemCaseSensitive(json, name);
    if (!cJSON_IsString(tmp)) {
        log_msg(LOGLEVEL_ERROR,
                "Error parsing config file '%s': Invalid type\n", name);
        return -1;
    }

    for (int i = 0; i < n; ++i) {
        if (strcmp(arr[i], tmp->valuestring) == 0) {
            return i;
        }
    }

    return -1;
}

// Construct the config to carry the default config based on the
// PrayerTimes. the config_file is assumed to be in .config and has a
// parent dir that could be not found so when failing the parent dir
// will be created and then the file will be created
static int build_default_config(PrayerTimes *data, const char *config_file);
static char *read_file(FILE *file, ScratchArena *scratch);
static inline int json_retrieve_double(cJSON *json, double *data,
                                       const char *name);
static inline int json_retrieve_int(cJSON *json, int *data, const char *name);
cJSON *parse_config(FILE *file, ScratchArena *scratch);
static int fill_alteration(cJSON *json, PrayerTimes *prayerTimes);
static int fill_prayer_times(cJSON *json, PrayerTimes *prayerTimes);
static int fill_athan_times(cJSON *json, AppContext *app_context);
static int validate_time_value(const char *time_value, Reminder_time *time);

int read_config(AppContext *app_context)
{
    assert(app_context);
    if (app_context == NULL) {
        return -1;
    }

    FILE *file;
    char *config_file;

    ScratchArena file_scratch;

    arena_scratch_push(&file_scratch);
    if (get_config_file(&file_scratch, &config_file)) {
        log_msg(LOGLEVEL_ERROR, "Error getting the config file.\n");
        return -1;
    }

    if (!(file = fopen(config_file, "r"))) {
        int ret =
            build_default_config(&app_context->sched.prayer_times, config_file);
        return (ret != 0) ? -1 : 0;
    }

    cJSON *json = parse_config(file, &file_scratch);
    arena_scratch_pop(&file_scratch);
    if (json == NULL) {
        return -1;
    }

    fill_prayer_times(json, &app_context->sched.prayer_times);
    fill_alteration(json, &app_context->sched.prayer_times);
    fill_athan_times(json, app_context);

    // delete the JSON object
    cJSON_Delete(json);
    fclose(file);
    return 0;
}

int generate_reminders(AppContext *app_context, Reminder **reminders)
{
    int reminder_count = TIMEID_TimesCount;
    *reminders = arena_push(&app_context->scratch_arena,
                            reminder_count * sizeof(Reminder));

    for (TimeID id = TIMEID_Fajr; id < TIMEID_TimesCount; ++id) {
        (*reminders)[id] =
            (Reminder){.name = (char *)TimeName[id],
                       .state = (id != TIMEID_Sunset && id != TIMEID_Sunrise)
                                    ? REMINDER_ALL
                                    : REMINDER_NONE,
                       .time = {
                           .base = id,
                           .offset = 0,
                       }};
    }

    for (int i = 0; i < app_context->sched.reminder_count; ++i) {
        for (int j = 0; j < reminder_count; ++j) {
            if (reminder_time_equivalent(
                    &(*reminders)[j].time,
                    &app_context->sched.reminder[i].time)) {
                (*reminders)[j] = app_context->sched.reminder[i];
                continue;
            }
        }
        ++reminder_count;
        arena_push(&app_context->scratch_arena, sizeof(Reminder));
    }

    return reminder_count;
}

int fill_alteration(cJSON *json, PrayerTimes *prayerTimes)
{
    assert(json);
    assert(prayerTimes);
    if (json == NULL || prayerTimes == NULL) {
        log_msg(LOGLEVEL_ERROR, "null args");
        return 1;
    }

    cJSON *tmp = cJSON_GetObjectItemCaseSensitive(json, "alteration");
    for (TimeID id = TIMEID_Fajr; id < TIMEID_TimesCount; ++id) {
        json_retrieve_int(tmp, &prayerTimes->alterations[id], TimeName[id]);
    }

    return 0;
}

int fill_prayer_times(cJSON *json, PrayerTimes *prayerTimes)
{
    cJSON *tmp = cJSON_GetObjectItemCaseSensitive(json, "prayer");

    if ((int)(prayerTimes->asr_juristic = json_retrieve_enum_array(
                  tmp, Juristic, ARRAY_SIZE(Juristic), "Juristic")) == -1) {
        return -1;
    }

    if ((int)(prayerTimes->calc_method = json_retrieve_enum_array(
                  tmp, Calculation, ARRAY_SIZE(Calculation), "Calculation")) ==
        -1) {
        return -1;
    }

    if ((int)(prayerTimes->adjust_high_lats = json_retrieve_enum_array(
                  tmp, Adjusting, ARRAY_SIZE(Adjusting), "Adjusting")) == -1) {
        return -1;
    }

    // if (strcmp(Calculation[prayerTimes->calc_method], "Custom") == 0) {
    //     MethodConfig methodConfig = {0};
    //     if (json_retrieve_double(json, &methodConfig.fajr_angle,
    //                              "fajr_angle")) {
    //         log_msg(LOGLEVEL_ERROR, "Failed to parse 'fajr_angle'");
    //         JSON_RETURN_WITH_ERROR(json, file);
    //     }
    //
    //     set_fajr_angle(methodConfig.fajr_angle);
    //     JSON_RETRIEVE_DOUBLE(&methodConfig, json, isha_value, tmp,
    //                          "isha_angle");
    //     if (methodConfig.isha_value != 0) {
    //         set_isha_angle(methodConfig.isha_value);
    //     } else {
    //         JSON_RETRIEVE_DOUBLE(&methodConfig, json, isha_value, tmp,
    //                              "isha_minutes");
    //         set_isha_minutes(methodConfig.isha_value);
    //     }
    //     JSON_RETRIEVE_DOUBLE(&methodConfig, json, maghrib_value, tmp,
    //                          "maghrib_angle");
    //     if (methodConfig.maghrib_value != 0) {
    //         set_maghrib_angle(methodConfig.maghrib_value);
    //     } else {
    //         JSON_RETRIEVE_DOUBLE(&methodConfig, json, maghrib_value, tmp,
    //                              "maghrib_minutes");
    //         set_isha_minutes(methodConfig.isha_value);
    //     }
    // }

    if (json_retrieve_double(tmp, &prayerTimes->longitude, "lng") != 0) {
        return -1;
    }

    if (json_retrieve_double(tmp, &prayerTimes->latitude, "lat") != 0) {
        return -1;
    }

    if (prayerTimes->longitude > 180.0 || prayerTimes->longitude < -180.0) {
        log_msg(LOGLEVEL_ERROR, "Invalid longitude");
        return -1;
    }

    if (prayerTimes->latitude > 90.0 || prayerTimes->latitude < -90.0) {
        log_msg(LOGLEVEL_ERROR, "Invalid latitude");
        return -1;
    }

    return 0;
}

int fill_athan_times(cJSON *json, AppContext *app_context)
{
    cJSON *arr = cJSON_GetObjectItemCaseSensitive(json, "reminders");
    if (arr == NULL || !cJSON_IsArray(arr)) {
        log_msg(LOGLEVEL_ERROR, "Invalid type for 'reminders': expected array");
        return -1;
    }

    int arr_size = cJSON_GetArraySize(arr);

    app_context->sched.reminder =
        arena_push(&app_context->scratch_arena, sizeof(Reminder) * arr_size);

    for (int i = 0; i < arr_size; ++i) {
        app_context->sched.reminder[app_context->sched.reminder_count] =
            (Reminder){0};
        cJSON *item = cJSON_GetArrayItem(arr, i);
        assert(item);
        if (item == NULL) {
            log_msg(LOGLEVEL_ERROR, "failed to parse index %d in the reminder",
                    i);
            continue;
        }
        cJSON *time_value = cJSON_GetObjectItemCaseSensitive(item, "time");
        if (time_value != NULL && cJSON_IsString(time_value)) {
            if (validate_time_value(
                    time_value->valuestring,
                    &app_context->sched
                         .reminder[app_context->sched.reminder_count]
                         .time) != 0) {
                log_msg(LOGLEVEL_ERROR, "Invalid time value %s",
                        time_value->valuestring);
                continue;
            }
        } else {
            log_msg(LOGLEVEL_ERROR,
                    "failed to retrieve reminder time index %d falling to time "
                    "value",
                    i);
        }
        ++app_context->sched.reminder_count;

        cJSON *name_value = cJSON_GetObjectItemCaseSensitive(item, "name");
        if (name_value != NULL) {
            int name_len = strlen(name_value->valuestring);
            app_context->sched.reminder[app_context->sched.reminder_count - 1]
                .name = arena_push(&app_context->scratch_arena, name_len);
            snprintf(app_context->sched
                         .reminder[app_context->sched.reminder_count - 1]
                         .name,
                     name_len + 1, "%s", name_value->valuestring);

        } else {
            log_msg(
                LOGLEVEL_ERROR,
                "failed to retrieve reminder name index %d falling 'Custom'",
                i);
            app_context->sched.reminder[app_context->sched.reminder_count - 1]
                .name = "Custom";
        }
        log_msg(
            LOGLEVEL_DEBUG, "Added reminder %s: base : %s, offset: %d",
            app_context->sched.reminder[app_context->sched.reminder_count - 1]
                .name,
            app_context->sched.reminder[app_context->sched.reminder_count - 1]
                        .time.base < TIMEID_TimesCount
                ? TimeName[app_context->sched
                               .reminder[app_context->sched.reminder_count - 1]
                               .time.base]
                : "All",
            app_context->sched.reminder[app_context->sched.reminder_count - 1]
                .time.offset);
    }

    return 0;
}

int validate_time_value(const char *time_value, Reminder_time *time)
{
    time->base = TIMEID_TimesCount + 1;
    time->offset = 0;
    int len = strlen(time_value);
    if (len == 0) {
        return -1;
    }

    for (; time_value[len - 1] == ' ' && len > 0; --len);
    for (; time_value[0] == ' ' && len > 0; --len, ++time_value);

    for (TimeID i = 0; i < TIMEID_TimesCount; ++i) {
        int n = strlen(TimeName[i]);
        if (n > len) {
            continue;
        }
        if (strncmp(TimeName[i], time_value, n) == 0) {
            time->base = i;
            time_value += n;
            len -= n;
        }
    }

    if (time->base == TIMEID_TimesCount + 1) {
        if (strncmp("all", time_value, sizeof("all") - 1) != 0) {
            return -1;
        }

        time_value += sizeof("all") - 1;
        len -= sizeof("all") - 1;
        time->base = TIMEID_TimesCount;
    }

    // trimming right
    for (; time_value[0] == ' ' && len > 0; --len, ++time_value);
    if (len == 0) {
        time->offset = 0;
        return 0;
    }

    // check for the operator
    if (time_value[0] != '-' && time_value[0] != '+') {
        log_msg(LOGLEVEL_ERROR, "Expected operator found %c", time_value[0]);
    }

    char operator = time_value[0];
    --len, ++time_value;
    for (; time_value[0] == ' '; --len, ++time_value);

    ScratchArena scratch = {0};

    arena_scratch_push(&scratch);

    char *number = arena_push(&scratch, len + 1);
    int number_len = 1;

    number[0] = operator;

    for (int i = 0; i < len; ++i) {
        number[number_len++] = time_value[i];
    }

    number[number_len] = '\0';

    log_msg(LOGLEVEL_DEBUG, "parsed %d from %s", time->offset, number);

    time->offset = atoi(number);

    if (time->offset == 0) {
        log_msg(LOGLEVEL_ERROR, "Invalid offset 0 parsed from %s", number);
        arena_scratch_pop(&scratch);
        return -1;
    }

    arena_scratch_pop(&scratch);
    return 0;
}

int build_default_config(PrayerTimes *data, const char *config_file)
{
    char buffer[512];
    FILE *file = fopen(config_file, "w");
    if (!file) {
        log_msg(LOGLEVEL_ERROR, "Could not create file '%s': %s", config_file,
                strerror(errno));
        return -1;
    }

    int written = snprintf(
        buffer, sizeof(buffer),
        "{\n"
        "\t\"lat\": %lf,\n"
        "\t\"lng\": %lf,\n"
        "\t\"Juristic\": \"%s\",\n"
        "\t\"Calculation\": \"%s\",\n"
        "\t\"Adjusting\": \"%s\",\n"
        "\t\"fajr_angle\": %lf,\n"
        "\t\"isha_angle\": %lf,\n"
        "\t\"maghrib_angle\": %lf,\n"
        "\t\"isha_minutes\": %lf,\n"
        "\t\"maghrib_minutes\": %lf\n"
        "}\n",
        data->latitude, data->longitude, Juristic[data->asr_juristic],
        Calculation[data->calc_method], Adjusting[data->adjust_high_lats], 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f);

    if (written < 0 || (size_t)written >= sizeof(buffer) ||
        (fwrite(buffer, 1, written, file) != (size_t)written)) {
        log_msg(LOGLEVEL_ERROR, "Failed to write the config file '%s': %s",
                config_file, strerror(errno));
        fclose(file);
        return -1;
    }

    fclose(file);
    return 0;
}

char *read_file(FILE *file, ScratchArena *scratch)
{
    if (fseek(file, 0, SEEK_END) != 0) {
        log_msg(LOGLEVEL_ERROR, "fseek failed %s", strerror(errno));
        return NULL;
    }

    size_t file_size = ftell(file);

    if (fseek(file, 0, SEEK_SET) != 0) {
        log_msg(LOGLEVEL_ERROR, "fseek failed %s", strerror(errno));
        return NULL;
    }

    // TODO: Support wchar
    char *buffer = arena_push(scratch, file_size * sizeof(char));
    if (buffer == NULL) {
        log_msg(LOGLEVEL_ERROR, "file buffer allocation failed");
        return NULL;
    }

    if (fread(buffer, sizeof(*buffer), file_size, file) != file_size) {
        log_msg(LOGLEVEL_ERROR, "error reading file");
        return NULL;
    }

    return buffer;
}

static int json_retrieve_double(cJSON *json, double *data, const char *name)
{
    cJSON *tmp;
    tmp = cJSON_GetObjectItemCaseSensitive(json, name);
    if (!cJSON_IsNumber(tmp)) {
        log_msg(LOGLEVEL_ERROR, "Error parsing '%s'", name);
        return -1;
    }
    *data = tmp->valuedouble;
    return 0;
}

static int json_retrieve_int(cJSON *json, int *data, const char *name)
{
    cJSON *tmp;
    tmp = cJSON_GetObjectItemCaseSensitive(json, name);
    if (!cJSON_IsNumber(tmp)) {
        log_msg(LOGLEVEL_ERROR, "Error parsing '%s'", name);
        return -1;
    }
    *data = tmp->valueint;
    return 0;
}

cJSON *parse_config(FILE *file, ScratchArena *scratch)
{
    char *buffer = read_file(file, scratch);

    cJSON *json = cJSON_Parse(buffer);

    if (json == NULL) {
        const char *error_ptr = cJSON_GetErrorPtr();
        if (error_ptr != NULL) {
            printf("Error: %s\n", error_ptr);
        }
        cJSON_Delete(json);
        fclose(file);
        return NULL;
    }

    return json;
}
