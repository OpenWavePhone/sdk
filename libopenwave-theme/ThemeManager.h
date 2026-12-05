#pragma once

#include <QColor>
#include <QObject>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

class ThemeManager : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Theme)
    QML_SINGLETON
    Q_PROPERTY(QString palette READ palette WRITE setPalette NOTIFY paletteChanged)
    Q_PROPERTY(QStringList availablePalettes READ availablePalettes CONSTANT)
    Q_PROPERTY(QColor accentColor READ accentColor NOTIFY paletteChanged)
    Q_PROPERTY(QColor secondaryAccentColor READ secondaryAccentColor NOTIFY paletteChanged)
    Q_PROPERTY(QColor highlightColor READ highlightColor NOTIFY paletteChanged)
    Q_PROPERTY(QColor pressedColor READ pressedColor NOTIFY paletteChanged)
    Q_PROPERTY(QColor selectionColor READ selectionColor NOTIFY paletteChanged)
    Q_PROPERTY(QColor focusColor READ focusColor NOTIFY paletteChanged)
    Q_PROPERTY(QColor textColor READ textColor CONSTANT)
    Q_PROPERTY(QColor secondaryTextColor READ secondaryTextColor CONSTANT)
    Q_PROPERTY(QColor disabledTextColor READ disabledTextColor CONSTANT)
    Q_PROPERTY(QColor surfaceColor READ surfaceColor CONSTANT)
    Q_PROPERTY(QColor raisedSurfaceColor READ raisedSurfaceColor CONSTANT)
    Q_PROPERTY(QColor neutralColor READ neutralColor CONSTANT)
    Q_PROPERTY(QColor borderColor READ borderColor CONSTANT)
    Q_PROPERTY(QColor switchOffTrackColor READ switchOffTrackColor CONSTANT)
    Q_PROPERTY(QString fontFamily READ fontFamily CONSTANT)
    Q_PROPERTY(qreal cornerRadiusSmall READ cornerRadiusSmall CONSTANT)
    Q_PROPERTY(qreal cornerRadiusMedium READ cornerRadiusMedium CONSTANT)
    Q_PROPERTY(qreal cornerRadiusLarge READ cornerRadiusLarge CONSTANT)
    Q_PROPERTY(qreal controlHeight READ controlHeight CONSTANT)
    Q_PROPERTY(int motionDurationShort READ motionDurationShort CONSTANT)
    Q_PROPERTY(int motionDurationMedium READ motionDurationMedium CONSTANT)
    Q_PROPERTY(bool reducedMotion READ reducedMotion NOTIFY accessibilityChanged)

public:
    explicit ThemeManager(QObject *parent = nullptr);

    QString palette() const;
    void setPalette(const QString &palette);
    QStringList availablePalettes() const;
    QColor accentColor() const;
    QColor secondaryAccentColor() const;
    QColor highlightColor() const;
    QColor pressedColor() const;
    QColor selectionColor() const;
    QColor focusColor() const;
    QColor textColor() const;
    QColor secondaryTextColor() const;
    QColor disabledTextColor() const;
    QColor surfaceColor() const;
    QColor raisedSurfaceColor() const;
    QColor neutralColor() const;
    QColor borderColor() const;
    QColor switchOffTrackColor() const;
    QString fontFamily() const;
    qreal cornerRadiusSmall() const;
    qreal cornerRadiusMedium() const;
    qreal cornerRadiusLarge() const;
    qreal controlHeight() const;
    int motionDurationShort() const;
    int motionDurationMedium() const;
    bool reducedMotion() const;

    Q_INVOKABLE bool selectPalette(const QString &palette);

signals:
    void paletteChanged();
    void accessibilityChanged();

private:
    void reload();
    QString m_palette;
    bool m_reducedMotion = false;
};
