#pragma once

#include <QLocale>
#include <QString>

// Puts names into the order of an alphabet. OpenWave's Qt has no ICU, so the alphabets are in here.
class ContactsOrder
{
public:
    explicit ContactsOrder(QLocale::Language language);

    // Names are in the right order when their keys are.
    QString key(const QString &name) const;
    // The letter that the name is found under, or "#"
    QString section(const QString &name) const;
    // Without accents and capital letters, for a search
    static QString plain(const QString &text);

private:
    QString lower(const QString &text) const;
    QString letter(char32_t sign) const;
    QString m_alphabet;
    bool m_dotless;
};
