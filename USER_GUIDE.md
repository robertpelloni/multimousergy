# NetMux User Guide

Task-oriented walkthrough for running and using NetMux. For the full IPC command reference and
build-from-source instructions see `README.md`; for drivers and service-mode install details see
`DEPLOY.md`.

## 1. Prerequisites

- **Windows 10/11 (x64)** for the full experience (input injection, desktop capture, service mode).
- **Visual Studio 2022+** (MSVC) + **CMake** + **Ninja** to build the C++ core.
- **Node.js 18+** for the Electron dashboard.
- A second machine (or a second Windows session) to actually share a cursor across the network.

Optional hardware-level input: the **Interception** or **ViGEmBus** kernel driver (see `DEPLOY.md`).
Without a driver NetMux runs on the **stub** backend — everything works for testing, but no real
input is injected. This is the safe default.

## 2. Build

```bat
build.bat
```

This compiles the C++ core, installs UI dependencies, and **runs the test suite** to verify the
build. A green "Build succeeded!" means the tests passed; a failed test fails the script.

Or manually:

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
build\NetMuxTests.exe        :: verify
cd ui && npm install
```

## 3. Run two peers

NetMux connects a **server peer** (the host whose screen is shared) and a **client peer** (whose
cursor travels into the host).

**Server (host):**

```bat
build\NetMux.exe --server --port 5555 --boundary-x 1919 --left
```

**Client:**

```bat
build\NetMux.exe --client 192.168.1.10 --port 5555 --boundary-x 0 --right
```

- `--boundary-x` is the screen-edge coordinate where the cursor crosses to the other machine.
- `--left` / `--right` set the crossing direction toward the peer.
- Use `run_server.bat` / `run_client.bat` for the same flow with a prompt for the host IP.

Both machines must use the **same port**, and that port must be open through the firewall. The
session and group names in the dashboard must **match** for the peers to sync.

## 4. The dashboard

Run `cd ui && npm start` (Electron) to open the dashboard. It drives the C++ core over a
one-command-per-line pipe and shows live JSON telemetry. Every control has a hover tooltip
explaining what it does. The main sections:

- **Connection** — remote IP, port, display name, optional security key, session + group names.
  Peers only sync when their session/group names match.
- **Rendering** — D3D11 overlay vs GDI fallback, 3D boundary transitions, spatial audio, webcam.
- **Session Commands** — one-shot actions sent to the core: help, start/stop recording, clear
  clipboard history, clear the whiteboard, cancel an in-progress drag.

### Common tasks

| I want to… | Do this |
|---|---|
| Share a cursor | Start the server on the host, then the client pointed at the host IP. |
| Draw together | Use the whiteboard; strokes sync to peers in real time (WBPOINT/WBEND/WBCLEAR). |
| Send a file | Drag it onto the window; it transfers in verified, SHA-256-checked chunks. |
| Send clipboard | Copy on either machine; history is searchable and deduplicated. |
| Record a session | `start-recording` … `stop-recording`; replay is deterministic. |
| Find a command | Open the command palette (fuzzy subsequence search over registered commands). |

## 5. Windows Service Mode

Run NetMux as an auto-start background service (headless, Session 0):

```bat
NetMux.exe install      :: register auto-start service + description (needs admin)
NetMux.exe start        :: start it now (needs admin)
NetMux.exe status       :: query SCM state
NetMux.exe stop         :: stop it (needs admin)
NetMux.exe uninstall    :: remove it (needs admin)
NetMux.exe run          :: host the framework loop as a service (SCM entrypoint)
NetMux.exe console      :: run the same loop in the foreground (no SCM)
```

All verbs except `console` and `status` need an **elevated (admin)** prompt. See `DEPLOY.md` for
the full SCM behavior.

## 6. Auto-update

NetMux ships a complete self-update pipeline: block-based delta patching, a versioned manifest,
and a **verify-before-commit** installer that rolls the whole batch back if any file's SHA-256
doesn't match. To publish an update, generate a feed with `UpdateFeedBuilder` and host the
artifacts at a versioned URL; clients download, verify, and apply atomically. (Hosting the feed is
the one deployment step that needs a real endpoint — see `TODO.md`.)

## 7. Troubleshooting

- **"NetMux executable not found"** — run `build.bat` first; the binary is `build\NetMux.exe`.
- **Peers won't connect** — confirm same port, firewall open, and matching session + group names.
- **No real cursor injection** — the driver isn't installed; NetMux is on the stub backend. Install
  Interception/ViGEmBus (admin + reboot) per `DEPLOY.md`.
- **Service won't install** — the prompt isn't elevated. Re-run as admin.
- **Build succeeds but tests fail** — `build.bat` now reports this and exits non-zero; the
  artifacts exist but are not trustworthy until the tests pass.

## Where things live

| Path | What |
|---|---|
| `src/`, `include/` | C++ core (pure models + thin OS/network adapters) |
| `ui/` | Electron dashboard (`index.html`, `main.js`, `preload.js`) |
| `tests/` | Unit/integration test suite (`NetMuxTests.exe`) |
| `build.bat` / `run_*.bat` | Build-and-verify / launch helpers |
| `ROADMAP.md` / `TODO.md` | Plan and open items |
| `DEPLOY.md` | Drivers, service mode, deployment |
