#pragma once

#include <OpenWave/half.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace openwave::half {

class Error : public std::runtime_error {
public:
    explicit Error(int result)
        : std::runtime_error(half_strerror(result)), m_result(static_cast<half_result>(result)) {}
    half_result result() const noexcept { return m_result; }

private:
    half_result m_result;
};

inline void check(int result)
{
    if (result < 0)
        throw Error(result);
}

class Record {
public:
    explicit Record(const half_record *record) : m_record(record) {}

    std::string text(const std::string &key) const
    {
        const char *value = half_record_text(m_record, key.c_str());
        return value ? value : "";
    }

    std::optional<std::int64_t> integer(const std::string &key) const
    {
        std::int64_t value = 0;
        if (half_record_get_integer(m_record, key.c_str(), &value))
            return std::nullopt;
        return value;
    }

    std::optional<bool> boolean(const std::string &key) const
    {
        int value = 0;
        if (half_record_get_boolean(m_record, key.c_str(), &value))
            return std::nullopt;
        return value != 0;
    }

    std::optional<double> number(const std::string &key) const
    {
        double value = 0;
        if (half_record_get_number(m_record, key.c_str(), &value))
            return std::nullopt;
        return value;
    }

    std::vector<std::string> keys() const
    {
        std::vector<std::string> result;
        for (std::size_t i = 0; i < half_record_size(m_record); ++i)
            result.emplace_back(half_record_key(m_record, i));
        return result;
    }

private:
    const half_record *m_record;
};

class List {
public:
    explicit List(half_list *list) : m_list(list, half_list_free) {}
    std::size_t size() const { return half_list_size(m_list.get()); }
    Record operator[](std::size_t index) const { return Record(half_list_at(m_list.get(), index)); }

private:
    std::shared_ptr<half_list> m_list;
};

class Client {
public:
    Client() : m_client(nullptr, half_client_free)
    {
        half_client *client = nullptr;
        check(half_client_new(&client));
        m_client.reset(client);
    }

    half_client *handle() const noexcept { return m_client.get(); }

    List status() const { return query(half_get_status); }
    List backends() const { return query(half_list_backends); }
    List capabilities() const { return query(half_list_capabilities); }
    List diagnostics() const { return query(half_get_diagnostics); }

    List devices(const std::string &subsystem = {}) const
    {
        half_list *list = nullptr;
        check(half_list_devices(handle(), subsystem.c_str(), &list));
        return List(list);
    }

    List device(const std::string &id) const
    {
        half_list *list = nullptr;
        check(half_get_device(handle(), id.c_str(), &list));
        return List(list);
    }

private:
    List query(int (*function)(half_client *, half_list **)) const
    {
        half_list *list = nullptr;
        check(function(handle(), &list));
        return List(list);
    }

    std::unique_ptr<half_client, void (*)(half_client *)> m_client;
};

}
