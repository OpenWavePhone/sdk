#define _GNU_SOURCE
#include "half-common.h"

#include <OpenWave/OpenWaveIdentity.h>

#include <gio/gunixfdlist.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/eventfd.h>
#include <unistd.h>

#ifndef HALF_PIDFILE
#define HALF_PIDFILE "/run/openwave/half.pid"
#endif
#define CALL_TIMEOUT_MS 10000
#define MAX_EVENTS 1024
#define RESUBSCRIBE_MS 500
#define RESUBSCRIBE_ATTEMPTS 120

typedef struct field {
    char *key;
    GVariant *value;
    char *text;
} field;

struct half_record {
    field *fields;
    size_t count;
};

struct half_list {
    half_record *records;
    size_t count;
};

typedef struct event {
    half_event_type type;
    half_list *list;
} event;

struct half_client {
    GDBusConnection *bus;
    GMainContext *context;
    GMainLoop *loop;
    GThread *thread;
    GMutex lock;
    char *owner;
    guint32 major;
    guint32 minor;
    guint signal_watch;
    guint name_watch;
    int event_descriptor;
    GQueue events;
    gboolean dropped;
    gboolean subscribed;
    half_event_callback callback;
    void *data;
    GSource *retry;
    unsigned attempts;
};

static __thread char detail[256];

static void set_detail(const char *text)
{
    g_strlcpy(detail, text ? text : "", sizeof detail);
}

HALF_API const char *half_client_error_detail(half_client *client)
{
    (void)client;
    return detail;
}

static void record_clear(half_record *record)
{
    for (size_t i = 0; i < record->count; ++i) {
        g_free(record->fields[i].key);
        g_variant_unref(record->fields[i].value);
        g_free(record->fields[i].text);
    }
    g_free(record->fields);
}

static void record_fill(half_record *record, GVariant *dictionary)
{
    gsize total = g_variant_n_children(dictionary);
    record->fields = g_new0(field, total ? total : 1);
    record->count = 0;
    GVariantIter iterator;
    const char *key;
    GVariant *value;
    g_variant_iter_init(&iterator, dictionary);
    while (g_variant_iter_next(&iterator, "{&sv}", &key, &value)) {
        field *entry = &record->fields[record->count++];
        entry->key = g_strdup(key);
        entry->value = value;
        if (g_variant_is_of_type(value, G_VARIANT_TYPE_STRING))
            entry->text = g_variant_dup_string(value, NULL);
        else if (g_variant_is_of_type(value, G_VARIANT_TYPE_BOOLEAN))
            entry->text = g_strdup(g_variant_get_boolean(value) ? "true" : "false");
        else if (g_variant_is_of_type(value, G_VARIANT_TYPE_INT64))
            entry->text = g_strdup_printf("%" G_GINT64_FORMAT, g_variant_get_int64(value));
        else if (g_variant_is_of_type(value, G_VARIANT_TYPE_UINT32))
            entry->text = g_strdup_printf("%u", g_variant_get_uint32(value));
        else if (g_variant_is_of_type(value, G_VARIANT_TYPE_DOUBLE))
            entry->text = g_strdup_printf("%.6g", g_variant_get_double(value));
        else
            entry->text = g_variant_print(value, FALSE);
    }
}

static half_list *list_from_records(GVariant *records)
{
    half_list *list = g_new0(half_list, 1);
    list->count = g_variant_n_children(records);
    list->records = g_new0(half_record, list->count ? list->count : 1);
    for (size_t i = 0; i < list->count; ++i) {
        GVariant *dictionary = g_variant_get_child_value(records, i);
        record_fill(&list->records[i], dictionary);
        g_variant_unref(dictionary);
    }
    return list;
}

HALF_API size_t half_list_size(const half_list *list)
{
    return list ? list->count : 0;
}

HALF_API const half_record *half_list_at(const half_list *list, size_t index)
{
    return list && index < list->count ? &list->records[index] : NULL;
}

HALF_API void half_list_free(half_list *list)
{
    if (!list)
        return;
    for (size_t i = 0; i < list->count; ++i)
        record_clear(&list->records[i]);
    g_free(list->records);
    g_free(list);
}

static const field *find(const half_record *record, const char *key)
{
    if (!record || !key)
        return NULL;
    for (size_t i = 0; i < record->count; ++i)
        if (!strcmp(record->fields[i].key, key))
            return &record->fields[i];
    return NULL;
}

HALF_API size_t half_record_size(const half_record *record)
{
    return record ? record->count : 0;
}

HALF_API const char *half_record_key(const half_record *record, size_t index)
{
    return record && index < record->count ? record->fields[index].key : NULL;
}

HALF_API const char *half_record_get_string(const half_record *record, const char *key)
{
    const field *entry = find(record, key);
    return entry && g_variant_is_of_type(entry->value, G_VARIANT_TYPE_STRING) ? entry->text : NULL;
}

HALF_API const char *half_record_text(const half_record *record, const char *key)
{
    const field *entry = find(record, key);
    return entry ? entry->text : NULL;
}

HALF_API int half_record_get_integer(const half_record *record, const char *key, int64_t *value)
{
    const field *entry = find(record, key);
    if (!value)
        return HALF_ERROR_INVALID_ARGUMENT;
    if (!entry)
        return HALF_ERROR_NOT_FOUND;
    if (g_variant_is_of_type(entry->value, G_VARIANT_TYPE_INT64))
        *value = g_variant_get_int64(entry->value);
    else if (g_variant_is_of_type(entry->value, G_VARIANT_TYPE_UINT32))
        *value = g_variant_get_uint32(entry->value);
    else
        return HALF_ERROR_INVALID_ARGUMENT;
    return HALF_OK;
}

HALF_API int half_record_get_boolean(const half_record *record, const char *key, int *value)
{
    const field *entry = find(record, key);
    if (!value)
        return HALF_ERROR_INVALID_ARGUMENT;
    if (!entry)
        return HALF_ERROR_NOT_FOUND;
    if (!g_variant_is_of_type(entry->value, G_VARIANT_TYPE_BOOLEAN))
        return HALF_ERROR_INVALID_ARGUMENT;
    *value = g_variant_get_boolean(entry->value);
    return HALF_OK;
}

HALF_API int half_record_get_number(const half_record *record, const char *key, double *value)
{
    const field *entry = find(record, key);
    if (!value)
        return HALF_ERROR_INVALID_ARGUMENT;
    if (!entry)
        return HALF_ERROR_NOT_FOUND;
    if (!g_variant_is_of_type(entry->value, G_VARIANT_TYPE_DOUBLE))
        return HALF_ERROR_INVALID_ARGUMENT;
    *value = g_variant_get_double(entry->value);
    return HALF_OK;
}

static int map_error(GError *error)
{
    int result = HALF_ERROR_PROTOCOL;
    char *name = g_dbus_error_get_remote_error(error);
    if (name && g_str_has_prefix(name, HALF_ERROR_PREFIX))
        result = half_error_from_name(name);
    else if (g_error_matches(error, G_DBUS_ERROR, G_DBUS_ERROR_ACCESS_DENIED)
             || g_error_matches(error, G_IO_ERROR, G_IO_ERROR_PERMISSION_DENIED))
        result = HALF_ERROR_DENIED;
    else if (g_error_matches(error, G_DBUS_ERROR, G_DBUS_ERROR_SERVICE_UNKNOWN)
             || g_error_matches(error, G_DBUS_ERROR, G_DBUS_ERROR_NAME_HAS_NO_OWNER)
             || g_error_matches(error, G_DBUS_ERROR, G_DBUS_ERROR_DISCONNECTED)
             || g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CLOSED))
        result = HALF_ERROR_UNAVAILABLE;
    else if (g_error_matches(error, G_DBUS_ERROR, G_DBUS_ERROR_NO_REPLY)
             || g_error_matches(error, G_DBUS_ERROR, G_DBUS_ERROR_TIMEOUT)
             || g_error_matches(error, G_DBUS_ERROR, G_DBUS_ERROR_TIMED_OUT)
             || g_error_matches(error, G_IO_ERROR, G_IO_ERROR_TIMED_OUT))
        result = HALF_ERROR_TIMEOUT;
    g_dbus_error_strip_remote_error(error);
    set_detail(error->message);
    g_free(name);
    return result;
}

static void forget_owner(half_client *client, const char *owner)
{
    g_mutex_lock(&client->lock);
    if (client->owner && (!owner || !strcmp(client->owner, owner)))
        g_clear_pointer(&client->owner, g_free);
    g_mutex_unlock(&client->lock);
}

static int resolve(half_client *client, char **owner)
{
    g_mutex_lock(&client->lock);
    *owner = g_strdup(client->owner);
    g_mutex_unlock(&client->lock);
    if (*owner)
        return HALF_OK;
    if (g_dbus_connection_is_closed(client->bus)) {
        set_detail("the system bus connection is closed");
        return HALF_ERROR_UNAVAILABLE;
    }
    GError *error = NULL;
    char *name = openwave_service_owner(client->bus, HALF_BUS_NAME, HALF_PIDFILE, &error);
    if (!name) {
        set_detail(error ? error->message : "HALF is not running");
        g_clear_error(&error);
        return HALF_ERROR_UNAVAILABLE;
    }
    GVariant *reply = g_dbus_connection_call_sync(client->bus, name, HALF_OBJECT_PATH, HALF_INTERFACE,
        "Negotiate", g_variant_new("(uu)", HALF_API_MAJOR, HALF_API_MINOR), G_VARIANT_TYPE("(uu)"),
        G_DBUS_CALL_FLAGS_NONE, CALL_TIMEOUT_MS, NULL, &error);
    if (!reply) {
        int result = map_error(error);
        g_error_free(error);
        g_free(name);
        return result;
    }
    g_mutex_lock(&client->lock);
    g_variant_get(reply, "(uu)", &client->major, &client->minor);
    g_free(client->owner);
    client->owner = g_strdup(name);
    g_mutex_unlock(&client->lock);
    g_variant_unref(reply);
    *owner = name;
    return HALF_OK;
}

static int invoke(half_client *client, const char *method, GVariant *parameters, const char *type,
                  gboolean repeatable, GVariant **reply, GUnixFDList **descriptors)
{
    if (parameters)
        g_variant_ref_sink(parameters);
    int result = HALF_ERROR_UNAVAILABLE;
    set_detail("");
    for (int attempt = 0; attempt < 2; ++attempt) {
        char *owner = NULL;
        result = resolve(client, &owner);
        if (result != HALF_OK)
            break;
        GError *error = NULL;
        *reply = g_dbus_connection_call_with_unix_fd_list_sync(client->bus, owner, HALF_OBJECT_PATH,
            HALF_INTERFACE, method, parameters, G_VARIANT_TYPE(type), G_DBUS_CALL_FLAGS_NONE,
            CALL_TIMEOUT_MS, NULL, descriptors, NULL, &error);
        if (*reply) {
            g_free(owner);
            result = HALF_OK;
            break;
        }
        gboolean gone = g_error_matches(error, G_DBUS_ERROR, G_DBUS_ERROR_SERVICE_UNKNOWN)
            || g_error_matches(error, G_DBUS_ERROR, G_DBUS_ERROR_NAME_HAS_NO_OWNER);
        gboolean lost = g_error_matches(error, G_DBUS_ERROR, G_DBUS_ERROR_NO_REPLY);
        result = map_error(error);
        g_error_free(error);
        if (gone || lost)
            forget_owner(client, owner);
        g_free(owner);
        if (!gone && !(lost && repeatable))
            break;
    }
    if (parameters)
        g_variant_unref(parameters);
    return result;
}

static int query(half_client *client, const char *method, GVariant *parameters, half_list **list)
{
    if (list)
        *list = NULL;
    if (!client || !list) {
        if (parameters)
            g_variant_unref(g_variant_ref_sink(parameters));
        return HALF_ERROR_INVALID_ARGUMENT;
    }
    GVariant *reply = NULL;
    int result = invoke(client, method, parameters, "(aa{sv})", TRUE, &reply, NULL);
    if (result != HALF_OK)
        return result;
    GVariant *records = g_variant_get_child_value(reply, 0);
    *list = list_from_records(records);
    g_variant_unref(records);
    g_variant_unref(reply);
    return HALF_OK;
}

HALF_API int half_get_status(half_client *client, half_list **list)
{
    return query(client, "GetStatus", NULL, list);
}

HALF_API int half_list_backends(half_client *client, half_list **list)
{
    return query(client, "ListBackends", NULL, list);
}

HALF_API int half_list_devices(half_client *client, const char *subsystem, half_list **list)
{
    if (!subsystem)
        subsystem = "";
    if (!g_utf8_validate(subsystem, -1, NULL))
        return HALF_ERROR_INVALID_ARGUMENT;
    return query(client, "ListDevices", g_variant_new("(s)", subsystem), list);
}

HALF_API int half_get_device(half_client *client, const char *device, half_list **list)
{
    if (!device || !g_utf8_validate(device, -1, NULL))
        return HALF_ERROR_INVALID_ARGUMENT;
    return query(client, "GetDevice", g_variant_new("(s)", device), list);
}

HALF_API int half_list_capabilities(half_client *client, half_list **list)
{
    return query(client, "ListCapabilities", NULL, list);
}

HALF_API int half_get_diagnostics(half_client *client, half_list **list)
{
    return query(client, "GetDiagnostics", NULL, list);
}

HALF_API int half_control(half_client *client, const char *device, const char *operation,
                          const half_property *arguments, size_t count, half_list **reply)
{
    if (reply)
        *reply = NULL;
    if (!client || !device || !operation || !g_utf8_validate(device, -1, NULL)
        || !half_valid_property_key(operation))
        return HALF_ERROR_INVALID_ARGUMENT;
    GVariant *values = half_properties_to_variant(arguments, count);
    if (!values)
        return HALF_ERROR_INVALID_ARGUMENT;
    GVariant *response = NULL;
    int result = invoke(client, "Control", g_variant_new("(ss@a{sv})", device, operation, values),
                        "(aa{sv})", FALSE, &response, NULL);
    if (result != HALF_OK)
        return result;
    if (reply) {
        GVariant *records = g_variant_get_child_value(response, 0);
        *reply = list_from_records(records);
        g_variant_unref(records);
    }
    g_variant_unref(response);
    return HALF_OK;
}

HALF_API int half_open_stream(half_client *client, const char *device, const half_property *options,
                              size_t count, int *descriptor, half_list **format)
{
    if (format)
        *format = NULL;
    if (descriptor)
        *descriptor = -1;
    if (!client || !device || !descriptor || !g_utf8_validate(device, -1, NULL))
        return HALF_ERROR_INVALID_ARGUMENT;
    GVariant *values = half_properties_to_variant(options, count);
    if (!values)
        return HALF_ERROR_INVALID_ARGUMENT;
    GVariant *response = NULL;
    GUnixFDList *descriptors = NULL;
    int result = invoke(client, "OpenStream", g_variant_new("(s@a{sv})", device, values),
                        "(haa{sv})", FALSE, &response, &descriptors);
    if (result != HALF_OK)
        return result;
    gint32 index = -1;
    GVariant *records = NULL;
    g_variant_get(response, "(h@aa{sv})", &index, &records);
    if (descriptors && index >= 0 && index < g_unix_fd_list_get_length(descriptors))
        *descriptor = g_unix_fd_list_get(descriptors, index, NULL);
    if (*descriptor < 0)
        result = HALF_ERROR_PROTOCOL;
    else if (format)
        *format = list_from_records(records);
    g_variant_unref(records);
    g_variant_unref(response);
    g_clear_object(&descriptors);
    return result;
}

static void event_free(gpointer data)
{
    event *entry = data;
    half_list_free(entry->list);
    g_free(entry);
}

static void signal_descriptor(half_client *client)
{
    uint64_t one = 1;
    ssize_t written;
    do {
        written = write(client->event_descriptor, &one, sizeof one);
    } while (written < 0 && errno == EINTR);
}

static void push(half_client *client, half_event_type type, GVariant *dictionary)
{
    g_mutex_lock(&client->lock);
    if (!client->subscribed) {
        g_mutex_unlock(&client->lock);
        return;
    }
    if (g_queue_get_length(&client->events) >= MAX_EVENTS) {
        client->dropped = TRUE;
    } else {
        event *entry = g_new0(event, 1);
        entry->type = type;
        if (dictionary) {
            GVariant *records = g_variant_ref_sink(
                g_variant_new_array(G_VARIANT_TYPE_VARDICT, &dictionary, 1));
            entry->list = list_from_records(records);
            g_variant_unref(records);
        }
        g_queue_push_tail(&client->events, entry);
    }
    g_mutex_unlock(&client->lock);
    signal_descriptor(client);
}

static void service_signal(GDBusConnection *bus, const char *sender, const char *path, const char *interface,
                           const char *signal, GVariant *parameters, void *data)
{
    (void)bus;
    (void)path;
    (void)interface;
    half_client *client = data;
    g_mutex_lock(&client->lock);
    gboolean trusted = client->owner && !g_strcmp0(client->owner, sender);
    g_mutex_unlock(&client->lock);
    if (!trusted || !g_variant_is_of_type(parameters, G_VARIANT_TYPE("(a{sv})")))
        return;
    half_event_type type;
    if (!strcmp(signal, "DeviceAdded"))
        type = HALF_EVENT_DEVICE_ADDED;
    else if (!strcmp(signal, "DeviceChanged"))
        type = HALF_EVENT_DEVICE_CHANGED;
    else if (!strcmp(signal, "DeviceRemoved"))
        type = HALF_EVENT_DEVICE_REMOVED;
    else if (!strcmp(signal, "CapabilityChanged"))
        type = HALF_EVENT_CAPABILITY_CHANGED;
    else
        return;
    GVariant *dictionary = g_variant_get_child_value(parameters, 0);
    push(client, type, dictionary);
    g_variant_unref(dictionary);
}

static void cancel_retry(half_client *client)
{
    if (client->retry) {
        g_source_destroy(client->retry);
        g_source_unref(client->retry);
        client->retry = NULL;
    }
}

static gboolean resubscribe(gpointer data)
{
    half_client *client = data;
    GVariant *reply = NULL;
    if (invoke(client, "Subscribe", NULL, "()", TRUE, &reply, NULL) == HALF_OK) {
        g_variant_unref(reply);
        push(client, HALF_EVENT_SERVICE_RESTORED, NULL);
    } else if (++client->attempts < RESUBSCRIBE_ATTEMPTS) {
        return G_SOURCE_CONTINUE;
    }
    g_source_unref(client->retry);
    client->retry = NULL;
    return G_SOURCE_REMOVE;
}

static void name_changed(GDBusConnection *bus, const char *sender, const char *path, const char *interface,
                         const char *signal, GVariant *parameters, void *data)
{
    (void)bus;
    (void)sender;
    (void)path;
    (void)interface;
    (void)signal;
    half_client *client = data;
    const char *previous = NULL, *next = NULL;
    g_variant_get(parameters, "(&s&s&s)", NULL, &previous, &next);
    if (*previous) {
        forget_owner(client, previous);
        push(client, HALF_EVENT_SERVICE_LOST, NULL);
    }
    g_mutex_lock(&client->lock);
    gboolean wanted = client->subscribed;
    g_mutex_unlock(&client->lock);
    cancel_retry(client);
    if (*next && wanted) {
        client->attempts = 0;
        client->retry = g_timeout_source_new(RESUBSCRIBE_MS);
        g_source_set_callback(client->retry, resubscribe, client, NULL);
        g_source_attach(client->retry, client->context);
    }
}

static gpointer run(gpointer data)
{
    half_client *client = data;
    g_main_context_push_thread_default(client->context);
    g_main_loop_run(client->loop);
    g_main_context_pop_thread_default(client->context);
    return NULL;
}

HALF_API int half_client_new(half_client **result)
{
    if (!result)
        return HALF_ERROR_INVALID_ARGUMENT;
    *result = NULL;
    set_detail("");
    GError *error = NULL;
    char *address = g_dbus_address_get_for_bus_sync(G_BUS_TYPE_SYSTEM, NULL, &error);
    half_client *client = g_new0(half_client, 1);
    g_mutex_init(&client->lock);
    g_queue_init(&client->events);
    client->event_descriptor = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    client->context = g_main_context_new();
    client->loop = g_main_loop_new(client->context, FALSE);
    g_main_context_push_thread_default(client->context);
    if (address)
        client->bus = g_dbus_connection_new_for_address_sync(address,
            G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT | G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION,
            NULL, NULL, &error);
    g_free(address);
    if (client->bus) {
        g_dbus_connection_set_exit_on_close(client->bus, FALSE);
        client->signal_watch = g_dbus_connection_signal_subscribe(client->bus, NULL, HALF_INTERFACE, NULL,
            HALF_OBJECT_PATH, NULL, G_DBUS_SIGNAL_FLAGS_NONE, service_signal, client, NULL);
        client->name_watch = g_dbus_connection_signal_subscribe(client->bus, "org.freedesktop.DBus",
            "org.freedesktop.DBus", "NameOwnerChanged", "/org/freedesktop/DBus", HALF_BUS_NAME,
            G_DBUS_SIGNAL_FLAGS_NONE, name_changed, client, NULL);
    }
    g_main_context_pop_thread_default(client->context);
    if (!client->bus || client->event_descriptor < 0) {
        set_detail(error ? error->message : "cannot create the event descriptor");
        g_clear_error(&error);
        half_client_free(client);
        return HALF_ERROR_UNAVAILABLE;
    }
    client->thread = g_thread_new("half-events", run, client);
    *result = client;
    return HALF_OK;
}

static gboolean quit(gpointer data)
{
    g_main_loop_quit(data);
    return G_SOURCE_REMOVE;
}

HALF_API void half_client_free(half_client *client)
{
    if (!client)
        return;
    if (client->thread) {
        GSource *source = g_idle_source_new();
        g_source_set_callback(source, quit, client->loop, NULL);
        g_source_attach(source, client->context);
        g_source_unref(source);
        g_thread_join(client->thread);
    }
    cancel_retry(client);
    if (client->bus) {
        g_dbus_connection_signal_unsubscribe(client->bus, client->signal_watch);
        g_dbus_connection_signal_unsubscribe(client->bus, client->name_watch);
        g_dbus_connection_close_sync(client->bus, NULL, NULL);
        g_object_unref(client->bus);
    }
    while (g_main_context_iteration(client->context, FALSE))
        continue;
    g_main_loop_unref(client->loop);
    g_main_context_unref(client->context);
    g_queue_clear_full(&client->events, event_free);
    if (client->event_descriptor >= 0)
        close(client->event_descriptor);
    g_free(client->owner);
    g_mutex_clear(&client->lock);
    g_free(client);
}

HALF_API int half_client_version(half_client *client, uint32_t *major, uint32_t *minor)
{
    if (!client || !major || !minor)
        return HALF_ERROR_INVALID_ARGUMENT;
    char *owner = NULL;
    set_detail("");
    int result = resolve(client, &owner);
    g_free(owner);
    if (result != HALF_OK)
        return result;
    g_mutex_lock(&client->lock);
    *major = client->major;
    *minor = client->minor;
    g_mutex_unlock(&client->lock);
    return HALF_OK;
}

HALF_API int half_subscribe(half_client *client, half_event_callback callback, void *data)
{
    if (!client || !callback)
        return HALF_ERROR_INVALID_ARGUMENT;
    g_mutex_lock(&client->lock);
    client->callback = callback;
    client->data = data;
    client->subscribed = TRUE;
    g_mutex_unlock(&client->lock);
    GVariant *reply = NULL;
    int result = invoke(client, "Subscribe", NULL, "()", TRUE, &reply, NULL);
    if (result == HALF_OK) {
        g_variant_unref(reply);
    } else if (result == HALF_ERROR_UNAVAILABLE) {
        result = HALF_OK;
    } else {
        g_mutex_lock(&client->lock);
        client->subscribed = FALSE;
        g_mutex_unlock(&client->lock);
    }
    return result;
}

HALF_API int half_unsubscribe(half_client *client)
{
    if (!client)
        return HALF_ERROR_INVALID_ARGUMENT;
    g_mutex_lock(&client->lock);
    gboolean subscribed = client->subscribed;
    client->subscribed = FALSE;
    client->callback = NULL;
    client->dropped = FALSE;
    g_queue_clear_full(&client->events, event_free);
    g_mutex_unlock(&client->lock);
    if (!subscribed)
        return HALF_OK;
    GVariant *reply = NULL;
    int result = invoke(client, "Unsubscribe", NULL, "()", TRUE, &reply, NULL);
    if (result == HALF_OK)
        g_variant_unref(reply);
    return result == HALF_ERROR_UNAVAILABLE ? HALF_OK : result;
}

HALF_API int half_get_fd(half_client *client)
{
    return client ? client->event_descriptor : HALF_ERROR_INVALID_ARGUMENT;
}

HALF_API int half_dispatch(half_client *client)
{
    if (!client)
        return HALF_ERROR_INVALID_ARGUMENT;
    uint64_t counter;
    ssize_t count;
    do {
        count = read(client->event_descriptor, &counter, sizeof counter);
    } while (count < 0 && errno == EINTR);
    int dispatched = 0;
    while (dispatched < MAX_EVENTS) {
        g_mutex_lock(&client->lock);
        event *entry = g_queue_pop_head(&client->events);
        if (!entry && client->dropped) {
            client->dropped = FALSE;
            entry = g_new0(event, 1);
            entry->type = HALF_EVENT_DROPPED;
        }
        half_event_callback callback = client->callback;
        void *data = client->data;
        g_mutex_unlock(&client->lock);
        if (!entry)
            break;
        if (callback)
            callback(entry->type, half_list_at(entry->list, 0), data);
        event_free(entry);
        ++dispatched;
    }
    return dispatched;
}
