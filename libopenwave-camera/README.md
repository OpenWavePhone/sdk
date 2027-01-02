# Camera

Shows what the phone's camera sees and takes pictures, through OpenWave's camera service.

    import OpenWave.Camera 1.0

    Camera {
        id: camera
        active: Qt.application.state === Qt.ApplicationActive
        onPictureTaken: (name, jpeg) => console.log("saved", name)
    }
    CameraView {
        anchors.fill: parent
        camera: camera
    }
    Button { text: "Take a picture"; onClicked: camera.takePicture(3 / 4) }

The application names the permission in its `Application.toml`:

    [permissions]
    request = ["camera"]

The user is asked the first time that `active` becomes true. While the question is on the screen, `status` is `Starting`,
and the application isn't in front. An application that turns the camera off when it isn't in front has to wait for the
answer first.

## Camera

| Property | Meaning |
| --- | --- |
| `active` | whether the camera should be on; turn it off when nobody sees the application |
| `status` | `Off`, `Starting`, `Running`, `NoCamera`, `NoAccess` or `Unavailable` |
| `error` | why it is `Unavailable` |
| `cameras` | a list of `{id, name, facing, flash}`; `facing` is `"back"`, `"front"` or `"external"` |
| `index` | the camera in the list that is used |
| `frameSize` | the size of the view's pictures |
| `light` | from -1, dark, to 1, bright |

`measure(x, y)` sets `light` so that one place in the picture looks right. `takePicture(aspect, zoom)` takes the middle of
the picture with that width / height. It ends with `pictureTaken(name, jpeg)` or `pictureFailed(message)`. The picture is
saved in the user's `Pictures/Camera`.

`status` becomes `NoCamera` when the camera is pulled out, and `Running` again by itself when there is one. It becomes
`Unavailable` when another application takes the camera over. Set `active` to false and true again to get it back.

## CameraView

The picture fills the item, and what doesn't fit is left out at the sides. `zoom` enlarges its middle, and `mirrored` is
for front cameras. `inPicture(x, y)` turns a point of the item into one for `measure`.

## C++

Link `OpenWave::Camera` and include `<OpenWave/Camera.h>` and `<OpenWave/CameraView.h>`. `frame()` returns the newest
picture after every `frameChanged`. It uses the camera's own memory, so copy it if you need it for longer.

## Tests

`tests/CMakeLists.txt` builds `camera-test`, and `tests/test-camera.sh` runs it in an OpenWave OS tree against the real
service with a camera that is only pretended.
