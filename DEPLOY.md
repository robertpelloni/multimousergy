# DEPLOY.md

## Prerequisites
- Windows 10 or later.
- Visual Studio 2022 with C++ Desktop Development workload.
- CMake 3.20+
- A virtual-HID driver on target machines for real input injection (either):
  - **ViGEmBus** driver (default), or
  - **Interception** driver: run `install-interception.exe` on each target (elevated, then
    reboot). Interception provides per-device hardware-level capture; it is the more capable
    option but requires the manual install + reboot step.

## Build Instructions
1. Clone the repository.
2. Open the folder in Visual Studio or use CMake to generate project files.
3. Build the `NetMux` project in Release mode.

To also run the test suite after building (recommended before deploying a new build):

```bash
.\build\NetMuxTests.exe
```

It must end with `All tests passed!` (the suite fails hard if any check count is short).

## Running
1. Run `NetMux.exe` on both PCs.
2. Optionally launch the Electron UI from `ui/` with `npm start` for graphical configuration.
3. Configure IP addresses and screen boundaries via the Electron UI or `netmux.cfg`.
4. Ensure firewall allows UDP/TCP traffic on the designated port (default: 5555).

## Windows Service Mode (background / auto-start)

To run NetMux as a background service that survives logoff and starts on boot, use an
**elevated** prompt on each machine:

```bash
NetMux.exe install      # register as an auto-start Windows service
NetMux.exe start        # start it now (it will also start on boot)
NetMux.exe status       # "running" | "stopped" | "not-installed" | ...
NetMux.exe stop         # stop it
NetMux.exe uninstall    # stop + deregister
```

`NetMux.exe run` hosts the process as a service when launched by the Service Control Manager
(falls back to console mode otherwise); `NetMux.exe console` runs interactively. The service
runs headless (Session 0) without the system tray; use the CLI or telemetry dashboard to
monitor it.


## Telemetry Dashboard

Once the server is running, a live browser-based dashboard is available at:

```
http://localhost:8377/
```

This requires no Electron or additional dependencies � just open in any browser.

**API endpoint:**
```
GET http://localhost:8377/api/status
```

Returns JSON with live peer states (position, latency, drift, selection/conflict status) and file transfer progress.

The dashboard auto-refreshes every 500ms via JavaScript fetch polling.
