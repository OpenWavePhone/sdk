# Contacts

The phone's contacts for every application, through OpenWave's contacts service: a list with search, all of a contact's
fields, photos, the name for a number, and vCards.

    import OpenWave.Contacts 1.0

    Contacts {
        id: contacts
        active: true
    }
    ListView {
        model: ContactsModel { contacts: contacts; search: field.text }
        section.property: "section"
        delegate: Row {
            required property string name
            required property url photo
            Image { source: photo; sourceSize: Qt.size(64, 64) }
            Text { text: name }
        }
    }

The application names the permission in its `Application.toml`:

    [permissions]
    request = ["contacts.read"]

`contacts.write` includes `contacts.read`. The user is asked the first time that `active` becomes true, and `status` is
`Loading` until there is an answer. An application that can do without contacts sets `mayAsk` to false until the user
opens something that shows them. Phone does this, so that no question comes up while somebody dials.

## Contacts

| Property | Meaning |
| --- | --- |
| `active` | whether the application needs the contacts now |
| `editing` | whether it also wants to change them, which needs `contacts.write` |
| `mayAsk` | whether the user may be asked now; if not, `status` is `NoAccess` until they have said yes |
| `status` | `Off`, `Loading`, `Ready`, `NoAccess` or `Unavailable` |
| `error` | why it is `Unavailable` |
| `canEdit` | whether the user lets the application change contacts |
| `books` | the address books, a list of `{id, name}`; the one on the phone has no name |

These take a function that is called with `(answer, error)`. `error` is empty when it worked.

| Function | Answer |
| --- | --- |
| `get(id, done)` | everything about a contact |
| `save(contact, done)` | the id; without an `id` in it, this is a new contact, and fields that aren't in it stay as they are |
| `remove(ids, done)` | |
| `setPhoto(id, picture, done)` | `picture` is the address of a file or what is in it; the middle of it is used |
| `removePhoto(id, done)` | |
| `match(numbers, done)` | `{id, name, photo}` for each number, empty where nobody has it |
| `importCards(cards, done)` | `{added, known}`; contacts that are there already aren't added again |
| `exportCards(ids, done)` | the vCards; no ids mean all contacts |

`changed()` tells that something is different. A `ContactsModel` follows by itself. What `get` and `match` have answered
has to be asked for again.

A contact has these fields. Empty ones are left out, and the lists are always there.

- `id`, `name`, `book` and `photo`, which the service sets
- `prefix`, `first`, `middle`, `last`, `suffix`, `nickname`, `company`, `department`, `position`, `note`, `birthday`
  (`1999-12-31`) and `favorite`
- `phones`: `{place, kind, number}`
- `emails` and `websites`: `{place, address}`
- `addresses`: `{place, street, postcode, city, region, country}`

`place` is `home`, `work`, `other` or empty. The `kind` of a phone is `mobile`, `fax`, `pager` or empty.

    contacts.save({first: "Ada", phones: [{place: "work", number: "+44 20 7946 0001"}]}, (id, error) => { … })

## ContactsModel

The contacts in the order of the alphabet, which is the one of the phone's language. `search` finds the beginnings of words
in names, companies and addresses, without looking at accents, and parts of numbers. `favorites` leaves only those in the
list. `rowOf(contactId)` is the row of a contact, or -1.

The roles are `contactId`, `name`, `first`, `last`, `nickname`, `company`, `photo`, `favorite`, `numbers`, `addresses`,
`section` and `book`. `photo` is empty or an address for an `Image`. Set the image's `sourceSize`, so that large photos
don't take more memory than they have to.

## C++

Link `OpenWave::Contacts` and include `<OpenWave/Contacts.h>` and `<OpenWave/ContactsModel.h>`. The functions above also
take a `std::function<void(const QVariant &, const QString &)>`. `wantEntries()` loads the list without a model, and
`photo(id, size, done)` gives a `QImage`. The addresses in `photo` need a QML engine.

## Tests

`tests/CMakeLists.txt` builds `contacts-test`, and `tests/test-contacts.sh` runs it in an OpenWave OS tree against the real
service with a database of its own.
