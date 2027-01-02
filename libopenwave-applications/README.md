# OpenWave application clients

Link `OpenWave::Applications`. `<OpenWave/ApplicationsClient.h>` provides async
registry/lifecycle queries and signals from appd. The compatible
`OpenWaveApplications::launch(appId, arguments, owner, completion)` in
`<OpenWave/ApplicationChannel.h>` now calls appd on the system bus. Completion
indicates handoff acceptance; lifecycle signals and Ocean report later errors.

`openUri("tel:112", …)` opens an address in the application that is there for it. An application receives such addresses
as its arguments, or with the `activate` request if it is running already. It lists their schemes as `uri_schemes` in its
`Application.toml` and sets `accepts_paths = true`. Any application can send them, so nothing should happen on its own:
Phone shows the number of a `tel:` address and leaves the call to the user.

Ocean crossfades into the loading screen, then commits appd's launch ticket.
The daemon creates or activates the process; Ocean associates its Wayland PID
and crossfades into the application. The shell owns no application QProcess.

Applications keep `openwave-app-<PID>.socket` for activation and graceful quit,
using bounded JSON, timeouts and peer credentials. Files accepts a confined
absolute path; Files and Browser support graceful Qt shutdown. appd verifies
peer UID/PID, escalates after its deadline and cleans groups/cgroups and helpers.

Linking the library is enough for SIGTERM to end an application like any other
quit, even while it starts. From `aboutToQuit` on, calls through `openwave_call`
(`<OpenWave/OpenWaveIdentity.h>`) no longer wait for an answer, so a slow service
can't hold an application up. The request itself is still sent.

## Looking for news in the background

An application that isn't on the screen sleeps after 10 seconds. Nothing of it runs then, timers and network
connections included. To look for news from time to time, set `background_refresh = true` in the `Application.toml` and
use `BackgroundRefresh` (`<OpenWave/BackgroundRefresh.h>`):

```cpp
BackgroundRefresh refresh;
connect(&refresh, &BackgroundRefresh::requested, &feed, [&] {
    feed.load([&] { refresh.done(); });
});
```

appd decides when `requested()` comes, at the moment every 15 minutes. The application has 20 seconds and sleeps again
after `done()`. It needs an `ApplicationChannel`, which every application has for opening and quitting.

See [appd's architecture and IPC documentation](https://github.com/OpenWavePhone/openwave-os/blob/main/userspace/appd/README.md) for metadata,
boot, restart policy and root-session limitations. Configure `tests/` with the
exported target SDK. Channel tests check instance transport; layout tests need
appd. The appd QEMU harness runs both alongside lifecycle integration tests.
