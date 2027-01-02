#include "ContactsModel.h"
#include "ContactsOrder.h"

ContactsModel::ContactsModel(QObject *parent) : QAbstractListModel(parent) {}

void ContactsModel::setContacts(Contacts *contacts)
{
    if (m_contacts == contacts) return;
    if (m_contacts) disconnect(m_contacts, nullptr, this, nullptr);
    m_contacts = contacts;
    if (contacts) {
        connect(contacts, &Contacts::entriesChanged, this, &ContactsModel::fill);
        contacts->wantEntries();
    }
    emit contactsChanged();
    fill();
}

void ContactsModel::setSearch(const QString &search)
{
    if (m_search == search) return;
    m_search = search;
    emit searchChanged();
    fill();
}

void ContactsModel::setFavorites(bool favorites)
{
    if (m_favorites == favorites) return;
    m_favorites = favorites;
    emit favoritesChanged();
    fill();
}

namespace {
// What the user is looking for
class Wanted {
public:
    explicit Wanted(const QString &text) : m_words(ContactsOrder::plain(text).split(u' ', Qt::SkipEmptyParts))
    {
        bool number = true;
        for (const QChar sign : text) {
            if (sign.isDigit()) m_digits += QChar(u'0' + sign.digitValue());
            else if (!sign.isSpace() && !QStringView(u"+-()/.").contains(sign)) number = false;
        }
        if (!number) m_digits.clear();
        for (QString &word : m_words) word.prepend(u' ');
        // 0532 and +90 532 are the same number.
        m_short = m_digits;
        while (m_short.startsWith(u'0')) m_short.remove(0, 1);
        if (m_short.size() < 3) m_short.clear();
    }
    bool is(const ContactEntry &entry) const
    {
        if (!m_digits.isEmpty())
            for (const QString &digits : entry.digits)
                if (digits.contains(m_digits) || (!m_short.isEmpty() && digits.contains(m_short))) return true;
        return std::all_of(m_words.begin(), m_words.end(), [&](const QString &word) { return entry.words.contains(word); });
    }

private:
    QStringList m_words;
    QString m_digits, m_short;
};
}

void ContactsModel::fill()
{
    const Wanted wanted(m_search);
    QList<ContactEntry> rows;
    if (m_contacts)
        for (const ContactEntry &entry : m_contacts->entries())
            if ((!m_favorites || entry.favorite) && wanted.is(entry)) rows.append(entry);

    const qsizetype before = m_rows.size();
    // A few changes come one by one, so that the list stays where it is and can show them.
    QSet<QString> old, fresh;
    for (const ContactEntry &entry : std::as_const(m_rows)) old.insert(entry.id);
    for (const ContactEntry &entry : std::as_const(rows)) fresh.insert(entry.id);
    const qsizetype differences = (old - fresh).size() + (fresh - old).size();
    if (m_rows.isEmpty() || rows.isEmpty() || differences > 20) {
        if (m_rows.isEmpty() && rows.isEmpty()) return;
        beginResetModel();
        m_rows = rows;
        endResetModel();
    } else {
        for (qsizetype i = m_rows.size(); i-- > 0;) {
            if (fresh.contains(m_rows.at(i).id)) continue;
            beginRemoveRows({}, int(i), int(i));
            m_rows.removeAt(i);
            endRemoveRows();
        }
        for (qsizetype i = 0; i < rows.size(); ++i) {
            const ContactEntry &entry = rows.at(i);
            qsizetype from = i;
            while (from < m_rows.size() && m_rows.at(from).id != entry.id) ++from;
            if (from == m_rows.size()) {
                beginInsertRows({}, int(i), int(i));
                m_rows.insert(i, entry);
                endInsertRows();
            } else if (from != i) {
                beginMoveRows({}, int(from), int(from), {}, int(i));
                m_rows.move(from, i);
                endMoveRows();
            }
            if (m_rows.at(i) == entry) continue;
            m_rows[i] = entry;
            emit dataChanged(index(int(i)), index(int(i)));
        }
    }
    if (m_rows.size() != before) emit countChanged();
}

QVariant ContactsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size()) return {};
    const ContactEntry &entry = m_rows.at(index.row());
    switch (role) {
    case IdRole: return entry.id;
    case Qt::DisplayRole:
    case NameRole: return entry.name;
    case FirstRole: return entry.first;
    case LastRole: return entry.last;
    case NicknameRole: return entry.nickname;
    case CompanyRole: return entry.company;
    case PhotoRole: return m_contacts ? m_contacts->photoUrl(entry.id, entry.photo) : QUrl();
    case FavoriteRole: return entry.favorite;
    case NumbersRole: return entry.numbers;
    case AddressesRole: return entry.addresses;
    case SectionRole: return entry.section;
    case BookRole: return entry.book;
    default: return {};
    }
}

QHash<int, QByteArray> ContactsModel::roleNames() const
{
    return {{IdRole, "contactId"}, {NameRole, "name"}, {FirstRole, "first"}, {LastRole, "last"}, {NicknameRole, "nickname"},
        {CompanyRole, "company"}, {PhotoRole, "photo"}, {FavoriteRole, "favorite"}, {NumbersRole, "numbers"},
        {AddressesRole, "addresses"}, {SectionRole, "section"}, {BookRole, "book"}};
}

int ContactsModel::rowOf(const QString &contactId) const
{
    for (qsizetype i = 0; i < m_rows.size(); ++i)
        if (m_rows.at(i).id == contactId) return int(i);
    return -1;
}
