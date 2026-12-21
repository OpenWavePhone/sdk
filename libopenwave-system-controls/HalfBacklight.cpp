#include "HalfBacklight.h"

#include <OpenWave/half.h>

#include <cstring>

HalfBacklight::~HalfBacklight()
{
    disconnect();
}

int HalfBacklight::connect()
{
    return m_client ? HALF_OK : half_client_new(&m_client);
}

void HalfBacklight::disconnect()
{
    half_client_free(m_client);
    m_client = nullptr;
}

HalfBacklightState HalfBacklight::read()
{
    HalfBacklightState state;
    half_list *devices = nullptr;
    int result = connect();
    if (result == HALF_OK)
        result = half_list_devices(m_client, "lights", &devices);
    if (result == HALF_ERROR_UNAVAILABLE) {
        disconnect();
        return state;
    }
    state.service = true;
    for (std::size_t i = 0; result == HALF_OK && i < half_list_size(devices); ++i) {
        const half_record *record = half_list_at(devices, i);
        const char *id = half_record_get_string(record, "id");
        const char *kind = half_record_get_string(record, "kind");
        std::int64_t value = 0;
        std::int64_t maximum = 0;
        if (!id || !kind || std::strcmp(kind, "backlight")
            || half_record_get_integer(record, "brightness", &value) != HALF_OK
            || half_record_get_integer(record, "brightness_max", &maximum) != HALF_OK || maximum <= 0)
            continue;
        state.device = id;
        state.value = value;
        state.maximum = maximum;
        break;
    }
    half_list_free(devices);
    return state;
}

bool HalfBacklight::write(const std::string &device, std::int64_t value)
{
    const half_property property = {"value", HALF_VALUE_INTEGER, nullptr, value, 0};
    return connect() == HALF_OK
        && half_control(m_client, device.c_str(), "set_brightness", &property, 1, nullptr) == HALF_OK;
}
