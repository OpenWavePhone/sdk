#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define HALF_API_MAJOR 1
#define HALF_API_MINOR 1

typedef enum half_subsystem {
    HALF_SUBSYSTEM_DISPLAY = 0,
    HALF_SUBSYSTEM_AUDIO = 1,
    HALF_SUBSYSTEM_CAMERA = 2,
    HALF_SUBSYSTEM_SENSOR = 3,
    HALF_SUBSYSTEM_HAPTICS = 4,
    HALF_SUBSYSTEM_BATTERY = 5,
    HALF_SUBSYSTEM_POWER = 6,
    HALF_SUBSYSTEM_LIGHTS = 7,
    HALF_SUBSYSTEM_BLUETOOTH = 8,
    HALF_SUBSYSTEM_WIFI = 9,
    HALF_SUBSYSTEM_GNSS = 10,
    HALF_SUBSYSTEM_USB = 11,
    HALF_SUBSYSTEM_MODEM = 12,
    HALF_SUBSYSTEM_BIOMETRICS = 13,
    HALF_SUBSYSTEM_CALL = 14
} half_subsystem;

typedef enum half_result {
    HALF_OK = 0,
    HALF_ERROR_INVALID_ARGUMENT = -1,
    HALF_ERROR_UNAVAILABLE = -2,
    HALF_ERROR_DENIED = -3,
    HALF_ERROR_NOT_FOUND = -4,
    HALF_ERROR_UNSUPPORTED = -5,
    HALF_ERROR_BUSY = -6,
    HALF_ERROR_BACKEND = -7,
    HALF_ERROR_VERSION = -8,
    HALF_ERROR_TIMEOUT = -9,
    HALF_ERROR_NO_MEMORY = -10,
    HALF_ERROR_PROTOCOL = -11,
    HALF_ERROR_LIMIT = -12
} half_result;

typedef enum half_value_type {
    HALF_VALUE_STRING = 1,
    HALF_VALUE_INTEGER = 2,
    HALF_VALUE_BOOLEAN = 3,
    HALF_VALUE_NUMBER = 4
} half_value_type;

typedef struct half_property {
    const char *key;
    half_value_type type;
    const char *text;
    int64_t integer;
    double number;
} half_property;

typedef enum half_event_type {
    HALF_EVENT_DEVICE_ADDED = 1,
    HALF_EVENT_DEVICE_CHANGED = 2,
    HALF_EVENT_DEVICE_REMOVED = 3,
    HALF_EVENT_CAPABILITY_CHANGED = 4,
    HALF_EVENT_SERVICE_LOST = 5,
    HALF_EVENT_SERVICE_RESTORED = 6,
    HALF_EVENT_DROPPED = 7
} half_event_type;

typedef struct half_client half_client;
typedef struct half_list half_list;
typedef struct half_record half_record;

typedef void (*half_event_callback)(half_event_type type, const half_record *record, void *data);

const char *half_subsystem_name(half_subsystem subsystem);
int half_subsystem_from_name(const char *name, half_subsystem *subsystem);
const char *half_strerror(int result);

int half_client_new(half_client **client);
void half_client_free(half_client *client);
const char *half_client_error_detail(half_client *client);
int half_client_version(half_client *client, uint32_t *major, uint32_t *minor);

int half_get_status(half_client *client, half_list **list);
int half_list_backends(half_client *client, half_list **list);
int half_list_devices(half_client *client, const char *subsystem, half_list **list);
int half_get_device(half_client *client, const char *device, half_list **list);
int half_list_capabilities(half_client *client, half_list **list);
int half_get_diagnostics(half_client *client, half_list **list);

int half_control(half_client *client, const char *device, const char *operation,
                 const half_property *arguments, size_t count, half_list **reply);
int half_open_stream(half_client *client, const char *device, const half_property *options,
                     size_t count, int *descriptor, half_list **format);

int half_subscribe(half_client *client, half_event_callback callback, void *data);
int half_unsubscribe(half_client *client);
int half_get_fd(half_client *client);
int half_dispatch(half_client *client);

size_t half_list_size(const half_list *list);
const half_record *half_list_at(const half_list *list, size_t index);
void half_list_free(half_list *list);

size_t half_record_size(const half_record *record);
const char *half_record_key(const half_record *record, size_t index);
const char *half_record_get_string(const half_record *record, const char *key);
int half_record_get_integer(const half_record *record, const char *key, int64_t *value);
int half_record_get_boolean(const half_record *record, const char *key, int *value);
int half_record_get_number(const half_record *record, const char *key, double *value);
const char *half_record_text(const half_record *record, const char *key);

#ifdef __cplusplus
}
#endif
