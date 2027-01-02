#pragma once
#include <gio/gio.h>
G_BEGIN_DECLS
guint64 openwave_process_start(guint pid);
gboolean openwave_supervised_process(guint uid, guint pid, const char *pidfile);
gboolean openwave_supervised_process_uid(guint uid, guint pid, const char *pidfile, guint expected_uid);
gboolean openwave_supervised_session_process(guint uid, guint pid, const char *pidfile);
char *openwave_session_service_owner(GDBusConnection *bus, const char *name, const char *pidfile, GError **error);
char *openwave_service_owner(GDBusConnection *bus, const char *name, const char *pidfile, GError **error);
/* The current shell is the one that the system started for the session: Ocean, or another one from the image. */
#define OPENWAVE_SHELL_PIDFILE "/run/openwave/shell.pid"
gboolean openwave_current_shell(guint uid, guint pid);
guint openwave_current_shell_pid(void);
/* Calls a service and waits for its answer, until the application quits. The request is always sent, so a change isn't lost. */
GVariant *openwave_call(GDBusConnection *bus, const char *name, const char *path, const char *interface, const char *method,
    GVariant *parameters, const GVariantType *reply, int timeout, GError **error);
/* Nobody waits for an answer any more: the application is quitting. */
void openwave_stop_waiting(void);
GVariant *openwave_resolve_caller(GDBusConnection *bus, const char *sender, GError **error);
G_END_DECLS
