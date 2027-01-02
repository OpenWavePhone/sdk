#define _GNU_SOURCE
#include "OpenWaveIdentity.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <pwd.h>
#include <selinux/selinux.h>
#include <unistd.h>

#ifndef OPENWAVE_PROC_DIR
#define OPENWAVE_PROC_DIR "/proc"
#endif
#ifndef OPENWAVE_OWNER_UID
#define OPENWAVE_OWNER_UID 0
#endif

guint64 openwave_process_start(guint pid)
{
    char *path = g_strdup_printf(OPENWAVE_PROC_DIR "/%u/stat", pid), *text = NULL;
    g_file_get_contents(path, &text, NULL, NULL); g_free(path);
    if (!text) return 0;
    char *end = strrchr(text, ')'); guint64 ticks = 0;
    if (end && end[1] == ' ') {
        char **fields = g_strsplit(end + 2, " ", -1);
        if (g_strv_length(fields) > 19) ticks = g_ascii_strtoull(fields[19], NULL, 10);
        g_strfreev(fields);
    }
    g_free(text); return ticks;
}

static gboolean supervisor_record_label(int fd)
{
    int enabled = is_selinux_enabled();
    if (enabled == 0) return TRUE;
    if (enabled < 0) return FALSE;
    char *context = NULL;
    gboolean okay = fgetfilecon_raw(fd, &context) >= 0
        && !strcmp(context, "system_u:object_r:openwave_service_run_t:s0");
    freecon(context);
    return okay;
}

static gboolean supervised_record(const char *pidfile, guint *pid, guint *uid)
{
    char *identity = g_strconcat(pidfile, ".identity", NULL);
    int fd = open(identity, O_RDONLY | O_CLOEXEC | O_NOFOLLOW); g_free(identity);
    struct stat st; char text[128] = {0}, extra;
    unsigned recorded_pid = 0, recorded_uid = 0; unsigned long long ticks = 0;
    gboolean okay = fd >= 0 && !fstat(fd, &st) && S_ISREG(st.st_mode)
        && st.st_uid == OPENWAVE_OWNER_UID && !(st.st_mode & 0022)
        && supervisor_record_label(fd)
        && st.st_size > 0 && st.st_size < (off_t)sizeof(text)
        && read(fd, text, sizeof(text) - 1) == st.st_size
        && sscanf(text, "%u %u %llu %c", &recorded_pid, &recorded_uid, &ticks, &extra) == 3
        && recorded_pid > 1 && ticks && ticks == openwave_process_start(recorded_pid);
    if (fd >= 0) close(fd);
    *pid = recorded_pid; *uid = recorded_uid;
    return okay;
}

gboolean openwave_supervised_process_uid(guint uid, guint pid, const char *pidfile, guint expected_uid)
{
    guint recorded_pid = 0, recorded_uid = 0;
    return uid == expected_uid && pid > 1 && supervised_record(pidfile, &recorded_pid, &recorded_uid)
        && recorded_pid == pid && recorded_uid == expected_uid;
}

gboolean openwave_supervised_process(guint uid, guint pid, const char *pidfile)
{
    return openwave_supervised_process_uid(uid, pid, pidfile, 0);
}

static gboolean session_account_uid(guint *uid)
{
    struct passwd account, *found = NULL;
    char buffer[1024];
    if (getpwnam_r("ocean", &account, buffer, sizeof(buffer), &found) || !found) return FALSE;
    *uid = account.pw_uid;
    return TRUE;
}

gboolean openwave_supervised_session_process(guint uid, guint pid, const char *pidfile)
{
    guint session_uid = 0;
    return session_account_uid(&session_uid) && openwave_supervised_process_uid(uid, pid, pidfile, session_uid);
}

gboolean openwave_current_shell(guint uid, guint pid)
{
    return openwave_supervised_session_process(uid, pid, OPENWAVE_SHELL_PIDFILE);
}

guint openwave_current_shell_pid(void)
{
    guint pid = 0, uid = 0, session_uid = 0;
    return supervised_record(OPENWAVE_SHELL_PIDFILE, &pid, &uid)
        && session_account_uid(&session_uid) && uid == session_uid ? pid : 0;
}

typedef struct {
    gint references;
    gboolean done;
    GVariant *reply;
    GError *error;
} Answer;

static void answer_unref(Answer *answer)
{
    if (!g_atomic_int_dec_and_test(&answer->references)) return;
    if (answer->reply) g_variant_unref(answer->reply);
    g_clear_error(&answer->error); g_free(answer);
}

static void answered(GObject *bus, GAsyncResult *result, gpointer data)
{
    Answer *answer = data;
    answer->reply = g_dbus_connection_call_finish(G_DBUS_CONNECTION(bus), result, &answer->error);
    answer->done = TRUE;
    answer_unref(answer);
}

static GCancellable *quitting(void)
{
    static gsize created;
    static GCancellable *cancellable;
    if (g_once_init_enter(&created)) { cancellable = g_cancellable_new(); g_once_init_leave(&created, 1); }
    return cancellable;
}

static gboolean wake(GCancellable *cancellable, gpointer data)
{
    (void)cancellable; (void)data;
    return G_SOURCE_REMOVE;
}

void openwave_stop_waiting(void)
{
    g_cancellable_cancel(quitting());
}

GVariant *openwave_call(GDBusConnection *bus, const char *name, const char *path, const char *interface, const char *method,
    GVariant *parameters, const GVariantType *reply_type, int timeout, GError **error)
{
    GMainContext *context = g_main_context_new();
    g_main_context_push_thread_default(context);
    Answer *answer = g_new0(Answer, 1); answer->references = 2;
    /* Cancelling the call itself could also keep the request from being sent. Only the waiting ends. */
    g_dbus_connection_call(bus, name, path, interface, method, parameters, reply_type, G_DBUS_CALL_FLAGS_NONE, timeout, NULL, answered, answer);
    GSource *stop = g_cancellable_source_new(quitting());
    g_source_set_callback(stop, G_SOURCE_FUNC(wake), NULL, NULL);
    g_source_attach(stop, context);
    while (!answer->done && !g_cancellable_is_cancelled(quitting())) g_main_context_iteration(context, TRUE);
    g_source_destroy(stop); g_source_unref(stop);
    GVariant *reply = NULL;
    if (answer->done) {
        reply = g_steal_pointer(&answer->reply);
        if (answer->error) g_propagate_error(error, g_steal_pointer(&answer->error));
    } else {
        g_dbus_connection_flush_sync(bus, NULL, NULL);
        g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CANCELLED, "The application is quitting");
    }
    answer_unref(answer);
    g_main_context_pop_thread_default(context);
    g_main_context_unref(context);
    return reply;
}

static char *service_owner(GDBusConnection *bus, const char *name, const char *pidfile, gboolean session, GError **error)
{
    GVariant *reply = g_dbus_connection_call_sync(bus, "org.freedesktop.DBus", "/org/freedesktop/DBus",
        "org.freedesktop.DBus", "GetNameOwner", g_variant_new("(s)", name), G_VARIANT_TYPE("(s)"), 0, 1000, NULL, error);
    if (!reply) return NULL;
    char *owner; g_variant_get(reply, "(s)", &owner); g_variant_unref(reply);
    reply = g_dbus_connection_call_sync(bus, "org.freedesktop.DBus", "/org/freedesktop/DBus",
        "org.freedesktop.DBus", "GetConnectionCredentials", g_variant_new("(s)", owner),
        G_VARIANT_TYPE("(a{sv})"), 0, 1000, NULL, error);
    guint uid = 1, pid = 0; gboolean okay = FALSE;
    if (reply) {
        GVariant *info = g_variant_get_child_value(reply, 0);
        okay = g_variant_lookup(info, "UnixUserID", "u", &uid)
            && g_variant_lookup(info, "ProcessID", "u", &pid)
            && (session ? openwave_supervised_session_process(uid, pid, pidfile)
                        : openwave_supervised_process(uid, pid, pidfile));
        g_variant_unref(info); g_variant_unref(reply);
    }
    if (!okay) {
        if (error && !*error) g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_PERMISSION_DENIED, "The supervised system service could not be authenticated");
        g_free(owner); return NULL;
    }
    return owner;
}

char *openwave_service_owner(GDBusConnection *bus, const char *name, const char *pidfile, GError **error)
{
    return service_owner(bus, name, pidfile, FALSE, error);
}

char *openwave_session_service_owner(GDBusConnection *bus, const char *name, const char *pidfile, GError **error)
{
    return service_owner(bus, name, pidfile, TRUE, error);
}

GVariant *openwave_resolve_caller(GDBusConnection *bus, const char *sender, GError **error)
{
    if (!sender || sender[0] != ':') {
        g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "A unique system bus connection is required"); return NULL;
    }
    char *owner = openwave_service_owner(bus, "org.openwave.Applications", "/run/openwave/appd.pid", error);
    if (!owner) return NULL;
    GVariant *reply = g_dbus_connection_call_sync(bus, owner, "/org/openwave/Applications", "org.openwave.Applications1",
        "ResolveCaller", g_variant_new("(s)", sender), G_VARIANT_TYPE("(a{sv})"), 0, 1500, NULL, error);
    g_free(owner);
    if (!reply) return NULL;
    GVariant *identity = g_variant_get_child_value(reply, 0); g_variant_unref(reply); return identity;
}
