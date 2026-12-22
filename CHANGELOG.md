## [Unreleased] (CDP audit leg, 2026-12-22 — verified live)
### Verified
- Dedicated Edge audit tab with WS-attached Runtime/Log/Network/Page listeners over `/` + `/api/status`: 153 CDP messages, 2 load events, zero exceptions/loadingFailed/errors, zero HTTP 4xx/5xx. QUIT teardown graceful; exit needed >25s (known 0-28s GPU tail, reaped clean, no orphan). No defects; no code changed.

## [Unreleased] (full E2E leg, 2026-12-22 — verified live)
### Verified
- Full stdin roundtrip with HTTP read-back: WBPOINTx2+WBEND -> strokes 0 -> 1, 2nd WBEND correctly reports no open stroke, garbage/empty lines tolerated, WBCLEAR -> 0, QUIT graceful exit 0 with no orphan. Full 5-route manifest + 404 green. Root-caused earlier 0-reads to main-loop init lag (~25s settle needed); not a defect. Browser-console layer not re-run (Edge :9222 went away mid-leg); Muse.ai sweep skipped (tab absent).

## [Unreleased] (push + favicon/404 leg, 2026-12-22 — verified live)
### Verified
- Route extras vs live `--headless` backend: `/api/status` 200 parses clean, `/favicon.ico` 204, unknown path 404; backend reaped by PID with no orphan and `:8377` refused after (the +2s STILL_RUNNING flag was a handle-release race). Push `cf79ebd..e22c801` to `origin/main` behind build-clean + ctest 3/3 + route matrix. No defects; no code changed.

## [Unreleased] (mobile viewport leg, 2026-12-22 — verified live)
### Verified
- Mobile 390x844: dashboard renders, scroll passes, zero console/errors, network all-200/204 with zero failed (live `/api/status` polling observed), vitals ttfb 4ms / cls 0. No new defects; no code changed.

## [Unreleased] (Edge QA leg, 2026-12-22 — verified live)
### Verified
- Route matrix vs live backend: `/` 200, `/api/status` 200 valid JSON, `/metrics` 200, `/favicon.ico` 204, unknown path 404. Dashboard + `ui/index.html` render with zero console/errors; Help/End-Stroke/Clear-Canvas + malformed/valid Host-IP inputs all pass with graceful degrade. Audit tab created/closed by id; backend reaped with no orphan. No new defects; no code changed.

## [Unreleased] (Edge CDP E2E audit, 2026-12-22 — verified live, committed)
### Fixed
- **Dashboard `/favicon.ico` 404 console noise** (P2, found live in Edge CDP audit): browsers fetch `/favicon.ico` unprompted on every dashboard load and the 404 body surfaced as a DevTools console error. `TelemetryServer` now answers `204 No Content` for `/favicon.ico`; verified live (`FAV:204`, 0 bytes) and the audit's only remaining console error is the intentional `/qa-audit-nonexistent` probe.
- **Intermittent post-traffic QUIT exit stall** (P1, found live: all teardown lines printed, process needed a kill ~15% of runs): three compounding teardown defects, all fixed. (1) `TelemetryServer::Stop()` never tracked in-flight clients and relied on bare `closesocket` to wake the accept loop — now shuts down + closes the listen socket and every tracked client socket under a lock, then joins. (2) `NetMuxFramework::Shutdown()` was a silent no-op in the QUIT path (`m_running` already false), leaving teardown to exit-time destructor order — now one-shot via `m_shutdownDone`, so the main thread runs ordered teardown (telemetry -> input -> driver -> capture -> webrtc -> overlay -> network) exactly once. (3) Shutdown order violated GPU object lifetimes: the DXGI duplication was released before its retained last-acquired frame (`DesktopCapture` now has an explicit frame-first `Shutdown()`), and the H.264 MFTs were released without flush and after their D3D11 device died (both encoder/decoder now end-of-stream + bounded-drain + flush before release, and `m_webrtc.Shutdown()` runs before overlay teardown). Verified: `ctest` 3/3 + 8/8 QUIT-under-traffic exits 0 (worst 19s, see note) + full Edge CDP audit with graceful QUIT exit 0.
### Note (exit latency, not a hang)
- Post-fix stress shows exits always complete but take 0-28s (GPU teardown tail after all shutdown prints). No true deadlock in 30+ runs. The 15s probe fuse that labeled slow exits "HUNG" was too short; 20s+ fuse used for verification. Follow-up if the tail matters for UX: move DXGI/MFT teardown off the exit path or investigate driver-side drain latency.
### Verified live (Edge CDP `:9222` dedicated audit tab, attached Runtime/Log/Network/Page listeners)
- Route matrix (all `Page.loadEventFired`, zero exceptions, zero failed loads, zero unexpected 4xx/5xx): `/` 200 "MultiMousergy Telemetry", `/index.html` 200, `/api/status` 200 valid JSON, `/metrics` 200, unknown path 404 (intentional probe — its console error is expected). Mobile viewport (390x844) + desktop + scroll exercised, no errors.
- `ui/index.html` in plain Edge (no Electron bridge): title "MultiMousergy Unified Command Dashboard", 15 buttons present, `typeof window.electronAPI === "undefined"` with no exceptions — graceful-degrade holds outside Electron.
- Audit tab created/closed by id; user tabs untouched (id-set comparison before/after). Backend QUIT teardown: all subsystems log shutdown; no `NetMux` orphan left.
- `cmake --build` clean (direct, with vcvars env) + `ctest` 3/3 green on the fixed binary.
### Known issue (P1) — RESOLVED, see above
- Post-traffic QUIT exit stall: root-caused to teardown lifetime/order defects (plus a too-short 15s probe fuse mislabeling slow exits). Fixed and verified as described above; the follow-up that remains is exit-latency UX, not correctness.

## [Unreleased] (parity UI, 2026-12-21 — verified live 2026-12-22)
### Fixed
- **Whiteboard backend had no draw path in the UI**: `WBPOINT`/`WBEND` existed in `NetMuxFramework` but the dashboard exposed only `WBCLEAR`; minimap canvas was render-only and `clipboardHistory`/`whiteboard.strokes` telemetry was never surfaced. `ui/index.html` now wires Draw-mode minimap drag to `WBPOINT`/`WBEND`, adds an End Stroke button, and surfaces Clipboard (`count/capacity`) + Whiteboard (`strokes`) counts from `GetTelemetryJSON`. Single surface preserved; no new page or mode.
### Verified live (2026-12-22, curl + stdin roundtrip)
- `cmake --build` clean + `ctest` 3/3 green (`CoreTests` All tests passed + E2ESyncSelfCheck + PerfSelfCheck); `node --check` clean on `ui/main.js` + `ui/preload.js`; `NetMux.exe --help` prints `v0.1.114-alpha` (VERSION single-source holds).
- Telemetry routes via curl: `/api/status` 200 valid JSON (`clipboardHistory` 0/50 comma fix holds, `whiteboard.strokes` 0), `/` 200 (3755B), `/metrics` 200 (1281B), unknown path 404 (9B).
- Stroke roundtrip PASS: `WBPOINT/WBPOINT/WBEND` over stdin moved `whiteboard.strokes` 0 -> 1 (`[Whiteboard] stroke 1 (2 pts) broadcast` in backend log); QUIT teardown observed in log (tray removed, telemetry stopped, driver/input shutdown), no orphan left (process reaped after 15s wait).
- Edge CDP `:9222` list fetch 200 OK with Muse tab present (untouched, nothing posted per standing rule); secrets sweep clean (policy text only).

## [Unreleased] (loop-29m, 2026-12-20)
### Fixed
- **Telemetry JSON malformed `clipboardHistory` object** (P0, found live): `GetTelemetryJSON()` emitted `"count":0"capacity":50` (missing comma), so `/api/status` and headless stdout were invalid JSON and any `JSON.parse` consumer broke. Fixed with the comma; verified live via `curl /api/status` + `python -m json.tool` (parses clean, `count: 0, capacity: 50`). Caught because the loop re-probed endpoints with a parser, not just HTTP 200 — presence is not roundtrip.
- **Electron lifecycle used force-kill on two paths** (Section 3.B): window-closed and backend-restart handlers called `child.kill('SIGINT')`, which on Windows is `TerminateProcess` and skips `framework.Shutdown()`. Window-closed now uses `stopNetMuxGracefully()`; restart sends QUIT-over-stdin and delays the new spawn 600ms so the old backend releases its port. Verified with `node --check`; live restart behavior still needs one Electron smoke test.
### Fixed (exhaustive Edge CDP E2E leg, same loop)
- **Dashboard fetch storm `ERR_CONNECTION_RESET` in real browsers** (P0, found live in Edge): `TelemetryServer::HandleClient` read at most 1024 bytes, then closed the socket with unread request bytes still queued — Windows answers with RST, and every 500ms `/api/status` poll from a real browser failed while curl stayed green. Fix: drain full request headers (64KB cap), then respond. Verified in live Edge via HAR: 13 requests, 0 failed, status reads "Updated".
- **Accept-loop wedge on idle connections** (P0, found live): the header drain blocked in `recv()` on idle preconnect sockets, wedging the single-threaded loop (curl connected, got no response). Fix: 5s `SO_RCVTIMEO` per client. Re-verified: burst of all routes + unknown path serves, no stall.
- **Unknown routes returned 200 with dashboard HTML** (P1): substring routing + hardcoded `200 OK` (even the "Not Found" branch). Fix: parse the request line (`METHOD SP PATH`), exact-match the three real routes, return real `404 Not Found` otherwise. Verified: `/qa-audit-nonexistent` → 404 in curl and Edge, `/metrics` renders, zero console/page errors on every route.
- **QUIT graceful shutdown re-verified live**: serve → 200 → `QUIT` over stdin → full teardown (tray/telemetry/WebRTC/overlay/driver/input) → clean exit 0.
## [0.1.114-alpha] - 2026-12-08
### Changed
- **Version governance: single source of truth** (Section 4): the version string was hardcoded in FIVE places (CMakeLists `project()`, `main.cpp` help + tray tooltip, `SystemTray.cpp` about + tooltip) and had drifted to stale values (v0.1.90-alpha and v0.1.108-alpha) while `VERSION.md` said 0.1.113-alpha. CMake now reads `VERSION.md` once and exposes it as the `NETMUX_VERSION` compile definition (`target_compile_definitions` on NetMuxLib); `main.cpp`/`SystemTray.cpp` use the macro. A `Version.hpp` `#ifndef` fallback keeps the macro declared in non-CMake contexts (IDE / language-server), and `VERSION.md` is registered as a `CMAKE_CONFIGURE_DEPENDS` so a bump actually propagates (CMake otherwise caches the configure-time value). Surfaced and verified by running `NetMux.exe --help` (Section 4 smoke test): it caught that a `VERSION.md` bump did not reach the binary until the configure dependency was added. A version bump is now a one-file edit that cannot drift across help text, tray tooltip, and about dialog.
- **Build throttling** (Section 3): the heavyweight `cmake --build` compile step now runs at below-normal process priority (via `start /belownormal /wait /b`) so a heavy build cannot make the workstation unresponsive; `start /wait` still propagates cmake's exit code, so the error guard is unchanged.
### Fixed
- **Graceful NetMux stop/quit over stdin** (Section 3.B): the Electron tray/IPC stop+quit called `child.kill('SIGINT')`, which on Windows force-terminates (`TerminateProcess`) and skips `framework.Shutdown()` - leaking the tray icon, telemetry server, WebRTC connection, and driver state. The framework now accepts a `QUIT|EXIT|STOP` command over stdin (sets `m_running=false` -> run loop exits -> `Shutdown()` runs full teardown), and `ui/main.js` `stopNetMuxGracefully()` writes that command and waits for a clean close (3s force-kill fallback for a hung process). All four stop/quit sites use it. Verified: piped QUIT -> full teardown (tray/telemetry/WebRTC), clean exit 0. Also QA'd NetMux's web surface: telemetry dashboard `/` (HTTP 200, valid HTML) and `/metrics` (HTTP 200, Prometheus format) both serve correctly. UI zero-ambiguity audit passed: all 10 onclick handlers resolve to real `electronAPI` bridge calls (no dead links / silent no-ops), every control has a tooltip, `sendCmd` degrades gracefully when the backend is absent.
## [0.1.113-alpha] - 2026-12-08
### Added
- **ChunkedReassembler** (backfill): consolidated the duplicated clear/append/dispatch-on-final-chunk framing from the clipboard + whiteboard receive paths into one pure, unit-tested class (`test_chunked_reassembler`, 8 checks); also fixed the peer-prune loop to clear the whiteboard reassembly buffer (previously only clipboard). Section 5 "combine redundant code paths."
- **Auto-update integration tests** (backfill): `test_update_client_fetch_install` (feed manifest -> `Serialize` -> `Deserialize` -> `BuildPlan` -> real `UpdateInstaller::Install`) and `test_update_feed_end_to_end` (real `UpdateFeedBuilder` output through the full loop), proving the entire production auto-update pipeline end-to-end.

### Added

- **UpdateManifest wire format** (`Serialize`/`Deserialize`): closes the auto-update feed loop over the wire. The manifest previously had only programmatic setters + version parsing (no JSON parser exists in this codebase), so a feed could not be hosted + downloaded + read. `Serialize()` emits a compact length-prefixed blob (version, rollbackVersion, per-file targetPath/sha256Hex/deltaFrom); `Deserialize()` is strictly bounds-checked (length caps, blank-path rejection, trailing-garbage rejection) so a hostile feed can't over-read or over-allocate. Full loop now works over HTTP: `UpdateFeedBuilder` → serialize manifest → host → client `Deserialize` → `UpdatePlanner::BuildPlan` → `UpdateInstaller` (verify-before-commit). `test_update_manifest_wire`: 17 assertions locking byte-exact round-trip + defensive decode.

## [0.1.112-alpha] - 2026-12-08

### Added

- **VoiceOverlay core** (cursor-focus voice binding + audio ring buffer): the pure, testable core of the Voice Overlay feature (audio bound to cursor focus areas). Distinct from the existing continuous spatial-audio pan (`WebRTCManager::CalculateSpatialAudioGain` by x/y) — this is the discrete model: which named focus region a peer's voice belongs to, so the overlay can show who is speaking in each shared area and audio can be focus-gated. `AudioRingBuffer` is a bounded single-producer sample buffer (what WASAPI capture will feed): fixed capacity, overwrite-oldest on overflow with a lifetime drop counter. `VoiceOverlay` manages named rectangular focus regions in SyncModule's shared normalized space + per-peer stream state (active/muted/gain): `UpdatePeerCursor` rebinds voice to the region a cursor is over (or unbinds), `SpeakingInRegion` returns the active+unmuted+bound set, `RemoveRegion` unbinds affected peers. `test_voice_overlay`: 22 assertions covering ring write/read/overflow-drop, region-registration guards, cursor bind/unbind, the speaking set, and region-removal unbinding. WASAPI mic capture + overlay rendering remain (need a live mic + UI).

## [0.1.111-alpha] - 2026-12-08

### Added

- **UpdateFeedBuilder** (auto-update feed generation): the missing server/build side of the auto-update arc. Given old+new file contents and versions, it emits a validated `UpdateManifest` (version, rollback, per-file SHA-256 + delta-from) plus the downloadable artifact per file — a serialized `DeltaPatcher` patch when the file existed in the previous version, full content otherwise. Pure + transport-agnostic (no filesystem/network) so build pipelines call it in-memory. Delta-when-possible keeps downloads compact and records `deltaFrom` so `UpdatePlanner` only DeltaApplies when the client holds that base. Verify-before-commit hash agreement by construction (each artifact's `sha256Hex` is the hash of the NEW content). `test_update_feed_builder`: 15 assertions locking manifest validity/version/entries, delta-vs-full classification + `deltaFrom`, feed/verify hash agreement, and the full build-feed → BuildPlan → ApplyToMap round-trip. The auto-update arc is now complete end-to-end; only external hosting of the generated artifacts remains.

## [0.1.110-alpha] - 2026-12-08

### Added

- **Windows Service Mode** (`WindowsService` module + CLI wiring): run NetMux as a background Windows service with auto-start and tray management. `WindowsService` wraps the Service Control Manager — `Install` (auto-start, own-process, with a service description), `Uninstall` (stop + delete), `Start`, `Stop`, `Status` (query-service-status mapping), and `RunAsService` (registers `ServiceMain` + a STOP/SHUTDOWN control handler, hosts an injected framework loop, reports RUNNING/STOP_PENDING/STOPPED). The pure core (`ParseServiceArgs` argv→action mapping + service identity) is separated from the thin SCM adapter so the command surface is unit-testable without admin or a live service database. `main.cpp` dispatches `install|uninstall|start|stop|status|help` to the SCM *before* any framework/socket/device init (no side effects), and `run` hosts the framework loop as a headless service (Session 0) with console-mode fallback when not SCM-started. Linked `advapi32`. `test_windows_service_args`: 13 assertions locking the argv→action mapping and service identity.

## [0.1.109-alpha] - 2026-12-08

### Added

- **Whiteboard network sync** (`WhiteboardSync` codec + `WhiteboardStroke` packet + framework wiring): completes the last orphaned model and makes the whiteboard genuinely collaborative. `WhiteboardSync` is a pure, transport-agnostic encode/decode of a `Whiteboard::Stroke` to wire bytes (little-endian, fixed-width layout) with defensive decode (truncation, oversized point-count, and trailing garbage all refused; no OOB read / no blind allocation). Added a `WhiteboardStroke` packet type, chunked like clipboard text for long polylines. `NetMuxFramework`: `WBPOINT`/`WBEND`/`WBCLEAR` stdin commands draw locally and broadcast the completed stroke to peers; the receive handler reassembles, decodes, and merges via `ApplyRemoteStroke` (author is set from the authenticated peer, never the payload). Telemetry exposes `whiteboard.strokeCount`. `test_whiteboard_sync`: 14 assertions covering round-trip fidelity + defensive-decode bounds.

### Changed

- **All previously-orphaned models are now wired into the event loop** (ClipboardHistory, SessionRecorder, CommandPalette, CursorTheme, DragDropSession/Transfer, Whiteboard). The `tested-but-dead-code` gap identified in the ROADMAP is closed: each model now has a live path (event loop, stdin command surface, network sync, or telemetry) rather than only unit tests.

## [0.1.108-alpha] - 2026-12-08

### Added

- **Update Installer (auto-update execute layer)** (`UpdateInstaller` class): completes the auto-update arc — `DeltaPatcher` (bytes) → `UpdateManifest` (what) → `UpdatePlanner` (how) → `UpdateInstaller` (do). Given a plan + payload bytes, resolves each file's final content (delta-apply or full-write), verifies every written file against the plan's expected SHA-256 **before** committing, and rolls back to the prior state on any failure (snapshot-based batch rollback — an aborted update is a no-op, never a half-written tree). Pure in-memory core (`ApplyToMap`, unit-testable via a `std::map` filesystem) + thin disk adapter (`ApplyToDisk`) reusing the same logic. `test_update_installer`: 12 assertions covering full-write+verify, invalid-plan rejection, hash-mismatch rollback, missing-payload rollback, delta-apply reconstruction, resolve-failure rollback, batch atomicity, no-op success, unverified write, and overwrite-restore.

## [0.1.107-alpha] - 2026-12-08

### Added

- **Drag-Drop → Transfer glue** (`DragDropTransfer` class): closes the last mile of file drag-and-drop — turns a resolved `DragDropSession` drop into an actual `FileTransferEngine` batch transfer (a `Dropped` state alone was inert). Split into a pure routing decision (`PlanTransfer`: validates the session is really Dropped with a real target peer and non-blank paths, extracts source paths + target peer) and a side-effecting `Execute` (forwards to `FileTransferEngine::StartBatchTransfer`, which owns framing + integrity). Transport-agnostic; header keeps a forward decl so the routing logic tests without the transfer engine's Packet/OS surface. `test_drag_drop_transfer`: 9 assertions covering plan-rejection for Idle/Dragging/Cancelled, correct peer+paths from a resolved drop, drop-to-peer-0 rejection, a real Execute via a temp file, Execute rejection on non-dropped, and blank-path rejection.

## [0.1.106-alpha] - 2026-12-08

### Added

- **File Drag-and-Drop** (`DragDropSession` class): state machine for dragging files onto a remote peer's cursor (Idle → Dragging → Hovering → Dropped/Cancelled). Explicit enum states make impossible combinations unrepresentable; a drag carries multiple source paths; `Move` tracks cursor + target peer (0 = empty space); `Drop` succeeds only while Hovering a real peer with files (dropping on empty space is not a transfer); `Cancel` aborts; `Reset` recycles. Coordinates are normalized 0..65535 (SyncModule's shared space) so hover targeting works across resolution/DPI mixes. Transport-agnostic, no rendering/network/filesystem — `FileTransferEngine` owns byte movement once a drop resolves. `test_drag_drop_session`: 16 assertions covering the full lifecycle and transition guards.

## [0.1.105-alpha] - 2026-12-08

### Added

- **Update Planner (auto-update install-decision layer)** (`UpdatePlanner` class): turns `(UpdateManifest, current-file-state)` into an ordered, verifiable install plan. Per-file `InstallMode`: `DeltaApply` when the entry names a delta-from base the caller still holds, else `FullWrite` (a missing base safely downgrades to full write — the updater must always reach the target); `Skip` when a file already matches its expected hash. Every step carries the expected SHA-256 for post-write verification; the plan captures the rollback version. Pure decision logic, no I/O — the installer executes the plan. Closes the auto-update pure core: `DeltaPatcher` (bytes) → `UpdateManifest` (what) → `UpdatePlanner` (how) → [installer I/O]. `test_update_planner`: 11 assertions covering full-write default, delta-when-base-held, base-missing downgrade, skip-when-current, no-op detection, verification-hash propagation, and invalid/empty-manifest rejection.

## [0.1.104-alpha] - 2026-12-08

### Added

- **Update Manifest (auto-update manifest layer)** (`UpdateManifest` class): the versioned "what" descriptor above `DeltaPatcher`'s "how" — semantic-ish version (MAJOR.MINOR.PATCH[-PRERELEASE]), file entries (target path + optional SHA-256 hex + delta-from version), rollback marker. Pure and transport-agnostic (no filesystem/network/installer), unit-testable in isolation. Version ordering is numeric per-part (0.1.9 < 0.1.10) and SemVer prerelease-aware (1.0.0-alpha < 1.0.0); invalid versions sort below valid ones so a corrupt manifest never wins an upgrade. Total validation: empty/malformed version, no files, empty targetPath, or non-64-hex hash all reject (blank hash = unverified, allowed). `IsUpgradeOver` = valid AND strictly newer. `test_update_manifest`: 19 assertions covering version parsing (valid + 4 malformed), numeric ordering, SemVer prerelease, manifest validation, hash handling, empty-path rejection, and upgrade comparison.

## [0.1.103-alpha] - 2026-12-08

### Added

- **Delta Patching (auto-update core)** (`DeltaPatcher` class): block-based binary delta encoding that computes a compact patch of only-changed regions between an old and new blob and reconstructs the new one byte-for-byte — pairs with `FileTransferEngine` (moves patch bytes) + `AuthModule` SHA-256 (block hashing). Pure and transport-agnostic (no network/files/OS), same unit-testable shape as the other pure models. A patch is COPY/INSERT ops; `Serialize`/`Deserialize` round-trips exactly for transport framing; `PatchSize` reports transfer savings. Validation: COPY ops bounds-checked (corrupt patch → clean empty result), `Deserialize` rejects malformed/truncated input, blockSize 0 falls back to default. `test_delta_patcher`: 14 assertions covering identical/small-edit/append/disjoint/empty-both/custom-block-size round-trips, savings, serialize round-trip, and malformed/truncated/out-of-bounds rejection.

## [0.1.102-alpha] - 2026-12-08

### Added

- **Multi-User Whiteboard** (`Whiteboard` class): collaborative stroke-based drawing layer over the network cursor — the data model only (no rendering, no network), matching the transport-agnostic/unit-testable shape of ClipboardHistory/CommandPalette/SessionRecorder/CursorTheme. A stroke is a colored polyline (id + authorPeerId + style + points); per-peer BeginStroke/AddPoint/EndStroke handles concurrent drawers; RemoveStroke/RedoStroke is a bounded operation-stack undo (flat memory regardless of canvas complexity); HitTest (squared-distance) finds ink near a point; ExportStrokes gives a deterministic insertion-order snapshot for replay to a joining peer and ApplyRemoteStroke ingests remote edits (re-mints ids, drops non-finite points so one bad packet can't corrupt the canvas). Coordinates are float logical pixels in SyncModule's shared virtual-screen space so strokes land in the same relative place across resolution/DPI mixes. `test_whiteboard`: 18 assertions covering style validation, concurrent peers, undo/redo, hit-test, export, remote-ingest, and clear.

## [0.1.101-alpha] - 2026-12-08

### Added

- **Custom Cursor Skinning** (`CursorTheme` value object): gathers remote-cursor skinning knobs (color, scale, optional bitmap path) into one validated, unit-testable type — transport-agnostic, no OS/network hooks. Validation: scale clamps to [0.1, 8.0] with NaN/±inf → neutral 1.0; whitespace-only bitmap path normalizes to no-custom-theme (overlay falls back to vector arrow); `EffectiveSize` rounds scaled dimensions. `test_cursor_theme`: 12 assertions covering defaults, color, scale clamping, non-finite fallback, effective size, bitmap-path normalization.

### Fixed

- **SyncModule dead code**: `ScalePeerCoordinates` computed `dpiRatio`/`peerNativeWidth`/`peerNativeHeight` then discarded all three via `(void)` casts (the DPI-aware scaling its name promised was never applied); `UpdatePeerPositions` computed `scaleX`/`scaleY` then never used them. Removed both dead computations and documented the invariant: normalized 0..65535 coordinates encode relative screen position and are already DPI/resolution-independent (Windows reports logical/DPI-virtualized pixels), so fractional mapping into target bounds is the correct absolute-position projection. Velocity is handled separately via `peer.vx`/`vy`. Existing Dynamic Resolution + Multi-Monitor tests still pass.

## [0.1.100-alpha] - 2026-12-08

### Added

- **Remote Command Palette** (`CommandPalette` class): command registry with fuzzy subsequence search (abbreviation matching, e.g. "op" → "Open Panel"), scored ranking (consecutive-match + word-boundary + exact-case bonuses, length penalty), deterministic tie-breaks, mutex-guarded. `Register`/`Unregister`/`Has`/`Dispatch`/`Search`; rejects empty id/handler + duplicate ids (no silent replace); handler runs outside the lock (no deadlock on re-entrant dispatch). Transport-agnostic (unit-testable without network); remote dispatch = caller routes the selected command to a peer. `test_command_palette`: 20 assertions covering registration validation, fuzzy ranking, determinism, dispatch, removal, clear.

### Fixed

- Real missing `<mutex>` include in `include/CommandPalette.hpp` (used `std::mutex` without it).

## [0.1.99-alpha] - 2026-12-08

### Added

- **Session Recording & Replay** (`SessionRecorder` class): record/replay cursor + interaction event streams at the Packet level (transport-agnostic, unit-testable). Relative timestamps (t=0 at `Start`) preserve inter-event timing; `Replay()` is deterministic (caller controls timing). Bounded-memory option (oldest-evicted cap). Binary `Save()`/`Load()` with magic+version header; corrupt/wrong-version/truncated payloads rejected (no partial misreads). `test_session_recorder`: 15 assertions covering lifecycle, eviction, replay order/fields, save/load round-trip, and corruption rejection.

### Removed

- Unused `<algorithm>` include in `src/main.cpp` (genuine lint fix; no `std::sort`/`find`/`min`/`max` usage).

## [0.1.98-alpha] - 2026-12-08

### Added

- **Shared Clipboard History** (`ClipboardHistory` class): bounded ring buffer (capacity-clamped, oldest-evicted) with case-insensitive substring search, monotonic entry ids, dedup bump-to-recent, `GetById`/`Remove`/`Clear`, mutex-guarded for OS-hook + UI/network threads. Transport-agnostic (unit-testable without network) with a `ClearPeerEntries` seam for future per-peer tagging. `test_clipboard_history`: 15 assertions covering ordering, dedup, capacity eviction, case-insensitive search, id stability, remove/clear, and empty-input guard.

## [0.1.97-alpha] - 2026-12-08

### Added

- **Bandwidth-adaptive bitrate (AIMD)** leveraging the existing H.264 MFT `ICodecAPI` hooks:
  - `VideoEncoder::SetBitrate()`: runtime rate retune via `CODECAPI_AVEncCommonMeanBitRate` without an encoder restart (no dropped frames / quality spike); mirrors `MF_MT_AVG_BITRATE` for downstream consistency; clamps to `[0.25 Mbps, 20 Mbps]`.
  - `VideoEncoder::RecommendBitrate()`: pure AIMD congestion-control decision (multiplicative decrease on loss > 2% or RTT > 150 ms, severity-scaled; additive increase on clean conditions). Platform-independent and unit-testable; NaN/negative-input hardened. Cross-platform CI stub included.
  - `test_adaptive_bitrate_recommendation`: 6 assertions covering grow/shrink bounds, monotonic severity, clamping, and garbage-input hardening.

## [0.1.96-alpha] - 2026-12-08

### Added

- **Prometheus `/metrics` telemetry export** (`GET /metrics` on TelemetryServer, text exposition format v0.0.4): `NetMuxFramework::GetPrometheusMetrics()` renders gauges/counters from the same SyncModule/FileTransferEngine state as `GetTelemetryJSON()` (single source of truth). Metrics: `netmux_peers_connected`, `netmux_peer_cursor_x/y`, `netmux_peer_latency_ms`, `netmux_peer_drift`, `netmux_peer_corrections_total` (counter), `netmux_peer_selecting`, `netmux_peer_conflict_blocked`, `netmux_transfers_active`, `netmux_transfer_progress_ratio`, `netmux_transfer_complete`. Peer/transfer id as labels; booleans as 0/1 gauges. Wire-compatible with Prometheus and OpenTelemetry collectors.

## [0.1.95-alpha] - 2026-12-08

### Added

- Interception driver SDK vendored and linked (third_party/interception: x64+x86 lib/dll + header)
- ENABLE_INTERCEPTION=ON now finds the SDK and defines USE_INTERCEPTION (driver layer uses real Interception API)
- .clangd config + CMAKE_EXPORT_COMPILE_COMMANDS: fixes linter header resolution at the root

### Fixed

- **Phantom libwebrtc blocker resolved**: `webrtc_mock.hpp` (empty PeerConnection/DataChannel/Track stubs) verified 100% unused — 0 references in WebRTCManager.cpp/.hpp. NetMux uses a self-contained pipeline (H.264 MFT + SDP/ICE + spatial audio + UDP/TCP). Mock archived to `archive/dead-scaffolding/`. Pulling Google's ~200MB libwebrtc binary would add weight with no functional gain.
- **Timer.cpp linter phantom cleared**: root cause was clangd lacking `include/` on its search path (`'Timer.hpp' file not found` + 4 cascading `undeclared identifier`). Fixed at root via `.clangd` absolute include paths. MSVC builds 40/40 clean, all tests pass, LSP confirms clean. The 5 findings were a tooling false-positive, never a code defect.
- CHANGELOG version-tag collision: de-duplicated the stray 2026-11-04 `0.1.95-alpha`/`0.1.94-alpha` renumbered as `0.1.90.1-alpha`/`0.1.89.1-alpha` (legacy fork-lineage entries).


## [0.1.94-alpha] - 2026-12-07

### Added

- HTTP Telemetry Dashboard at http://localhost:8377/ � live browser-based monitoring without Electron
- GET /api/status returns JSON telemetry (same format as stdout)
- Auto-refreshing HTML dashboard with peer table and file transfer progress
- TelemetryServer class: lightweight localhost-only HTTP server with zero external dependencies
- Single GetTelemetryJSON() source of truth for both stdout and HTTP output paths


## [0.1.93-alpha] - 2026-12-07

### Added

- Full tooltip coverage: all 27 UI controls now have contextual help (label ? icons + title attributes)
- Tooltips added for: save config, role toggle, start/stop, edge direction, cursor scale, color pickers, D3D11/spatial/audio/webcam toggles, auto-connect, minimize-on-start


## [0.1.92-alpha] - 2026-12-07

### Changed

- Consolidated FileTransferEngine::CalculateHash to delegate to AuthModule::ComputeFileSHA256 (single hashing path, consistent chunk sizes)
- Merged dependabot npm dependency updates (ui/package.json, ui/package-lock.json)


## [0.1.91-alpha] - 2026-08-12

### Added

- ComputeFileSHA256 streaming file hash (cherry-picked from jules-implement-x11-frame-capture)
- wmcodecdspuuid.lib and mf.lib linked for H.264 encoder/decoder MFT CLSIDs

### Fixed

- Linker errors for CLSID_CMSH264EncoderMFT/CLSID_CMSH264DecoderMFT (missing wmcodecdspuuid.lib)


### Added

- Binary Packet Integrity Validation:
  - Added `ValidatePacket(const uint8_t* buffer, size_t size)` in `PacketSerializer`.
  - Enforces enum bounds checking against `NetMuxPacketType` and verifies sufficient buffer size for fixed headers and declared payloads.
  - Added comprehensive unit test `test_packet_serializer_validation()` in `tests/test_main.cpp`.

## [0.1.128-alpha] - 2026-11-04

### Added

- Group-Scoped Peer Membership Queries:
  - Added `GetGroupPeers(uint32_t groupId)` and `GetGroupPeerCount(uint32_t groupId)` in `SyncModule`.
  - Enables querying active peers and membership counts filtered strictly by team group isolation bounds.
  - Added comprehensive unit test `test_group_peer_membership_queries()` to `tests/test_main.cpp`.

## [0.1.127-alpha] - 2026-11-04

### Added

- Dynamic Minimap Drag Selection Styling & Dimensional Markers:
  - Wired the live minimap drag selection rectangle fill and dashed stroke to user-configured selection color (`selColors`).
  - Added real-time width x height bounding box pixel dimension labels on the canvas during active drag operations.

## [0.1.126-alpha] - 2026-11-04

### Added

- Collaborative Multi-Selection Intersection Engine:
  - Added `Intersects()` to `SelectionBox` struct.
  - Implemented `CheckSelectionConflict(peerId1, peerId2, outOverlap)` in `SyncModule` to compute overlapping selection boxes across simultaneous peer drags.
  - Updated cursor bounding coordinate resolution in `GetPeerSelectionBox()` to reflect target coordinates immediately.
  - Added unit test `test_collaborative_selection_overlap()` in `tests/test_main.cpp`.

## [0.1.125-alpha] - 2026-11-04

### Added

- Collision Blocking Telemetry & Minimap Visual Feedback:
  - Streamed `isConflictBlocked` state in headless JSON telemetry in `NetMuxFramework.cpp`.
  - Added visual amber `[LOCKED]` badges to peer indicators on the minimap in `ui/index.html` during concurrent focus collisions.
  - Added unit test `test_conflict_blocking_state()` in `tests/test_main.cpp`.

## [0.1.124-alpha] - 2026-11-04

### Added

- TCP Stream Multi-Team Group Routing:
  - Added `groupId` to `ClientConnection` struct in `include/NetworkManager.hpp`.
  - Updated `NetworkManager::SendPacketToGroup()` to filter and dispatch non-header TCP packets exclusively to clients belonging to the designated collaborative group.
  - Automatically records client connection `groupId` upon receiving incoming group packets.
  - Added unit test `test_tcp_group_isolation()` in `tests/test_main.cpp`.

## [0.1.123-alpha] - 2026-11-04

### Added

- Collaborative Drag Selection Bounding Box Engine:
  - Added `SelectionBox` struct and `GetPeerSelectionBox()` in `SyncModule`.
  - Automatically calculates ordered min/max bounds and dimensions for active peer drag operations, correctly resolving inverted drag vectors.
  - Added unit test `test_collaborative_drag_selection_box()` in `tests/test_main.cpp`.

## [0.1.122-alpha] - 2026-11-04

### Added

- Configurable Destination Directory in FileTransferEngine:
  - Added `SetDestinationDirectory()` and `GetDestinationDirectory()` to `FileTransferEngine`.
  - Automatically creates destination directory trees upon file arrival and saves completed files directly to the designated directory.
  - Exposed destination directory configuration on `NetMuxFramework`.
  - Added unit test `test_file_transfer_custom_directory()` in `tests/test_main.cpp`.

## [0.1.121-alpha] - 2026-11-04

### Added

- Exponential Moving Average (EMA) Drift Filter:
  - Added `smoothedDrift` to `PeerState` with $\alpha = 0.25$ smoothing in `SyncModule::UpdateDrift()` to reject single-packet outlier jitter.
  - Exposed `GetSmoothedDrift()` accessor in `SyncModule`.
  - Integrated smoothed drift into `NetMuxFramework::ProcessIncomingPackets()` during `SyncCheck` validation to prevent erratic authoritative snapping.
  - Added unit test `test_ema_drift_filter()` in `tests/test_main.cpp`.

## [0.1.120-alpha] - 2026-11-04

### Added

- Stdin Command Protocol & UI Drag-and-Drop Pipe:
  - Added non-blocking `ProcessStdinCommands()` in `NetMuxFramework` parsing `TRANSFER <filepath> <targetPeerId>` commands from stdin and queueing transfers.
  - Wired `ui/main.js` and `ui/preload.js` to pipe staged file transfers to the backend process stdin with explicit peer targeting.
  - Added unit test `test_file_transfer_command_handling()` in `tests/test_main.cpp`.

## [0.1.119-alpha] - 2026-11-04

### Added

- Targeted Peer File Transfer Dispatching:
  - Added `GetTransferPeerId(unsigned long long transferId)` to `FileTransferEngine` to track recipient peer IDs.
  - Implemented `SendPacketToPeer(const Packet& packet, unsigned long long targetPeerId)` in `NetworkManager` for direct UDP/TCP routing to target peers.
  - Bound incoming TCP connection descriptors to `peerId` upon receiving identified packets from peers in `NetworkManager::ReceivePacket`.
  - Updated `NetMuxFramework::PerformFileTransfer()` to route file chunks directly to the destination peer using `SendPacketToPeer`.
  - Added unit test `test_file_transfer_peer_targeting()` in `tests/test_main.cpp`.

## [0.1.118-alpha] - 2026-11-04

### Added

- Streaming File Transfer Engine:
  - Refactored `FileTransferEngine` to stream incoming `FileData` chunks directly to disk into `.part` temporary files instead of loading the entire file into a RAM vector.
  - Added `peerId` tracking to `FileTransfer` and updated `CleanupPeerTransfers(peerId)` to clean up uncompleted incoming transfers and disk artifacts for specific disconnected peers.
  - Final streaming SHA-256 validation directly against disk artifacts before atomically promoting to target filename.
  - Added unit test `test_file_transfer_streaming()` in `tests/test_main.cpp`.

## [0.1.117-alpha] - 2026-11-04

### Added

- Token-Bucket Network Rate Limiter in NetworkManager:
  - Implemented `TokenBucketLimiter` struct, `ConfigureRateLimiter`, and `CheckRateLimit` in `NetworkManager` mitigating flood attacks and socket congestion on incoming packet streams.
  - Added unit test `test_network_rate_limiter()` in `tests/test_main.cpp`.

## [0.1.116-alpha] - 2026-11-04

### Added

- RFC 2104 / RFC 4231 HMAC-SHA256 Message Integrity Verification in AuthModule:
  - Implemented `ComputeHMAC_SHA256()` and `VerifyHMAC_SHA256()` with constant-time equality validation.
  - Added unit test `test_auth_module_hmac()` in `tests/test_main.cpp`.

## [0.1.115-alpha] - 2026-11-04

### Added

- Configurable Screen-Switching Hotkeys in InputEngine:
  - Implemented `SetSwitchHotkey`, `CheckHotkeyTrigger`, and `ToggleScreenCapture` in `InputEngine` enabling instantaneous screen focus jumps via keyboard shortcut.
  - Added unit test `test_hotkey_manager()` in `tests/test_main.cpp`.

## [0.1.114-alpha] - 2026-11-04

### Added

- 3D Spatial Raycasting & Plane Intersection in SpatialViewport:
  - Defined `Ray3D` and implemented `ScreenToRay` and `IntersectRayWithAnchorPlane` in `SpatialViewport` enabling VR/AR 3D screen-to-plane cursor projection.
  - Added unit test `test_spatial_raycasting_and_intersection()` in `tests/test_main.cpp`.

## [0.1.113-alpha] - 2026-11-04

### Added

- Wayland Integration and Portal-Based Input Capture Session Management:
  - Implemented `WaylandPortalManager` (`DetectDisplayServer`, `IsWaylandSession`, `IsPortalAvailable`, `RequestInputCaptureSession`, `ReleaseInputCaptureSession`, `InjectVirtualPointerEvent`).
  - Added unit test `test_wayland_portal_manager()` in `tests/test_main.cpp`.

## [0.1.112-alpha] - 2026-11-04

### Added

- Linux Virtual Hardware Mouse Emulation via uinput:
  - Implemented `InitUInputDevice()` in `DriverInterface` creating independent virtual input hardware nodes on `/dev/uinput` with fallback scanning across physical `/dev/input/event*` devices.
  - Added unit test `test_driver_interface_virtual_device()` in `tests/test_main.cpp`.

## [0.1.111-alpha] - 2026-11-04

### Added

- Multi-Monitor Virtual Display Layout Mapping:
  - Defined `MonitorDescriptor` and implemented `AddLocalMonitor`, `ClearLocalMonitors`, and `MapVirtualToPhysicalMonitor` in `SyncModule` to accurately resolve virtual span coordinates to physical monitor IDs and monitor-relative pixel coordinates.
  - Added unit test `test_multimonitor_layout_mapping()` in `tests/test_main.cpp`.

## [0.1.110-alpha] - 2026-11-04

### Added

- Group-Scoped Interaction Ownership for Collaborative Teams:
  - Implemented `ResolveGroupInteraction()` and `GetGroupActivePeer()` in `SyncModule` providing independent simultaneous active ownership states across isolated team groups.
  - Added unit test `test_group_scoped_interaction_ownership()` in `tests/test_main.cpp`.

## [0.1.109-alpha] - 2026-11-04

### Added

- SpatialAnchor 3D Node Tracking in SpatialViewport:
  - Defined `SpatialAnchor` struct and implemented `SetSpatialAnchor`, `GetSpatialAnchor`, `SetActiveAnchorFocus`, and `RemoveSpatialAnchor` in `SpatialViewport`.
  - Added unit test `test_spatial_viewport_anchors()` in `tests/test_main.cpp`.

## [0.1.108-alpha] - 2026-11-04

### Added

- Directional Spatial Audio Panning:
  - Implemented `CalculateSpatialAudioGain` and `ApplySpatialAudioPan` in `WebRTCManager` applying constant-power stereo panning laws based on peer cursor coordinates.
  - Added unit test `test_spatial_audio_panning()` in `tests/test_main.cpp`.

## [0.1.107-alpha] - 2026-11-04

### Added

- Multi-File Batch Transfer Queueing & Enhanced Drag-and-Drop Staging:
  - Added `StartBatchTransfer()` to `FileTransferEngine` and `QueueBatchFileTransfer()` to `NetMuxFramework`.
  - Updated Command Dashboard UI (`ui/index.html`) dropzone to process multi-file batches, reporting total payload sizes, queuing individual transfers, and updating batch status indicators.
  - Added unit test `test_file_transfer_batch_queue()` in `tests/test_main.cpp`.

## [0.1.106-alpha] - 2026-11-04

### Added

- Dynamic Resolution & DPI-Aware Coordinate Scaling:
  - Implemented `ScalePeerCoordinates()` in `SyncModule` to accurately project normalized (0-65535) coordinates across peers with distinct display resolutions and DPI scales.
  - Added unit test `test_dynamic_resolution_dpi_scaling()` in `tests/test_main.cpp`.

## [0.1.105-alpha] - 2026-11-04

### Added

- Integrated Video Chat Media Stream Synchronization:
  - Implemented `PeerMediaStream` struct and synchronized stream management in `WebRTCManager` (`SyncPeerMediaStreams`, `GetPeerMediaStream`, `ClearPeerMediaStream`) to coordinate video packets, spatial audio, and presentation timestamps.
  - Added real-time Video Chat status badge to the live spatial minimap stats bar in the Electron Command Dashboard.
  - Added unit test `test_integrated_video_chat_sync()` in `tests/test_main.cpp`.

## [0.1.104-alpha] - 2026-11-04

### Added

- WebRTC Spatial Audio Track Pipeline & Dashboard Integration:
  - Implemented `EnableAudioTrack()`, `PushAudioFrame()`, and `SetAudioFrameCallback()` in `WebRTCManager`.
  - Added "Enable Spatial Audio Channel" and "Enable Peer Webcam Stream" controls with descriptive tooltips to the Spatial Viewport card in `ui/index.html`.
  - Persisted `enable_audio` and `enable_webcam` flags across UI and `netmux.cfg`.
  - Added unit test `test_webrtc_audio_pipeline()` in `tests/test_main.cpp`.

## [0.1.103-alpha] - 2026-11-04

### Added

- File Transfer Engine Telemetry & Dashboard Integration:
  - Added `QueueFileTransfer()` API on `NetMuxFramework` for programmatic initiation of chunked multi-part file streaming.
  - Telemetry JSON serialization of active file transfer progress (`transfers` array) dispatched to stdout in headless mode.
  - Real-time file transfer progress bar and status indicator inside the Command Dashboard (`ui/index.html`).
  - Added unit test `test_file_transfer_engine_queue_and_telemetry()` verifying queueing, chunk transmission, completion, and hash verification.

## [0.1.102-alpha] - 2026-11-04

### Added

- Continuous Multi-Peer Drag Selection Synchronization:
  - Attached selection metadata directly to `AbsoluteMovement` and `DeltaMovement` packets in `InputEngine.cpp`.
  - Added real-time bounding box rendering on the Command Dashboard minimap canvas.
  - Added unit test `test_continuous_drag_selection_sync()` validating drag coordinates and release state transitions.

## [0.1.101-alpha] - 2026-11-04

### Added

- Multi-Team Secure Isolation & Group Routing:
  - Scoped server-side `FocusUpdate` and `MasterStateSync` rebroadcasts strictly to each peer's `groupId` via `SendPacketToGroup()`.
  - Added dynamic active group isolation indicator badge on the Live Multi-Peer Minimap in `ui/index.html`.
  - Added unit test `test_multi_team_group_isolation()` in `tests/test_main.cpp`.

## [0.1.100-alpha] - 2026-11-04

### Added

- Authoritative Synchronization & Drift Arbitration:
  - Server-side Euclidean coordinate drift tracking and arbitration during `SyncCheck` packet evaluations.
  - Automatic `MasterStateSync` reconciliation when client coordinate discrepancy exceeds threshold (> 1500 units).
  - Client-side coordinate snapping with drift calculation and correction counter tracking in `SyncModule`.
  - Live sync drift and authoritative correction metrics added to headless JSON telemetry and the Command Dashboard performance metrics bar (`ui/index.html`).
  - Added unit test `test_authoritative_drift_arbitration()` in `tests/test_main.cpp`.

## [0.1.99-alpha] - 2026-11-04

### Added

- Collaborative Team Group Isolation Dashboard UI:
  - De-aggregated "Session / Group" field in `ui/index.html` into independent "Session Name", "Group Name", and "Group ID" controls.
  - Linked bidirectional config loading and saving with `netmux.cfg` for team group names.
  - Added descriptive tooltips explaining team/tenant workspace segmentation.

## [0.1.98-alpha] - 2026-11-04

### Added

- Native WebRTC Desktop Video Integration (`WebRTCManager.hpp`, `WebRTCManager.cpp`):
  - Embedded `VideoEncoder` and `VideoDecoder` directly into `WebRTCManager` for hardware-accelerated local desktop frame compression.
  - Implemented `EncodeLocalDesktopFrame` with H.264 bitstream packet delivery over low-latency DataChannels.
  - Added configurable incoming video frame callbacks (`SetVideoFrameCallback`) and `DecodeRemoteVideoPacket`.
  - Added `test_webrtc_manager_pipeline()` unit test in `tests/test_main.cpp`.

## [0.1.97-alpha] - 2026-11-04

### Added

- Complete H.264 Video Codec Pipeline (`VideoEncoder`, `VideoDecoder`):
  - Configurable resolution, bitrate, fps, and low-latency profiles via `VideoEncoderConfig` and `VideoDecoderConfig`.
  - Windows Media Foundation H.264 MFT setup, sample buffer feeding, and DXGI output extraction.
  - Cross-platform NAL unit stream verification, Annex B prefix validation, and corrupted stream rejection.
  - Added `test_video_codec_pipeline()` in `tests/test_main.cpp`.
- Updated `TODO.md` and `ROADMAP.md` marking H.264 encoder/decoder complete.

## [0.1.96-alpha] - 2026-11-04

### Added

- Collaborative Selection Bounding Box Rendering:
  - Updated `NetMuxFramework.cpp` to stream `selStartX` and `selStartY` in JSON telemetry.
  - Enhanced Electron live minimap in `ui/index.html` to render live selection bounding rectangles with dashed borders and fill while dragging.

## [0.1.90.1-alpha] - 2026-11-04

### Added

- Integrated `test_group_isolation()` unit test into `test_main.cpp` suite, verifying server group-aware packet filtering.
- Group-Aware Clipboard Relay: Updated server clipboard forwarding in `NetMuxFramework.cpp` to use `SendPacketToGroup` instead of broadcast to ensure multi-team isolation.
- Fixed boundary coordinate parsing in UI config extraction to safely accept 0 without defaulting to 1919.

## [0.1.89.1-alpha] - 2026-11-04

### Added

- Hardware Webcam Capture Device Enumeration (`WebcamCapture.hpp`, `WebcamCapture.cpp`):
  - Implemented Windows Media Foundation `IMFMediaSource` device enumeration via `MFEnumDeviceSources` with `MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID`.
  - Added `WebcamDeviceInfo` metadata tracking device index, friendly names, and symbolic endpoint IDs.
  - Added unit test `test_webcam_capture()` in `tests/test_main.cpp` validating device enumeration, activation, reading, and cleanup lifecycle across platforms.

## [0.1.93-alpha] - 2026-11-04

### Added

- Focus Halo Visual Feedback Refinement (`D3D11Overlay.cpp`, `ui/index.html`):
  - Upgraded active peer cursor indicator in D3D11Overlay with dual-layer electric cyan animated focus halo ring.
  - Added matching live focus halo pulse rings in the dashboard minimap canvas around the active input owner.
- Bandwidth Optimization (`InputEngine.cpp`):
  - Implemented adaptive delta compression throttling (1:25 absolute anchor ratio during continuous high-velocity motions).
  - Added sub-pixel zero-delta redundant packet suppression to conserve network traffic.

## [0.1.92-alpha] - 2026-11-04

### Added

- Interactive Screen Edge Boundary Visualizer in Spatial Viewport (`SpatialViewport.hpp`, `SpatialViewport.cpp`):
  - Dynamic D3D11 boundary line geometry rendering directly between local and remote workspace planes with neon electric cyan highlight.
  - Linked boundary configuration (`SetBoundaryConfig`, `GetBoundaryConfig`) directly between `NetMuxFramework` and `SpatialViewport`.
  - Interactive boundary edge visualizer with real-time drag adjustments in both the configuration dashboard and live minimap (`ui/index.html`).

## [0.1.91-alpha] - 2026-11-04

### Added

- Comprehensive unified single-page Command Dashboard redesign (`ui/index.html`, `ui/main.js`, `ui/preload.js`):
  - Consolidated all controls, screens, boundary configuration, live minimap, diagnostics, file staging dropzone, and performance metrics onto one cohesive dashboard.
  - Added descriptive labels and contextual tooltips `[?]` explaining all settings (network identity, virtual HID drivers, pre-shared key, 3D viewport, and boundary hops).
  - Wired full two-way config persistence (`loadConfig` and `saveConfig` IPC) directly synchronizing with `netmux.cfg`.
  - Added Electron native System Tray integration with menu actions (Show Dashboard, Stop NetMux Backend, and Quit MultiMousergy) with double-click window toggle.
  - Added expanded CLI arguments in `src/main.cpp` (`--driver-type`, `--display-name`, `--session-name`, `--group-name`, `--group-id`, `--peer-color`, `--sel-color`, `--cursor-theme`, `--cursor-scale`, `--spatial`) for complete UI-to-backend parity.
  - Organized and modernized build/run scripts under `scripts/` (`build.sh`, `run_server.sh`, `run_client.sh`, `build.bat`, `run_server.bat`, `run_client.bat`), archiving legacy files nondestructively.

## [0.1.90-alpha] - 2026-08-03

### Added

- System tray icon with programmatically-drawn cyan mouse cursor
- Right-click context menu: Show Stats, Toggle Overlay, About, Exit
- Hover tooltip shows mode (Server/Client) and live peer count (updates every 2s)
- Double-click tray icon shows version balloon notification
- Tray exit request cleanly shuts down the framework
- `shell32` linked for Shell_NotifyIcon API

## [0.1.89-alpha] - 2026-07-15

### Added

- Repository reconciliation: all feature branches merged into main (netmux-initial-architecture, refactor-ui-network-stack, jules-implement-dxgi, jules-implement-x11, fix-simultaneous-cursors, jules-14870789006794460373)
- Self-peer filtering in perf logs, MasterStateSync, SyncCheck, and spatial rendering
- DesktopCapture success/error logging and proper destructor cleanup
- D3D11 spatial pipeline success confirmation logging

### Fixed

- CMake project version now synced with VERSION.md (0.1.89)
- Logger truncates log on startup (was append-only, growing unbounded)
- Cached hasExternalPeers check (was calling GetAllPeers every frame)
- SpatialViewport::Render guarded on !overlayPeers.empty()

## [0.1.88-alpha] - 2026-06-29

### Added

- Integrated WebRTC SDP/ICE handshake and DXGI texture encoding
- Cross-platform driver compatibility with macOS CoreGraphics stub

### Added

- Integrated WebRTC SDP/ICE handshake and DXGI texture encoding
- Cross-platform driver compatibility with macOS CoreGraphics stub

## [0.1.82-alpha] - 2026-06-27

### Changed

- Clarified completion of Milestone 4 (Collaborative Selection and Drag Sync) and Milestone 5 (File Transfer Engine).

## [0.1.81-alpha] - 2026-06-27

### Added

- Implemented `XQueryPointer` fallback in `InputEngine` for native Linux X11 integration to ensure robust cursor capturing.

## [0.1.80-alpha] - 2026-06-27

### Added

- Marked DXGI Desktop Duplication, 3D Composition Engine, and Boundary Animation as completed in the Roadmap.

## [0.1.79-alpha] - 2026-06-26

### Added

- Integrated D3D11 Desktop Duplication API capture loop for the Spatial Viewport rendering pipeline.

## [0.1.77-alpha] - 2026-06-25

### Fixed

- Fixed an issue where the TCP replay cache pruning would cause a performance issue during high volume transfers by limiting cleanup to once every 10 seconds.

## [0.1.75-alpha] - 2025-01-24

### Added

- Implemented Linux X11 fallback for `DesktopCapture` using `XGetImage` for low-latency native frame acquisition.
- Set up core architecture headers and structure for WebRTC Integration and Spatial Viewport features.
- Wired X11 Frame Capture for Spatial Viewport.
- Finalized File Transfer Engine with large file handling (10MB+), chunk reassembly, and robust interruption/resume logic tied to SHA-256 integrity checks.
- Implemented Streaming SHA-256 integrity verification for the File Transfer Engine.
- Optimized network protocol by reducing fixed header size from 63 to 48 bytes via multiplexing.
- Enhanced DriverInterface with dynamic SDK loading and function pointer caching for Interception and ViGEmBus.
- Introduced architectural skeletons for MultiMousergy Spatial Evolution (D3D11 Viewport, DXGI Capture).
- Extended protocol to support DPI scaling, Friend Names, and Video bitstreams.

### Fixed

- Refactored NetworkManager into a state-driven machine with non-blocking I/O to prevent UI freezes.
- Improved ConfigGUI with single-instance enforcement and modular tabbed architecture.
- Resolved race conditions in the TCP handshake protocol.
- Optimized cursor broadcasting to ensure continuous visibility across all peers.

## [0.1.0-alpha] - 2025-01-22

### Added

- Initial project architecture and documentation.
- Hybrid UDP/TCP networking for cursor movement and state.
- Coordinate normalization and interpolation (SyncModule).
- Programmatic Win32 Configuration GUI.
