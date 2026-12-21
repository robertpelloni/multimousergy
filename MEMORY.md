# NetMux Memory - v0.1.114-alpha

## Cross-Cutting Architecture: Pure Transport-Agnostic Cores (2026-12-08)

Every collaborative/auto-update feature added this session follows one deliberate shape:
**a pure, transport-agnostic, in-memory core + a thin adapter**. Whiteboard, WhiteboardSync,
ClipboardHistory, CommandPalette, SessionRecorder, CursorTheme, DragDropSession/Transfer,
VoiceOverlay, DeltaPatcher, UpdateManifest, UpdatePlanner, UpdateInstaller, UpdateFeedBuilder,
WindowsService all separate the testable logic from OS/network/disk. This is the codebase's
strongest convention — follow it for any new feature.

- **Why it matters**: it made ~60+ unit tests possible without hardware/network/filesystem, and
  it kept the security-critical logic (delta apply, verify-before-commit, manifest decode) testable
  in isolation. When the tested-but-orphaned models were later wired into `NetMuxFramework`, the
  wiring was thin because the logic already existed and was proven.
- **Wire-format convention**: transport-agnostic blobs use `Serialize()`/`Deserialize(blob, ok*)`
  with **length-prefixed fixed-width little-endian** fields (see `DeltaPatcher`, `WhiteboardSync`,
  `UpdateManifest`). Decode is strictly bounds-checked (length caps, truncation + trailing-garbage
  rejection) because feed/packet data is hostile input. There is **no JSON parser** in this
  codebase — JSON is hand-emitted for telemetry only; wire formats are binary length-prefixed.
- **Verify-before-commit** is the auto-update safety invariant: `UpdateInstaller` resolves every
  file, checks its SHA-256 against the plan, and rolls back the whole batch on any mismatch — an
  aborted update is a no-op, never a half-written tree. Keep this invariant if the installer grows.

## Testing Discipline (2026-12-08)

- **NDEBUG silently disables assert()**: tests were being built in Release (`NDEBUG`), turning
  ~329 `assert()` calls into no-ops — green runs proved nothing. Fixed by fail-hard **check-count
  validation** (each test tracks `okCount`/`total` and `std::exit(1)` on mismatch) so a skipped or
  miscounted check is caught. Keep the `okCount`/`total` idiom in every test; a wrong `total` is
  itself caught by the counter (this surfaced real bugs in UpdateInstaller + UpdateFeedBuilder tests).
- The **build is ground truth**. The LSP/opengrep/typos tooling produces many false positives here
  (phantom "No such file" stale-revision errors, `typos:unknown` on `AIMD` = Additive Increase
  Multiplicative Decrease, `*-silent (diagnostics incomplete)` artifacts, stale caches re-reporting
  already-fixed symbols). A clean `cmake --build` + passing `NetMuxTests.exe` is the real signal.
  When a diagnostic names a specific identifier/line, verify against the file + a compile before
  acting — but a genuine undeclared-identifier/compile error IS real (the `m_rollackVersion` typo
  broke the build and was caught this way).

## UI / Electron Architecture

`ui/` is an Electron shell: `main.js` spawns `NetMux.exe` with piped stdio, writes **one command
per line** to its stdin, and reads JSON telemetry from stdout (`--headless`). `preload.js` exposes
a scoped `electronAPI` via contextBridge; `index.html` is a card-based dashboard. The **IPC command
contract** (TRANSFER/RECORD/DRAG*/WB*/HELP/CLEARHISTORY + the JSON telemetry fields) is documented
in `README.md`. New commands need three touches: a `send-command`/specific IPC handler in `main.js`,
an `electronAPI` method in `preload.js`, and a labeled + tooltip-ed button in `index.html`.

## UI and Network Stack Refactor

The UI and Network stacks were significantly refactored to resolve race conditions and usability issues.

- **Asynchronous Connection State**: `NetworkManager` now explicitly tracks `ConnectionState`. This prevents the framework from sending handshake packets before the TCP socket is fully connected.
- **Non-Blocking Logic**: `ReceivePacket` now uses `select` to poll for connection completion on the client side. `SafeSend` also uses `select` to wait for writability instead of busy-looping, which reduces CPU usage during network congestion.
- **Win32 Window Management**: `ConfigGUI` (now replaced by Electron UI in `ui/`) previously implemented a single-instance check using `IsWindow`. The new Electron-based webview architecture provides headless C++ execution with JSON telemetry over stdout.
- **UX Reorganization**: Controls are now grouped logically using group boxes. Ambiguous labels like "Save & Start" have been replaced with "Apply & Connect", and a "Disconnect" button was added to provide a clear exit path for active sessions.

## Architectural Lessons

- **Deferred Handshaking**: Relying on the return value of `connect()` is insufficient for non-blocking sockets. Explicit state tracking and polling via `select` are mandatory for reliable protocol initialization.
- **Win32 Message Passing**: Using `WM_USER + 1` for re-initialization signals is effective but requires careful cleanup of window handles to avoid resource leaks.
- **Resource Lifecycle Guarding**: In decentralized systems, pruning dead peers must trigger recursive cleanup of all associated data structures (file buffers, reassembly queues) to prevent memory exhaustion.
- **UX State Synchronization**: Dynamic UI elements (like button text or status bars) should be driven by the core `ConnectionState` machine to ensure visual feedback matches internal logic.

## Merge Resolution Architectural Lessons

- The UI/Network stack refactor safely isolates the `NetMuxFramework` from the raw connection handlers.
- The `NetworkManager` effectively prevents interleaving by buffering on a per-client basis. Integrating new network flows like WebRTC SDPs into the existing `NetworkManager::SendPacket` pipelines requires careful `std::min` clamping of `payloadSize` against the `payload` buffer (e.g. `sizeof(payload) - 1`) to prevent OOB reads by remote peers parsing strings out of standard statically-sized packet packets.
- The `FileTransferEngine` can be reliably simulated in tests without relying on `NetworkManager` by generating mock `NetMuxPacketType::FileHeader` and `FileData` packets, passing them directly to a local receiver instance, and asserting on `isComplete` and `lastError` enums for SHA-256 verification and chunk reassembly.
- The File Transfer Engine's interruption/resume logic relies on validating the SHA-256 hash and exact file size transmitted in the initial `FileHeader` packet. If a connection drops, resending the header allows the receiver to seamlessly continue appending `FileData` chunks to the existing buffer without discarding previously downloaded data.

## Shell-down audit 2026-12-21 (file tools only)
- VISION parity re-verified: single-page Electron dashboard carries tooltips + real bridge calls, tray exposes Show/Stop, QUIT-over-stdin remains the graceful stop path, VERSION.md stays the single source via CMake configure-depends. No new architectural lessons; external gates unchanged.

## Live-probe lessons 2026-12-22 (verified this pass)
- Prefer curl over PowerShell Invoke-WebRequest for localhost route checks: IWR timed out then threw NullReference on every 200 while 404s still surfaced — curl returned clean codes on all four routes.
- Never redirect a long-lived NetMux stdout into a pipe nobody drains: headless telemetry spam + Perf lines fill the buffer and wedge the backend. Redirect to a log file (or run without --headless) and probe HTTP separately.
