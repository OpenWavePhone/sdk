// The camera of the tests is red on the left and blue on the right, 320x240, and has a small brother, 160x120.
#include "../CameraView.h"
#include <QFile>
#include <QQuickItemGrabResult>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTest>

class CameraTest : public QObject
{
    Q_OBJECT
    QString at(const char *name) const { return qEnvironmentVariable("CAMERA_HOME") + QLatin1Char('/') + QLatin1String(name); }
    static void touch(const QString &name) { QFile file(name); QVERIFY(file.open(QIODevice::WriteOnly)); }

private slots:
    void cleanup() { QFile::remove(at("none")); QFile::remove(at("gone")); }

    void showsPictures()
    {
        Camera camera;
        QCOMPARE(camera.status(), Camera::Off);
        QSignalSpy frames(&camera, &Camera::frameChanged);
        camera.setActive(true);
        QTRY_COMPARE(camera.status(), Camera::Running);
        QCOMPARE(camera.cameras().size(), 2);
        QCOMPARE(camera.cameras().value(0).toMap().value("name").toString(), "Test camera");
        QCOMPARE(camera.cameras().value(0).toMap().value("flash").toBool(), false);
        QCOMPARE(camera.frameSize(), QSize(320, 240));
        // More pictures than there is memory for
        QTRY_VERIFY(frames.size() > 20);
        const QImage kept = camera.frame();
        QVERIFY(qRed(kept.pixel(10, 120)) > 240 && qBlue(kept.pixel(310, 120)) > 240);
        camera.setActive(false);
        QCOMPARE(camera.status(), Camera::Off);
        QVERIFY(camera.frame().isNull());
        // A picture that somebody still has stays good.
        QTest::qWait(100);
        QVERIFY(qRed(kept.pixel(10, 120)) > 240);
        camera.setActive(true);
        QTRY_COMPARE(camera.status(), Camera::Running);
    }

    void oftenOnAndOff()
    {
        Camera camera;
        for (int i = 0; i < 30; ++i) {
            camera.setActive(i % 2 == 0);
            if (i % 3 == 0) QTest::qWait(i);
        }
        camera.setActive(true);
        QTRY_COMPARE(camera.status(), Camera::Running);
        for (int i = 0; i < 10; ++i) Camera().setActive(true);
        QTRY_VERIFY(camera.status() == Camera::Running || camera.status() == Camera::Unavailable);
    }

    void otherCameras()
    {
        Camera camera;
        camera.setActive(true);
        QTRY_COMPARE(camera.status(), Camera::Running);
        QSignalSpy frames(&camera, &Camera::frameChanged);
        camera.setIndex(1);
        // The last picture stays until there is one of the other camera.
        QVERIFY(!camera.frame().isNull());
        QTRY_COMPARE(camera.frameSize(), QSize(160, 120));
        QTRY_COMPARE(camera.frame().size(), QSize(160, 120));
        camera.setIndex(7);
        QCOMPARE(camera.index(), 1);
    }

    void withoutCamera()
    {
        touch(at("none"));
        Camera camera;
        camera.setActive(true);
        QTRY_COMPARE(camera.status(), Camera::NoCamera);
        QVERIFY(camera.cameras().isEmpty());
        camera.setActive(false);
        QFile::remove(at("none"));
        camera.setActive(true);
        QTRY_COMPARE(camera.status(), Camera::Running);
        // Pulled out
        touch(at("none"));
        touch(at("gone"));
        QTRY_COMPARE(camera.status(), Camera::NoCamera);
    }

    void oneAtATime()
    {
        Camera first, second;
        first.setActive(true);
        QTRY_COMPARE(first.status(), Camera::Running);
        second.setActive(true);
        QTRY_COMPARE(second.status(), Camera::Running);
        QTRY_COMPARE(first.status(), Camera::Unavailable);
        QVERIFY(!first.error().isEmpty());
        first.setActive(false);
        first.setActive(true);
        QTRY_COMPARE(first.status(), Camera::Running);
    }

    void light()
    {
        Camera camera;
        camera.setActive(true);
        camera.setLight(-5);
        QCOMPARE(camera.light(), -1);
        QTRY_COMPARE(camera.status(), Camera::Running);
        camera.measure(0.5, 0.02);
        QTRY_VERIFY(camera.light() > 0.5);
    }

    void pictures()
    {
        Camera camera;
        QSignalSpy taken(&camera, &Camera::pictureTaken), failed(&camera, &Camera::pictureFailed);
        camera.takePicture(1);
        QCOMPARE(failed.size(), 1);
        camera.setActive(true);
        QTRY_COMPARE(camera.status(), Camera::Running);
        camera.takePicture(0.75, 2);
        QTRY_COMPARE(taken.size(), 1);
        QVERIFY(QFile::exists(at("Pictures/Camera/") + taken[0][0].toString()));
        QCOMPARE(QImage::fromData(taken[0][1].toByteArray()).size(), QSize(360, 480));
        camera.takePicture(99);
        QTRY_COMPARE(failed.size(), 2);
        QCOMPARE(camera.status(), Camera::Running);
    }

    void view()
    {
        QQuickWindow window;
        window.resize(200, 400);
        Camera camera;
        CameraView view(window.contentItem());
        view.setSize({200, 400});
        QCOMPARE(view.inPicture(0, 0), QPointF(0.5, 0.5));
        view.setCamera(&camera);
        window.show();
        camera.setActive(true);
        QTRY_COMPARE(camera.status(), Camera::Running);
        // 120 of 320 pixels are to be seen, from 100 on
        QCOMPARE(view.inPicture(0, 0), QPointF(100 / 320.0, 0));
        QCOMPARE(view.inPicture(200, 400), QPointF(220 / 320.0, 1));
        view.setZoom(2);
        QCOMPARE(view.inPicture(0, 0), QPointF(130 / 320.0, 0.25));
        view.setMirrored(true);
        QCOMPARE(view.inPicture(0, 0), QPointF(190 / 320.0, 0.25));
        view.setMirrored(false);
        view.setZoom(0);
        QCOMPARE(view.zoom(), 1);
        const auto colour = [&](int x, int y) { return window.grabWindow().pixelColor(x, y); };
        QTRY_VERIFY(colour(20, 300).red() > 230);
        QVERIFY(colour(180, 300).blue() > 230);
        QVERIFY(colour(100, 10).lightness() < 20);
        view.setMirrored(true);
        QTRY_VERIFY(colour(20, 300).blue() > 230);
    }
};
QTEST_MAIN(CameraTest)
#include "tst_camera.moc"
