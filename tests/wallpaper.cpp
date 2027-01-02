// wallpaper: what an application's wallpaper does when the service answers, changes it, is too busy to answer, and has none.
// openwave_call is the service here.
#include <OpenWave/WallpaperClient.h>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QEventLoop>
#include <QFile>
#include <atomic>
#include <cstdio>
#undef signals
#include <OpenWave/OpenWaveIdentity.h>

static std::atomic<const char *> picture{"first"};
static std::atomic<const char *> refused{""};

GVariant *openwave_call(GDBusConnection *, const char *, const char *, const char *, const char *method, GVariant *, const GVariantType *,
    int, GError **error)
{
    const QByteArray bytes = picture.load();
    if (!strcmp(method, refused)) {
        g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_TIMED_OUT, "Timeout was reached");
        return nullptr;
    }
    if (!strcmp(method, "GetDisplaySize")) return g_variant_ref_sink(g_variant_new("(s)", "default"));
    if (!strcmp(method, "GetCurrent")) {
        const QByteArray hash = bytes.isEmpty() ? QByteArray() : QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
        return g_variant_ref_sink(g_variant_new("(ss)", bytes.isEmpty() ? "" : "/wallpaper.png", hash.constData()));
    }
    return g_variant_ref_sink(g_variant_new("(@ay)", g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE, bytes.constData(), bytes.size(), 1)));
}

static QByteArray shown(const WallpaperClient &wallpaper)
{
    QFile file(wallpaper.source().toLocalFile());
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

int main(int argc, char **argv)
{
    QCoreApplication application(argc, argv);
    WallpaperClient wallpaper;
    int changes = 0, failed = 0;
    QObject::connect(&wallpaper, &WallpaperClient::changed, &application, [&] { ++changes; });
    const auto ask = [&] {
        for (int i = 0; i < 2; ++i) { // the first question may have been on its way already
            wallpaper.refresh();
            for (int wait = 0; wait < 20; ++wait) { QEventLoop().processEvents(); g_usleep(5000); }
        }
    };
    const auto expect = [&](const char *what, const QByteArray &wanted, int wanted_changes) {
        ask();
        const bool good = shown(wallpaper) == wanted && changes == wanted_changes;
        std::printf("%s %s: \"%s\", %d changes\n", good ? "ok" : "NOT", what, shown(wallpaper).constData(), changes);
        failed += !good;
    };
    expect("the wallpaper arrives", "first", 1);
    expect("it stays", "first", 1);
    refused = "GetCurrent";
    expect("it stays when the service doesn't answer", "first", 1);
    refused = "GetImage"; picture = "second";
    expect("it stays when the new one doesn't arrive", "first", 1);
    refused = "";
    expect("the new one arrives later", "second", 2);
    picture = "";
    expect("no wallpaper", "", 3);
    return failed;
}
