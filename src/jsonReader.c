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

int read_config(PrayerTimes *prayerTimes, ScratchArena *scratch)
{
    assert(prayerTimes);
    if (prayerTimes == NULL) {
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
        int ret = build_default_config(prayerTimes, config_file);
        return (ret != 0) ? -1 : 0;
    }

    cJSON *json = parse_config(file, &file_scratch);
    arena_scratch_pop(&file_scratch);
    if (json == NULL) {
        return -1;
    }

    fill_prayer_times(json, prayerTimes);
    fill_alteration(json, prayerTimes);

    // delete the JSON object
    cJSON_Delete(json);
    fclose(file);
    return 0;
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
