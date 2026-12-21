# Python e2e/perf wire-format fix spec (APPLIED 2026-12-14 — ctest 3/3 green; kept as record)

Source of truth (verified 2026-12-14 by direct read-back, no shell):
- `include/CommonTypes.hpp:17-48` — `NetMuxPacketType` enum order (0-based):
  Movement=0, AbsoluteMovement=1, Click=2, Sync=3, Discovery=4,
  Heartbeat=5, ClipboardSync=6, Handshake=7, FocusUpdate=8,
  SessionUpdate=9, MasterStateSync=10, Ping=11, InputEvent=12,
  ResolutionUpdate=13, WebRTCSignaling=14, AuthChallenge=15,
  AuthResponse=16, SyncCheck=17, SelectionUpdate=18,
  WhiteboardStroke=19, Disconnect=20, Wheel=21, FileHeader=22,
  FileData=23, KeyboardEvent=24, DeltaMovement=25, WebRTCOffer=26,
  WebRTCAnswer=27, ICECandidate=28, VideoFrame=29.
- `include/PacketSerializer.hpp:19` — `HEADER_SIZE = 48`
  (8+4+4+8+4+4+4+4+4+4).
- `src/PacketSerializer.cpp:28-101` — header field order (little-endian):
  senderId Q@0, groupId I@8, sequenceNumber I@12, localTimestamp d@16,
  type i@24, x i@28, y i@32, d1 i@36, d2 i@40, d3 i@44.
  Then, unless header-only: payloadSize i + payload bytes (cap 4096).
- `src/PacketSerializer.cpp:103-143` — `ValidatePacket` requires >= 48
  bytes, type field at byte offset 24 within [Movement..VideoFrame];
  header-only types accept exactly 48 bytes (no payloadSize).
- Header-only set (`CommonTypes.hpp:71-79` + `PacketSerializer.cpp:121-127`):
  Movement, AbsoluteMovement, DeltaMovement, Sync, Ping, Heartbeat,
  SyncCheck.
- d1/d2/d3 mapping (`PacketSerializer.cpp:47-84`):
  Click/KeyboardEvent/InputEvent = (button, down?1:0, 0);
  Wheel = (wheelDelta, isHorizontalWheel?1:0, 0);
  SelectionUpdate = (isSelecting?1:0, selectionStartX, selectionStartY);
  ClipboardSync/FileData/VideoFrame/ICECandidate/WhiteboardStroke/
  DeltaMovement = (chunkIndex, totalChunks, 0);
  Handshake/ResolutionUpdate = (dpiScale float bits, 0, 0);
  else (0,0,0).

Drift as found before the fix (record; observed 2026-12-14 by direct read, fixed same cycle — tree now canonical, do not re-apply):
- `tests/e2e_sync_test.py:22` uses `Q I 4x d i i i i b 1024s i`
  (no sequenceNumber, 1024-byte payload, raw button/down fields).
- `tests/e2e_sync_test.py:48-54,62-64` sends type 13 for SyncCheck
  (13 is actually ResolutionUpdate; SyncCheck is 17).
- `tests/e2e_sync_test.py:86-91` selection layout
  `Q I 4x d i i i i b b 2x i i 1024s i` sends type 14
  (14 is actually WebRTCSignaling; SelectionUpdate is 18).
- `tests/perf_test.py:25` uses `Q I 4x d i i i i ? 3x 1024s i 4x`
  (same layout drift; types 7 Handshake and 1 AbsoluteMovement
  are still the correct values).

Fix as applied 2026-12-14 (record — do not re-apply):
1. Canonical header struct: `"< Q I I d i i i i i i"`
   (senderId, groupId, sequenceNumber, localTimestamp, type, x, y,
   d1, d2, d3); assert `struct.calcsize == 48`.
2. Header-only sends (Movement/AbsoluteMovement/DeltaMovement/Sync/
   Ping/Heartbeat/SyncCheck): exactly 48 bytes, no payloadSize.
   Others: append `"< i"` payloadSize + payload bytes (cap 4096).
3. Type values: SyncCheck=17, SelectionUpdate=18, Handshake=7,
   AbsoluteMovement=1.
4. Self-check upgrade: assert header size 48, type field at byte
   offset 24, and round-trip one packet per mapping class
   (Click, Wheel, Selection, chunked, Handshake dpiScale, header-only
   Movement). Keep default live-send behavior unchanged.
5. Then run both `--self-check` scripts + `ctest`, and record output.

Validation record: applied 2026-12-14; the cycle38 report entry records an escalated-shell run of both `--self-check` scripts (exit 0), `ctest` 3/3 green, and `NetMuxTests.exe` ending "All tests passed!". Follow-up 2026-12-15 (cycle41, verified by read-back + escalated-shell rebuild/re-run per report): Wheel self-check vector now canonical (`pack_full` + empty payload, 52 bytes) since Wheel is non-header-only; `src/PacketSerializer.cpp:198` `Deserialize` chunked case gains `DeltaMovement`, mirroring the `Serialize` mapping (`:64-72`) so its d1/d2 round-trip instead of resetting to 0 (live traffic unaffected — `InputEngine` sends 0/0). Re-validated same cycle: both `--self-check` OK, `ctest` 3/3 green, `NetMuxTests.exe` "All tests passed!", `NetMux.exe --help` version string correct. This spec file changes no runtime behavior.
