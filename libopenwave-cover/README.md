# Covers

A cover is the card that stands for a running application in OpenWave's recent apps. Every application
gets one, tinted from its icon. With this library an application shows what the user last did in it.

The launcher draws the cover. An application supplies the content, so covers stay legible and keep one
look, and no application code runs inside the launcher.

## QML

    import OpenWave.Cover 1.0

    ApplicationCover {
        window: root
        headline: "36"
        detail: "12×3="
        accent: "#d85206"
    }

| Property | Meaning |
|---|---|
| `window` | the window the cover stands for; required |
| `headline` | the large line, at most 120 characters |
| `detail` | smaller text under it, at most 300 characters |
| `accent` | the cover colour; without it the launcher takes one from the icon |
| `picture` | a local image file or `qrc` resource |
| `lines` | rows of the list style, at most 12 |
| `style` | `ApplicationCover.Tinted` (default), `Picture`, `Page` or `List` |

`Picture` puts the text over `picture`. `Page` draws a light page with `detail` as its address, showing
`picture` or, without one, `headline` as its title. `List` shows `headline` and `detail` above `lines`.

A line is a string, or an object with `text`, an optional `value` shown at the end of the row, and an
optional `marker` of `"folder"` or `"file"`:

    lines: [{text: "249×12", value: "2,988"}, {text: "Taxes", marker: "folder"}]

The `refreshRequested` signal means the cover is about to be shown. Use it for content that is costly
to produce, such as a picture of a page. The application has very little time, so keep a recent copy too.

An `ApplicationCover` can have children, such as `Timer` and `Connections`.

The application's name is always the one in its manifest; a cover cannot change it. Do not put anything
on a cover that the user would not expect to see in recent apps, such as the address of a private tab.

## C++

Link `OpenWave::Cover`, include `<OpenWave/ApplicationCover.h>`, create an `ApplicationCover`, give it
the window and set the same properties.

The library uses the `openwave_cover_v1` Wayland protocol, in `openwave-cover-v1.xml`. Under another
compositor it does nothing.
