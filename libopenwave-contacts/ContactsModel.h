#pragma once

#include "Contacts.h"
#include <QAbstractListModel>

// Contacts for a list, in the order of the alphabet
class ContactsModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Contacts *contacts READ contacts WRITE setContacts NOTIFY contactsChanged)
    // Words from a name, a company or an address, or a part of a number
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)
    // Only the favorites
    Q_PROPERTY(bool favorites READ favorites WRITE setFavorites NOTIFY favoritesChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Role { IdRole = Qt::UserRole + 1, NameRole, FirstRole, LastRole, NicknameRole, CompanyRole, PhotoRole, FavoriteRole,
                NumbersRole, AddressesRole, SectionRole, BookRole };
    Q_ENUM(Role)

    explicit ContactsModel(QObject *parent = nullptr);

    Contacts *contacts() const { return m_contacts; }
    void setContacts(Contacts *contacts);
    QString search() const { return m_search; }
    void setSearch(const QString &search);
    bool favorites() const { return m_favorites; }
    void setFavorites(bool favorites);

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : int(m_rows.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    // The row of a contact, or -1
    Q_INVOKABLE int rowOf(const QString &contactId) const;

signals:
    void contactsChanged();
    void searchChanged();
    void favoritesChanged();
    void countChanged();

private:
    void fill();
    QPointer<Contacts> m_contacts;
    QList<ContactEntry> m_rows;
    QString m_search;
    bool m_favorites = false;
};
