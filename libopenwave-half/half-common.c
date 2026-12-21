#define _GNU_SOURCE
#include "half-common.h"

#include <string.h>

static const char *const subsystem_names[HALF_SUBSYSTEM_TOTAL] = {
    "display", "audio", "camera", "sensor", "haptics", "battery", "power",
    "lights", "bluetooth", "wifi", "gnss", "usb", "modem", "biometrics", "call"
};

static const struct {
    int result;
    const char *name;
    const char *message;
} results[] = {
    {HALF_OK, "Ok", "success"},
    {HALF_ERROR_INVALID_ARGUMENT, "InvalidArgument", "invalid argument"},
    {HALF_ERROR_UNAVAILABLE, "Unavailable", "HALF is not available"},
    {HALF_ERROR_DENIED, "Denied", "permission denied"},
    {HALF_ERROR_NOT_FOUND, "NotFound", "no such device"},
    {HALF_ERROR_UNSUPPORTED, "Unsupported", "operation not supported"},
    {HALF_ERROR_BUSY, "Busy", "resource is busy"},
    {HALF_ERROR_BACKEND, "BackendFailed", "hardware backend failed"},
    {HALF_ERROR_VERSION, "Version", "incompatible API version"},
    {HALF_ERROR_TIMEOUT, "Timeout", "timed out"},
    {HALF_ERROR_NO_MEMORY, "NoMemory", "out of memory"},
    {HALF_ERROR_PROTOCOL, "Protocol", "protocol error"},
    {HALF_ERROR_LIMIT, "Limit", "limit reached"},
};

HALF_API const char *half_subsystem_name(half_subsystem subsystem)
{
    if ((unsigned)subsystem >= HALF_SUBSYSTEM_TOTAL)
        return NULL;
    return subsystem_names[subsystem];
}

HALF_API int half_subsystem_from_name(const char *name, half_subsystem *subsystem)
{
    if (!name || !subsystem)
        return HALF_ERROR_INVALID_ARGUMENT;
    for (unsigned i = 0; i < HALF_SUBSYSTEM_TOTAL; ++i)
        if (!strcmp(name, subsystem_names[i])) {
            *subsystem = (half_subsystem)i;
            return HALF_OK;
        }
    return HALF_ERROR_NOT_FOUND;
}

HALF_API const char *half_strerror(int result)
{
    for (size_t i = 0; i < G_N_ELEMENTS(results); ++i)
        if (results[i].result == result)
            return results[i].message;
    return "unknown error";
}

const char *half_error_name(int result)
{
    for (size_t i = 1; i < G_N_ELEMENTS(results); ++i)
        if (results[i].result == result)
            return results[i].name;
    return "BackendFailed";
}

int half_error_from_name(const char *name)
{
    if (!name || !g_str_has_prefix(name, HALF_ERROR_PREFIX))
        return HALF_ERROR_PROTOCOL;
    name += strlen(HALF_ERROR_PREFIX);
    for (size_t i = 1; i < G_N_ELEMENTS(results); ++i)
        if (!strcmp(name, results[i].name))
            return results[i].result;
    return HALF_ERROR_PROTOCOL;
}

gboolean half_valid_key(const char *key)
{
    if (!key || !*key || strlen(key) > HALF_MAX_KEY)
        return FALSE;
    for (const char *c = key; *c; ++c)
        if (!g_ascii_isalnum(*c) && *c != '.' && *c != '_' && *c != '-')
            return FALSE;
    return TRUE;
}

gboolean half_valid_property_key(const char *key)
{
    if (!key || !*key || strlen(key) > HALF_MAX_PROPERTY_KEY)
        return FALSE;
    for (const char *c = key; *c; ++c)
        if (!(*c >= 'a' && *c <= 'z') && !(*c >= '0' && *c <= '9') && *c != '_')
            return FALSE;
    return TRUE;
}

gboolean half_valid_text(const char *text)
{
    if (!text || strlen(text) > HALF_MAX_TEXT || !g_utf8_validate(text, -1, NULL))
        return FALSE;
    for (const char *c = text; *c; ++c)
        if ((unsigned char)*c < 0x20 || *c == 0x7f)
            return FALSE;
    return TRUE;
}

gboolean half_valid_properties(GVariant *properties)
{
    if (!properties || !g_variant_is_of_type(properties, G_VARIANT_TYPE_VARDICT)
        || g_variant_n_children(properties) > HALF_MAX_PROPERTIES)
        return FALSE;
    GVariantIter iterator;
    const char *key;
    GVariant *value;
    g_variant_iter_init(&iterator, properties);
    while (g_variant_iter_next(&iterator, "{&sv}", &key, &value)) {
        gboolean okay = half_valid_property_key(key);
        if (g_variant_is_of_type(value, G_VARIANT_TYPE_STRING))
            okay = okay && half_valid_text(g_variant_get_string(value, NULL));
        else
            okay = okay && (g_variant_is_of_type(value, G_VARIANT_TYPE_INT64)
                            || g_variant_is_of_type(value, G_VARIANT_TYPE_BOOLEAN)
                            || g_variant_is_of_type(value, G_VARIANT_TYPE_DOUBLE));
        g_variant_unref(value);
        if (!okay)
            return FALSE;
    }
    return TRUE;
}

GVariant *half_properties_to_variant(const half_property *properties, size_t count)
{
    if (count > HALF_MAX_PROPERTIES || (count && !properties))
        return NULL;
    GVariantBuilder builder;
    g_variant_builder_init(&builder, G_VARIANT_TYPE_VARDICT);
    for (size_t i = 0; i < count; ++i) {
        const half_property *property = &properties[i];
        GVariant *value = NULL;
        if (half_valid_property_key(property->key)) {
            if (property->type == HALF_VALUE_STRING && half_valid_text(property->text))
                value = g_variant_new_string(property->text);
            else if (property->type == HALF_VALUE_INTEGER)
                value = g_variant_new_int64(property->integer);
            else if (property->type == HALF_VALUE_BOOLEAN)
                value = g_variant_new_boolean(property->integer != 0);
            else if (property->type == HALF_VALUE_NUMBER)
                value = g_variant_new_double(property->number);
        }
        if (!value) {
            g_variant_builder_clear(&builder);
            return NULL;
        }
        g_variant_builder_add(&builder, "{sv}", property->key, value);
    }
    return g_variant_builder_end(&builder);
}

half_property *half_properties_from_variant(GVariant *properties, size_t *count)
{
    *count = 0;
    if (!half_valid_properties(properties))
        return NULL;
    half_property *result = g_new0(half_property, g_variant_n_children(properties) + 1);
    GVariantIter iterator;
    const char *key;
    GVariant *value;
    g_variant_iter_init(&iterator, properties);
    while (g_variant_iter_next(&iterator, "{&sv}", &key, &value)) {
        half_property *property = &result[(*count)++];
        property->key = key;
        if (g_variant_is_of_type(value, G_VARIANT_TYPE_STRING)) {
            property->type = HALF_VALUE_STRING;
            property->text = g_variant_get_string(value, NULL);
        } else if (g_variant_is_of_type(value, G_VARIANT_TYPE_INT64)) {
            property->type = HALF_VALUE_INTEGER;
            property->integer = g_variant_get_int64(value);
        } else if (g_variant_is_of_type(value, G_VARIANT_TYPE_BOOLEAN)) {
            property->type = HALF_VALUE_BOOLEAN;
            property->integer = g_variant_get_boolean(value);
        } else {
            property->type = HALF_VALUE_NUMBER;
            property->number = g_variant_get_double(value);
        }
        g_variant_unref(value);
    }
    return result;
}
