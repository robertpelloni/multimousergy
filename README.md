# MultiMousergy (NetMux)

MultiMousergy — internally still **NetMux** (`CMakeLists.txt`: `project(NetMux ...)`) — is a
Windows C++17 application for sharing one mouse across two networked PCs: move your cursor off
the edge of one machine's display and it appears on the other machine as an independent second
cursor, injected through virtual HID drivers, with a D3D11/GDI+ overlay drawing the remote
cursor locally. It also syncs clipboard, files, a collaborative whiteboard, session recording,
and a video/spatial workspace.

## Status

**Active prototype.** Version **0.1.112-alpha** (single source of truth: `VERSION.md`).
MIT licensed (see `LICENSE`).

Recent milestones: the auto-update engine is complete end-to-end, all previously
tested-but-orphaned models are wired into the live event loop, Windows Service Mode and
Voice Overlay cores are in, and the collaborative whiteboard syncs across peers. See
`CHANGELOG.md` for the per-feature detail and `TODO.md` for what remains (largely
external-driver / cross-platform targets).

## What's implemented

Real code under `src/` + `include/`:

- **Input & injection** — `InputEngine.cpp` (low-level mouse hook / raw-input capture),
  `DriverInterface.cpp` (virtual HID injection; ViGEmBus / Interception support exists but is
  **off by default** in CMake: `ENABLE_VIGEM` / `ENABLE_INTERCEPTION` / `NETMUX_USE_NATIVE_DRIVERS`).
- **Networking & sync** — `NetworkManager.cpp` / `PacketSerializer.cpp` (UDP cursor tracking +
  TCP state sync), `SyncModule.cpp` (server-authoritative state correction).
- **Overlay & spatial** — `OverlayEngine.cpp` / `D3D11Overlay.cpp` (remote-cursor overlay),
  `SpatialViewport.cpp`, `VideoEncoder/Decoder.cpp`, `WebRTCManager.cpp`, `WebcamCapture.cpp`
  (spatial-workspace + video chat; the WebRTC pieces are a self-contained H.264 + SDP/ICE
  pipeline, not Google libwebrtc — see `ROADMAP.md`).
- **Collaboration** — `ClipboardModule.cpp` + `ClipboardHistory.cpp` (clipboard sync + history),
  `Whiteboard.cpp` + `WhiteboardSync.cpp` (stroke-based collaborative drawing with network
  stroke sync), `FileTransferEngine.cpp` + `DragDropSession/Transfer.cpp` (drag-drop file
  transfer), `CommandPalette.cpp` (command registry/dispatch), `CursorTheme.cpp`.
- **Auto-update** — `DeltaPatcher.cpp` (block-based binary diff), `UpdateManifest.cpp`
  (versioned descriptor), `UpdatePlanner.cpp` (install decisions), `UpdateInstaller.cpp`
  (verify-before-commit + rollback), `UpdateFeedBuilder.cpp` (generates the manifest + delta/full
  artifacts). Complete client + feed-generation; only artifact hosting remains external.
- **Operations** — `WindowsService.cpp` (Windows SCM service mode), `SystemTray.cpp` (tray icon +
  controls), `TelemetryServer.cpp` (Prometheus `/metrics` + JSON telemetry), `AuthModule.cpp`
  (SHA-256/HMAC), `VoiceOverlay.cpp` (cursor-focus voice binding + bounded audio ring buffer).

Config is via `netmux.cfg`; `build.bat` / `run_server.bat` / `run_client.bat` wrap the CMake
build and launch. The `*.db` files at the root are agent-harness session artifacts, not
application data.

## Building and running

Prerequisites: Windows 10+, Visual Studio 2022, and (for real input injection) a virtual-HID
driver on target machines — ViGEmBus, or Interception via `install-interception.exe` (admin +
reboot).

```bash
mkdir build && cd build
cmake ..
cmake --build . --config Release
```

```bash
NetMux.exe --server --port 5555 --boundary-x 1919 --left
NetMux.exe --client <Server_IP> --port 5555 --boundary-x 0
```

Run `NetMux.exe --help` for the full option list (display/session/group identity, security key,
cursor theme/scale/colors, D3D11/spatial/headless/benchmark modes, and more).

### Windows Service Mode

Run NetMux as a background service (auto-start, survives logoff). Run an elevated prompt for
`install` / `uninstall` / `start` / `stop`:

```bash
NetMux.exe install      # register as an auto-start Windows service
NetMux.exe start        # start it (or it starts on boot)
NetMux.exe status       # "running" | "stopped" | "not-installed" | ...
NetMux.exe run          # host as a service when launched by the SCM (else console)
NetMux.exe console      # run interactively in this window (default)
NetMux.exe uninstall    # stop + deregister
```

## IPC command reference (Electron UI ↔ framework)

The Electron UI drives the framework over **stdin** (one command per line) and reads **JSON
telemetry** from stdout (`--headless`). This is the frontend contract.

### Commands the UI can send (stdin, one per line)

| Command | Arguments | Effect |
| --- | --- | --- |
| `TRANSFER` | `<path> [targetPeer]` | Queue a file transfer to a peer. |
| `RECORD` | `start \| stop` | Toggle session recording (packet capture). |
| `DRAGSTART` | `<file> <sizeBytes>` | Begin a file drag (first step of drag-drop). |
| `DRAGMOVE` | `<x> <y> <targetPeer>` | Move the drag cursor (0 = empty space). |
| `DROP` | — | Resolve the drop: queues real transfers to the hovered peer. |
| `DRAGCANCEL` | — | Abort the current drag. |
| `WBPOINT` | `<x> <y>` | Add a point to the local whiteboard stroke (opens on first point). |
| `WBEND` | — | Finish the stroke and broadcast it to peers. |
| `WBCLEAR` | — | Clear the local whiteboard canvas. |
| `HELP` | — | List all registered commands. |
| `CLEARHISTORY` | — | Clear the clipboard history. |

Unknown commands print `[CommandPalette] unknown command: <cmd> (try HELP)`.

### JSON telemetry the framework emits (stdout)

A single JSON object (via `TelemetryServer` / `--headless`) including peer state plus feature
counters such as `clipboardHistory`, `sessionRecording` (`active`), `commands` (`count`), and
`whiteboard` (`strokes`). Prometheus metrics are served on `/metrics`.

## Docs in this repo

`VISION.md`, `ROADMAP.md`, `TODO.md`, `HANDOFF.md`, `MEMORY.md`, `IDEAS.md`, `CHANGELOG.md`,
`DEPLOY.md`, `AGENTS.md`.
