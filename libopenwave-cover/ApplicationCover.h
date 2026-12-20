#pragma once

#include <QColor>
#include <QObject>
#include <QPointer>
#include <QQmlListProperty>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QWindow>
#include <QtQml/qqmlregistration.h>
#include <memory>

class ApplicationCover : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QWindow *window READ window WRITE setWindow NOTIFY windowChanged)
    Q_PROPERTY(Style style READ style WRITE setStyle NOTIFY styleChanged)
    Q_PROPERTY(QString headline READ headline WRITE setHeadline NOTIFY headlineChanged)
    Q_PROPERTY(QString detail READ detail WRITE setDetail NOTIFY detailChanged)
    Q_PROPERTY(QColor accent READ accent WRITE setAccent NOTIFY accentChanged)
    Q_PROPERTY(QUrl picture READ picture WRITE setPicture NOTIFY pictureChanged)
    Q_PROPERTY(QVariantList lines READ lines WRITE setLines NOTIFY linesChanged)
    Q_PROPERTY(QQmlListProperty<QObject> data READ data)
    Q_CLASSINFO("DefaultProperty", "data")

public:
    enum Style { Tinted, Picture, Page, List };
    Q_ENUM(Style)

    explicit ApplicationCover(QObject *parent = nullptr);
    ~ApplicationCover() override;

    QWindow *window() const;
    void setWindow(QWindow *window);
    Style style() const;
    void setStyle(Style style);
    QString headline() const;
    void setHeadline(const QString &headline);
    QString detail() const;
    void setDetail(const QString &detail);
    QColor accent() const;
    void setAccent(const QColor &accent);
    QUrl picture() const;
    void setPicture(const QUrl &picture);
    QVariantList lines() const;
    void setLines(const QVariantList &lines);
    QQmlListProperty<QObject> data();

    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void windowChanged();
    void styleChanged();
    void headlineChanged();
    void detailChanged();
    void accentChanged();
    void pictureChanged();
    void linesChanged();
    void refreshRequested();

private:
    struct Private;
    void schedule();
    void publish();
    void release();

    std::unique_ptr<Private> d;
    QPointer<QWindow> m_window;
    Style m_style = Tinted;
    QString m_headline;
    QString m_detail;
    QColor m_accent;
    QUrl m_picture;
    bool m_pictureChanged = false;
    QVariantList m_lines;
    QList<QObject *> m_data;
    QTimer m_timer;
};
