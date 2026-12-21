#pragma once

#include <OpenWave/half.h>
#include <glib.h>

#define HALF_SUBSYSTEM_TOTAL 15
#define HALF_BUS_NAME "com.openwave.half"
#define HALF_OBJECT_PATH "/com/openwave/half"
#define HALF_INTERFACE "com.openwave.half1"
#define HALF_ERROR_PREFIX "com.openwave.half.Error."

#define HALF_MAX_PROPERTIES 64
#define HALF_MAX_KEY 64
#define HALF_MAX_PROPERTY_KEY 48
#define HALF_MAX_TEXT 512
#define HALF_MAX_DEVICES 256

#define HALF_API __attribute__((visibility("default")))

gboolean half_valid_key(const char *key);
gboolean half_valid_property_key(const char *key);
gboolean half_valid_text(const char *text);
gboolean half_valid_properties(GVariant *properties);
GVariant *half_properties_to_variant(const half_property *properties, size_t count);
half_property *half_properties_from_variant(GVariant *properties, size_t *count);
const char *half_error_name(int result);
int half_error_from_name(const char *name);
