#include "ContactsOrder.h"

namespace {
QString alphabetOf(QLocale::Language language)
{
    switch (language) {
    case QLocale::Turkish: return QStringLiteral("abcçdefgğhıijklmnoöpqrsştuüvwxyz");
    case QLocale::Azerbaijani: return QStringLiteral("abcçdeəfgğhxıijkqlmnoöprsştuüvwyz");
    case QLocale::Swedish:
    case QLocale::Finnish: return QStringLiteral("abcdefghijklmnopqrstuvwxyzåäö");
    case QLocale::Danish:
    case QLocale::NorwegianBokmal:
    case QLocale::NorwegianNynorsk: return QStringLiteral("abcdefghijklmnopqrstuvwxyzæøå");
    case QLocale::Polish: return QStringLiteral("aąbcćdeęfghijklłmnńoópqrsśtuvwxyzźż");
    case QLocale::Spanish: return QStringLiteral("abcdefghijklmnñopqrstuvwxyz");
    default: return QStringLiteral("abcdefghijklmnopqrstuvwxyz");
    }
}

// Letters that Unicode doesn't take apart
QString simple(char32_t sign)
{
    switch (sign) {
    case U'ı': return QStringLiteral("i");
    case U'ø': return QStringLiteral("o");
    case U'ł': return QStringLiteral("l");
    case U'đ':
    case U'ð': return QStringLiteral("d");
    case U'ə': return QStringLiteral("e");
    case U'ß': return QStringLiteral("ss");
    case U'æ': return QStringLiteral("ae");
    case U'œ': return QStringLiteral("oe");
    case U'þ': return QStringLiteral("th");
    case U'ё': return QStringLiteral("е");
    default: return QString::fromUcs4(&sign, 1);
    }
}

bool isCyrillic(char32_t sign) { return sign >= 0x400 && sign < 0x530; }
}

ContactsOrder::ContactsOrder(QLocale::Language language) : m_alphabet(alphabetOf(language)), m_dotless(m_alphabet.contains(u'ı')) {}

QString ContactsOrder::plain(const QString &text)
{
    QString result;
    for (const char32_t sign : text.toCaseFolded().normalized(QString::NormalizationForm_KD).toUcs4())
        if (QChar::category(sign) != QChar::Mark_NonSpacing) result += simple(sign);
    return result;
}

QString ContactsOrder::lower(const QString &text) const
{
    QString result = text.normalized(QString::NormalizationForm_C);
    if (m_dotless) result.replace(u'I', u'ı').replace(u'İ', u'i');
    return result.toLower().normalized(QString::NormalizationForm_C);
}

// A letter of this alphabet stays. Others become the ones that they look like.
QString ContactsOrder::letter(char32_t sign) const
{
    if ((sign < 0x10000 && m_alphabet.contains(QChar(char16_t(sign)))) || (isCyrillic(sign) && sign != U'ё')) return QString::fromUcs4(&sign, 1);
    return plain(QString::fromUcs4(&sign, 1));
}

QString ContactsOrder::key(const QString &name) const
{
    QString key;
    const QString small = lower(name);
    for (const char32_t sign : small.toUcs4())
        for (const char32_t part : letter(sign).toUcs4()) {
            const qsizetype place = part < 0x10000 ? m_alphabet.indexOf(QChar(char16_t(part))) : -1;
            if (place >= 0) key += QChar(char16_t(0x100 + place));
            else if (QChar::isSpace(part)) { if (!key.isEmpty()) key += QChar(1); }
            else if (QChar::isDigit(part)) key += QChar(char16_t(0x10 + QChar::digitValue(part)));
            else if (QChar::isLetter(part)) key += part < 0x370 ? QString(QChar(char16_t(0x140 + (part & 0xff)))) : QString::fromUcs4(&part, 1);
        }
    // Names that don't start with a letter come last. The name itself decides between those that only differ in their accents.
    const bool last = key.isEmpty() || key.at(0) < QChar(0x100);
    return (last ? QString(QChar(0xffff)) : QString()) + key + QChar(0) + small;
}

QString ContactsOrder::section(const QString &name) const
{
    for (const char32_t sign : lower(name).toUcs4()) {
        if (QChar::isDigit(sign)) break;
        if (!QChar::isLetter(sign)) continue;
        const char32_t start = letter(sign).toUcs4().value(0);
        const QString first = QString::fromUcs4(&start, 1);
        return m_dotless && first == QLatin1String("i") ? QStringLiteral("İ") : first.toUpper();
    }
    return QStringLiteral("#");
}
