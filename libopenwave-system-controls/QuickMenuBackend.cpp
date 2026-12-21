#include "QuickMenuBackend.h"

#include <QDir>
#include <QFile>
#include <QMetaObject>
#include <QtGlobal>
#undef signals
#include <gio/gio.h>

namespace {
struct RadioState {
    bool wifiEnabled = false;
    bool wifiAvailable = false;
    bool wifiConnected = false;
    int wifiStrength = 0;
    bool ethernetAvailable = false;
    QString ethernetState;
    QString primaryConnection;
    bool cellularAvailable = false;
    int cellularStrength = 0;
    bool bluetoothEnabled = false;
    bool bluetoothAvailable = false;
    int volume = 40;
    bool audioRead = false;
    QString modemLabel = QStringLiteral("NO MODEM");
    HalfBacklightState backlight;
};

GVariant *call(const char *service, const char *path, const char *interface,
               const char *method, GVariant *parameters, QString *error)
{
    GError *failure = nullptr;
    GDBusConnection *bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, nullptr, &failure);
    if (!bus) {
        *error = QString::fromUtf8(failure->message);
        g_error_free(failure);
        if (parameters)
            g_variant_unref(g_variant_ref_sink(parameters));
        return nullptr;
    }
    GVariant *reply = g_dbus_connection_call_sync(bus, service, path, interface,
        method, parameters, nullptr, G_DBUS_CALL_FLAGS_NONE, 5000, nullptr, &failure);
    g_object_unref(bus);
    if (failure) {
        *error = QString::fromUtf8(failure->message);
        g_error_free(failure);
    }
    return reply;
}

GVariant *connectivityCall(const char *method, GVariant *parameters, QString *error)
{
    return call("org.openwave.Connectivity", "/org/openwave/Connectivity",
                "org.openwave.Connectivity1", method, parameters, error);
}

GVariant *audioCall(const char *method, GVariant *parameters, QString *error)
{
    return call("org.openwave.Audio", "/org/openwave/Audio",
                "org.openwave.Audio1", method, parameters, error);
}

void readCellular(GVariant *dictionary, RadioState *state)
{
    gboolean flag = FALSE;
    if (!g_variant_lookup(dictionary, "cellularModemAvailable", "b", &flag) || !flag)
        return;
    state->cellularAvailable = true;
    guint32 strength = 0;
    if (g_variant_lookup(dictionary, "cellularStrength", "u", &strength))
        state->cellularStrength = qBound(0, int(strength), 100);
    if (!g_variant_lookup(dictionary, "cellularSimPresent", "b", &flag) || !flag) {
        state->modemLabel = QStringLiteral("NO SIM");
        return;
    }
    const gchar *value = nullptr;
    QString carrier;
    if (g_variant_lookup(dictionary, "cellularOperator", "&s", &value))
        carrier = QString::fromUtf8(value);
    QString number;
    QString error;
    GVariant *reply = connectivityCall("GetCellularNumber", nullptr, &error);
    if (reply) {
        g_variant_get(reply, "(&s)", &value);
        number = QString::fromUtf8(value);
        g_variant_unref(reply);
    }
    state->modemLabel = (carrier.isEmpty() ? QStringLiteral("Unknown carrier") : carrier)
        + QStringLiteral(" - ")
        + (number.isEmpty() ? QStringLiteral("Unknown number") : number);
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().trimmed() : QByteArray();
}
}

QuickMenuBackend::QuickMenuBackend(QObject *parent) : QObject(parent)
{
    m_pool.setMaxThreadCount(1);
    m_pollTimer.setInterval(5000);
    connect(&m_pollTimer, &QTimer::timeout, this, &QuickMenuBackend::refresh);
    m_pollTimer.start();
    QTimer::singleShot(0, this, &QuickMenuBackend::refresh);
    m_brightnessTimer.setSingleShot(true);
    m_brightnessTimer.setInterval(70);
    connect(&m_brightnessTimer, &QTimer::timeout, this, [this] {
        const std::string device = m_halfDevice;
        const qint64 value = qMax<qint64>(1, m_halfMaximum * m_brightness / 100);
        m_pool.start([this, device, value] {
            if (!m_half.write(device, value))
                QMetaObject::invokeMethod(this, [this] {
                    emit operationFailed(QStringLiteral("Could not set display brightness."));
                }, Qt::QueuedConnection);
        });
    });
    m_volumeTimer.setSingleShot(true);
    m_volumeTimer.setInterval(70);
    connect(&m_volumeTimer, &QTimer::timeout, this, [this] {
        const int volume = m_volume;
        m_pool.start([this, volume] {
            QString error;
            GVariant *reply = audioCall("SetVolume", g_variant_new("(u)", guint32(volume)), &error);
            if (reply)
                g_variant_unref(reply);
            QMetaObject::invokeMethod(this, [this, error] {
                if (!error.isEmpty())
                    emit operationFailed(error);
            }, Qt::QueuedConnection);
        });
    });

    const QDir backlights(QStringLiteral("/sys/class/backlight"));
    for (const QString &name : backlights.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString path = backlights.filePath(name);
        bool valid = false;
        const int maximum = readFile(path + QStringLiteral("/max_brightness")).toInt(&valid);
        if (valid && maximum > 0) {
            m_backlightPath = path;
            m_maxBrightness = maximum;
            m_brightness = qBound(1, qRound(100.0 *
                readFile(path + QStringLiteral("/brightness")).toInt() / maximum), 100);
            break;
        }
    }
}

QuickMenuBackend::~QuickMenuBackend()
{
    m_pool.waitForDone();
}

void QuickMenuBackend::setPolling(bool enabled)
{
    m_pollTimer.setInterval(enabled ? 2000 : 5000);
    if (enabled)
        refresh();
}

void QuickMenuBackend::refresh()
{
    if (m_refreshPending) {
        m_refreshAgain = true;
        return;
    }
    m_refreshPending = true;
    m_pool.start([this] {
        RadioState state;
        state.backlight = m_half.read();
        QString error;
        GVariant *reply = connectivityCall("GetState", nullptr, &error);
        if (reply) {
            GVariant *dictionary = g_variant_get_child_value(reply, 0);
            gboolean flag = FALSE;
            if (g_variant_lookup(dictionary, "wifiEnabled", "b", &flag))
                state.wifiEnabled = flag;
            if (g_variant_lookup(dictionary, "wifiDeviceAvailable", "b", &flag))
                state.wifiAvailable = flag;
            const gchar *wifiState = nullptr;
            if (g_variant_lookup(dictionary, "wifiState", "&s", &wifiState))
                state.wifiConnected = g_strcmp0(wifiState, "Connected") == 0;
            guint32 wifiStrength = 0;
            if (g_variant_lookup(dictionary, "wifiStrength", "u", &wifiStrength))
                state.wifiStrength = qBound(0, int(wifiStrength), 100);
            if (g_variant_lookup(dictionary, "ethernetDeviceAvailable", "b", &flag))
                state.ethernetAvailable = flag;
            const gchar *ethernetState = nullptr;
            if (g_variant_lookup(dictionary, "ethernetState", "&s", &ethernetState))
                state.ethernetState = QString::fromUtf8(ethernetState);
            const gchar *primary = nullptr;
            if (g_variant_lookup(dictionary, "primaryConnection", "&s", &primary))
                state.primaryConnection = QString::fromUtf8(primary);
            if (g_variant_lookup(dictionary, "bluetoothEnabled", "b", &flag))
                state.bluetoothEnabled = flag;
            if (g_variant_lookup(dictionary, "bluezAvailable", "b", &flag))
                state.bluetoothAvailable = flag;
            if (g_variant_lookup(dictionary, "bluetoothAdapterAvailable", "b", &flag))
                state.bluetoothAvailable = flag;
            readCellular(dictionary, &state);
            g_variant_unref(dictionary);
            g_variant_unref(reply);
        }
        QString audioError;
        reply = audioCall("GetState", nullptr, &audioError);
        if (reply) {
            GVariant *dictionary = g_variant_get_child_value(reply, 0);
            guint32 volume = 0;
            if (g_variant_lookup(dictionary, "Volume", "u", &volume)) {
                state.volume = qBound(0, int(volume), 100);
                state.audioRead = true;
            }
            g_variant_unref(dictionary);
            g_variant_unref(reply);
        }
        QMetaObject::invokeMethod(this, [this, state] {
            m_refreshPending = false;
            m_wifiEnabled = state.wifiEnabled;
            m_wifiAvailable = state.wifiAvailable;
            m_wifiConnected = state.wifiConnected;
            m_wifiStrength = state.wifiStrength;
            m_ethernetAvailable = state.ethernetAvailable;
            m_ethernetState = state.ethernetState;
            m_primaryConnection = state.primaryConnection;
            m_cellularAvailable = state.cellularAvailable;
            m_cellularStrength = state.cellularStrength;
            m_bluetoothEnabled = state.bluetoothEnabled;
            m_bluetoothAvailable = state.bluetoothAvailable;
            m_modemLabel = state.modemLabel;
            m_halfService = state.backlight.service;
            m_halfDevice = state.backlight.device;
            m_halfMaximum = state.backlight.maximum;
            if (!m_halfDevice.empty() && !m_brightnessTimer.isActive())
                m_brightness = qBound(1, qRound(100.0 * state.backlight.value / m_halfMaximum), 100);
            if (state.audioRead && !m_volumeTimer.isActive())
                m_volume = state.volume;
            emit changed();
            if (m_refreshAgain) {
                m_refreshAgain = false;
                refresh();
            }
        }, Qt::QueuedConnection);
    });
}

void QuickMenuBackend::setRadio(const char *method, bool enabled)
{
    const QByteArray name(method);
    m_pool.start([this, name, enabled] {
        QString error;
        GVariant *reply = connectivityCall(name.constData(),
            g_variant_new("(b)", gboolean(enabled)), &error);
        if (reply)
            g_variant_unref(reply);
        QMetaObject::invokeMethod(this, [this, error] {
            if (!error.isEmpty())
                emit operationFailed(error);
            QTimer::singleShot(300, this, &QuickMenuBackend::refresh);
        }, Qt::QueuedConnection);
    });
}

void QuickMenuBackend::setWifiEnabled(bool enabled)
{
    if (!m_wifiAvailable)
        return;
    if (enabled && m_cellularAvailable)
        m_restoreWifi = true;
    else if (enabled)
        m_airplaneMode = false;
    m_wifiEnabled = enabled;
    emit changed();
    setRadio("SetWifiEnabled", enabled);
}

void QuickMenuBackend::setBluetoothEnabled(bool enabled)
{
    if (!m_bluetoothAvailable)
        return;
    if (enabled && m_cellularAvailable)
        m_restoreBluetooth = true;
    else if (enabled)
        m_airplaneMode = false;
    m_bluetoothEnabled = enabled;
    emit changed();
    setRadio("SetBluetoothEnabled", enabled);
}

void QuickMenuBackend::setAirplaneMode(bool enabled)
{
    if (m_airplaneMode == enabled)
        return;
    if (enabled) {
        m_restoreWifi = m_wifiEnabled;
        m_restoreBluetooth = m_bluetoothEnabled;
    }
    m_airplaneMode = enabled;
    setRadio("SetCellularEnabled", !enabled);
    if (m_wifiAvailable)
        setWifiEnabled(enabled ? false : m_restoreWifi);
    if (m_bluetoothAvailable)
        setBluetoothEnabled(enabled ? false : m_restoreBluetooth);
    emit changed();
}

void QuickMenuBackend::setVolume(int volume)
{
    volume = qBound(0, volume, 100);
    if (m_volume == volume)
        return;
    m_volume = volume;
    emit changed();
    if (!m_volumeTimer.isActive())
        m_volumeTimer.start();
}

void QuickMenuBackend::setBrightness(int brightness)
{
    brightness = qBound(1, brightness, 100);
    if (m_brightness == brightness)
        return;
    m_brightness = brightness;
    if (m_halfService && !m_halfDevice.empty()) {
        if (!m_brightnessTimer.isActive())
            m_brightnessTimer.start();
    } else if (hardwareBrightness()) {
        QFile file(m_backlightPath + QStringLiteral("/brightness"));
        if (file.open(QIODevice::WriteOnly))
            file.write(QByteArray::number(qMax(1, m_maxBrightness * brightness / 100)));
        else
            emit operationFailed(QStringLiteral("Could not set display brightness."));
    } else {
        m_softwareBrightnessActive = true;
    }
    emit changed();
}
