#pragma once

#include <cstdint>
#include <string>

struct half_client;

struct HalfBacklightState {
    bool service = false;
    std::string device;
    std::int64_t value = 0;
    std::int64_t maximum = 0;
};

class HalfBacklight
{
public:
    HalfBacklight() = default;
    HalfBacklight(const HalfBacklight &) = delete;
    HalfBacklight &operator=(const HalfBacklight &) = delete;
    ~HalfBacklight();

    HalfBacklightState read();
    bool write(const std::string &device, std::int64_t value);

private:
    int connect();
    void disconnect();

    half_client *m_client = nullptr;
};
