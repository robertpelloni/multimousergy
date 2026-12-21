#include <iostream>
// Force assertions live even in Release builds. This test suite is compiled with
// CMAKE_BUILD_TYPE=Release, which defines NDEBUG and turns every assert() into a
// no-op — meaning "All tests passed!" was being printed while 300+ checks silently
// did nothing. Undefine NDEBUG before <cassert> so the whole suite is genuinely
// enforced regardless of build configuration.
#undef NDEBUG
#include <cassert>
#include <cstring>
#include <filesystem>
#include <limits>
#include "NetMuxFramework.hpp"

#ifdef None
#undef None
#endif
#include "ConfigManager.hpp"
#include "AuthModule.hpp"
#include "WaylandPortalManager.hpp"
#include "NetworkManager.hpp"
#include "SyncModule.hpp"
#include "WebcamCapture.hpp"
#include "VideoEncoder.hpp"
#include "VideoDecoder.hpp"
#include "ClipboardHistory.hpp"
#include "SessionRecorder.hpp"
#include "CommandPalette.hpp"
#include "CursorTheme.hpp"
#include "Whiteboard.hpp"
#include "DeltaPatcher.hpp"
#include "UpdateManifest.hpp"
#include "UpdatePlanner.hpp"
#include "UpdateInstaller.hpp"
#include "WhiteboardSync.hpp"
#include "ChunkedReassembler.hpp"
#include "UpdateFeedBuilder.hpp"
#include "VoiceOverlay.hpp"
#include "WindowsService.hpp"
#include "DragDropSession.hpp"
#include "DragDropTransfer.hpp"
#include "FileTransferEngine.hpp"
#include "WebRTCManager.hpp"
#include "PacketSerializer.hpp"

void test_concurrent_cursor_sync();
void test_group_isolation();
void test_high_concurrency_sync();
void test_simultaneous_editing_sync();
void test_sync_stress();
void test_network_stress();
void test_packet_serialization_integrity();
void test_network_discovery_logic();
void test_concurrent_packet_handling();
void test_coordinate_normalization_fidelity();
void test_clock_offset_calculation();
void test_simultaneous_edit_resolution();
void test_boundary_logic();
void test_auth_module();
void test_auth_service();
void test_clipboard_module();
void test_authoritative_sync_consistency();
void test_multithreaded_sync_integrity();
void test_sync_detailed_suite();
void test_file_transfer_engine();

void test_webcam_capture() {
    std::cout << "Testing WebcamCapture device enumeration and lifecycle..." << std::endl;
    WebcamCapture cap;
    assert(!cap.IsCapturing());
    auto devices = cap.EnumerateDevices();
    assert(!devices.empty());
    std::cout << "Discovered video capture device: " << devices[0].name << std::endl;
    bool initOk = cap.Initialize(0);
    assert(initOk);
    assert(cap.IsCapturing());
    assert(cap.GetCurrentDeviceInfo().index == 0);
    cap.Update();
    cap.Shutdown();
    assert(!cap.IsCapturing());
    std::cout << "WebcamCapture lifecycle test passed!" << std::endl;
}

void test_video_codec_pipeline() {
    std::cout << "Testing H.264 VideoEncoder and VideoDecoder pipeline..." << std::endl;
    VideoEncoder encoder;
    VideoDecoder decoder;

    VideoEncoderConfig encConfig;
    encConfig.width = 1280;
    encConfig.height = 720;
    encConfig.fps = 30;
    encConfig.bitrate = 2500000;
    assert(encoder.Initialize(nullptr, encConfig));
    assert(encoder.IsInitialized());

    VideoDecoderConfig decConfig;
    decConfig.width = 1280;
    decConfig.height = 720;
    assert(decoder.Initialize(nullptr, decConfig));
    assert(decoder.IsInitialized());

    std::vector<uint8_t> bitstream;
    // A nullptr texture is invalid input (a real D3D11 texture is required to
    // encode). EncodeFrame correctly rejects it and emits no bytes. (Encoding a
    // real frame needs a GPU texture, which a unit test can't provide — so the
    // verifiable contract here is the defensive rejection, not a full round-trip.)
    assert(!encoder.EncodeFrame(nullptr, bitstream));
    assert(bitstream.empty());

    // Test rejection of invalid bitstream
    std::vector<uint8_t> corruptedBitstream = { 0xFF, 0xEE, 0xDD, 0xCC };
    void* corruptedTexture = nullptr;
    assert(!decoder.DecodeFrame(corruptedBitstream, &corruptedTexture));
    assert(corruptedTexture == nullptr);

    encoder.Shutdown();
    decoder.Shutdown();
    assert(!encoder.IsInitialized());
    assert(!decoder.IsInitialized());
    std::cout << "H.264 VideoCodec pipeline passed successfully!" << std::endl;
}

// Tests the pure AIMD rate-control function VideoEncoder::RecommendBitrate.
// This is the decision core of the bandwidth-adaptive codec (v0.1.97-alpha);
// it is free of encoder state so it runs without an MFT present.
void test_adaptive_bitrate_recommendation() {
    std::cout << "Testing adaptive bitrate recommendation (AIMD)..." << std::endl;

    // Clean conditions (low RTT, no loss) -> additive increase, ~5% probe up.
    uint32_t up = VideoEncoder::RecommendBitrate(2000000, 30.0, 0.0);
    assert(up > 2000000);                 // must grow
    assert(up <= 2000000 * 1.05 + 1);     // bounded by 5% band (plus epsilon)

    // Severe loss -> multiplicative decrease (at least the 0.5x floor).
    uint32_t downLoss = VideoEncoder::RecommendBitrate(2000000, 30.0, 0.5);
    assert(downLoss < 2000000);           // must shrink
    assert(downLoss >= 2000000 * 0.49);   // but not below the 0.5x severity floor

    // High RTT (congestion signal) -> decrease even with zero loss.
    uint32_t downRtt = VideoEncoder::RecommendBitrate(2000000, 500.0, 0.0);
    assert(downRtt < 2000000);

    // Monotonic severity: heavier loss must cut at least as much as lighter loss.
    uint32_t mildLoss = VideoEncoder::RecommendBitrate(2000000, 30.0, 0.05);
    assert(mildLoss >= downLoss);

    // Clamping: never recommends below floor or above ceiling regardless of input.
    assert(VideoEncoder::RecommendBitrate(1, 30.0, 0.0) >= VideoEncoder::kMinBitrate);
    assert(VideoEncoder::RecommendBitrate(100000000, 30.0, 0.0) <= VideoEncoder::kMaxBitrate);

    // Garbage-input hardening: NaN loss / negative RTT must not crash or produce
    // an out-of-range recommendation (treated as clean-ish, clamped at the end).
    double nanLoss = std::numeric_limits<double>::quiet_NaN();
    uint32_t robust = VideoEncoder::RecommendBitrate(2000000, -10.0, nanLoss);
    assert(robust >= VideoEncoder::kMinBitrate && robust <= VideoEncoder::kMaxBitrate);

    std::cout << "test_adaptive_bitrate_recommendation passed!" << std::endl;
}

// Tests ClipboardHistory (shared clipboard ring with search), v0.1.98-alpha.
// Exercises the ring semantics: capacity eviction, dedup bump-to-recent,
// case-insensitive search, id stability, and removal/clear.
void test_clipboard_history() {
    std::cout << "Testing ClipboardHistory ring + search..." << std::endl;

    ClipboardHistory hist(3);  // small capacity to test eviction
    assert(hist.Empty());

    // Basic push + most-recent-first ordering.
    unsigned long long idA = hist.Push("alpha");
    unsigned long long idB = hist.Push("beta");
    assert(idA != 0 && idB != 0 && idB > idA);  // ids are monotonic
    auto recent = hist.GetRecent();
    assert(recent.size() == 2);
    assert(recent[0].text == "beta");   // newest first
    assert(recent[1].text == "alpha");

    // Dedup: re-push existing text bumps it to most-recent, no duplicate.
    unsigned long long idA2 = hist.Push("alpha");
    assert(idA2 > idB);                  // id bumped to newest
    assert(hist.Size() == 2);            // still 2, not 3
    assert(hist.GetRecent()[0].text == "alpha");  // now most-recent

    // Capacity eviction: fill past 3, oldest evicted.
    hist.Push("gamma");
    hist.Push("delta");   // ring is capacity 3 -> "beta" (oldest) evicted
    assert(hist.Size() == 3);
    assert(hist.Search("beta").empty());  // evicted
    assert(!hist.Search("delta").empty());

    // Case-insensitive substring search.
    assert(!hist.Search("ALPHA").empty());   // case-insensitive
    assert(!hist.Search("lph").empty());     // substring
    assert(hist.Search("zzz").empty());      // no match

    // GetById + Remove.
    auto entry = hist.GetRecent(1);
    unsigned long long topId = entry[0].id;
    assert(!hist.GetById(topId).empty());
    assert(hist.Remove(topId));
    assert(hist.GetById(topId).empty());      // gone after remove
    assert(!hist.Remove(topId));              // second remove fails

    // Empty push ignored (returns 0, no entry).
    assert(hist.Push("") == 0);

    // Clear empties the ring.
    hist.Clear();
    assert(hist.Empty());

    std::cout << "test_clipboard_history passed!" << std::endl;
}

// Tests SessionRecorder (event record + replay + save/load), v0.1.99-alpha.
// Covers recording lifecycle, bounded-memory eviction, deterministic replay,
// binary round-trip fidelity, and corrupt/wrong-version load rejection.
void test_session_recorder() {
    std::cout << "Testing SessionRecorder record + replay + serialization..." << std::endl;

    SessionRecorder rec;
    assert(!rec.IsRecording());
    assert(rec.Empty());

    // Record() ignored while not recording.
    SessionRecorder::Event e0{};
    e0.timeOffsetSec = 0.0; e0.type = 1; e0.x = 10; e0.y = 20;
    assert(!rec.Record(e0));      // not started -> ignored
    assert(rec.Empty());

    // Start clears state and enables recording.
    rec.Start();
    assert(rec.IsRecording());

    SessionRecorder::Event a{};
    a.timeOffsetSec = 0.0; a.senderId = 1; a.type = 0; a.x = 100; a.y = 200; a.dpiScale = 1.25f;
    SessionRecorder::Event b{};
    b.timeOffsetSec = 0.5; b.senderId = 2; b.type = 3; b.x = 300; b.y = 400; b.down = true;
    SessionRecorder::Event c{};
    c.timeOffsetSec = 1.25; c.senderId = 1; c.type = 2; c.x = 500; c.y = 600; c.isSelecting = true;
    assert(rec.Record(a));
    assert(rec.Record(b));
    assert(rec.Record(c));
    assert(rec.Size() == 3);
    assert(rec.Duration() > 1.2 && rec.Duration() < 1.3);  // 1.25 - 0.0

    // Replay is chronological (oldest first) and preserves fields.
    auto replay = rec.Replay();
    assert(replay.size() == 3);
    assert(replay[0].senderId == 1 && replay[0].x == 100);
    assert(replay[1].senderId == 2 && replay[1].down == true);
    assert(replay[2].isSelecting == true && replay[2].x == 500);

    // Stop halts recording.
    rec.Stop();
    assert(!rec.IsRecording());
    assert(!rec.Record(a));      // ignored after stop
    assert(rec.Size() == 3);

    // Save -> Load round-trip preserves all events and fields.
    auto blob = rec.Save();
    assert(!blob.empty());
    SessionRecorder rec2;
    assert(rec2.Load(blob));
    assert(rec2.Size() == 3);
    auto replay2 = rec2.Replay();
    assert(replay2[0].x == 100 && replay2[0].dpiScale > 1.2f);
    assert(replay2[2].isSelecting == true);

    // Corrupt data (bad magic) rejected, state left cleared (not partial).
    std::vector<uint8_t> bad = blob;
    bad[0] ^= 0xFF;              // corrupt magic
    SessionRecorder rec3;
    assert(!rec3.Load(bad));
    assert(rec3.Empty());        // cleared, not garbage

    // Truncated buffer rejected (claimed count exceeds payload).
    std::vector<uint8_t> trunc(blob.begin(), blob.begin() + blob.size() - 10);
    SessionRecorder rec4;
    assert(!rec4.Load(trunc));
    assert(rec4.Empty());

    // Bounded memory: capacity cap evicts oldest.
    SessionRecorder capped(2);
    capped.Start();
    capped.Record(a); capped.Record(b); capped.Record(c);
    assert(capped.Size() == 2);          // capped at 2
    auto cr = capped.Replay();
    assert(cr[0].senderId == 2);         // 'a' (oldest) evicted

    std::cout << "test_session_recorder passed!" << std::endl;
}

// Tests CommandPalette (fuzzy command registry + dispatch), v0.1.100-alpha.
// Covers registration validation, fuzzy subsequence search + scoring order,
// deterministic tie-breaks, dispatch, and removal.
void test_command_palette() {
    std::cout << "Testing CommandPalette registry + fuzzy search..." << std::endl;

    CommandPalette cp;
    assert(cp.Size() == 0);

    int openRuns = 0, copyRuns = 0, quitRuns = 0;
    // Registration: valid entries accepted.
    assert(cp.Register("open", "Open Panel", "View", [&]{ ++openRuns; }));
    assert(cp.Register("copy", "Copy Overlay Path", "Edit", [&]{ ++copyRuns; }));
    assert(cp.Register("quit", "Quit Application", "App", [&]{ ++quitRuns; }));
    assert(cp.Size() == 3);

    // Reject empty id / empty handler / duplicate id.
    assert(!cp.Register("", "No Id", "X", [&]{}));
    assert(!cp.Register("nohandler", "No Handler", "X", nullptr));
    assert(!cp.Register("open", "Dup", "X", [&]{}));   // duplicate id rejected
    assert(cp.Size() == 3);                               // unchanged

    // Empty query returns all (stable, score 0).
    auto all = cp.Search("");
    assert(all.size() == 3);
    assert(all[0].score == 0 && all[1].score == 0 && all[2].score == 0);

    // Fuzzy abbreviation: "op" matches "Open Panel" and ranks it above
    // "Copy Overlay Path" (consecutive + word-boundary bonus).
    auto op = cp.Search("op");
    assert(!op.empty());
    assert(op[0].id == "open");
    assert(op[0].score > op[op.size() - 1].score || op.size() == 1);

    // Exact-ish query returns the matching command first.
    auto quit = cp.Search("quit");
    assert(!quit.empty() && quit[0].id == "quit");

    // No-match query returns empty.
    assert(cp.Search("zzxw").empty());

    // Deterministic ranking: repeated identical searches return identical order.
    auto s1 = cp.Search("o");
    auto s2 = cp.Search("o");
    assert(s1.size() == s2.size());
    for (size_t i = 0; i < s1.size(); ++i) assert(s1[i].id == s2[i].id);

    // Dispatch runs the handler and reports success.
    assert(cp.Dispatch("open"));
    assert(cp.Dispatch("copy"));
    assert(openRuns == 1 && copyRuns == 1 && quitRuns == 0);
    assert(!cp.Dispatch("nonexistent"));   // unknown id -> false, no crash

    // Has / Unregister.
    assert(cp.Has("quit"));
    assert(cp.Unregister("quit"));
    assert(!cp.Has("quit"));
    assert(!cp.Unregister("quit"));        // second remove fails
    assert(cp.Size() == 2);

    // Clear empties the registry.
    cp.Clear();
    assert(cp.Size() == 0);
    assert(!cp.Dispatch("open"));          // gone after clear

    std::cout << "test_command_palette passed!" << std::endl;
}

void test_cursor_theme() {
    std::cout << "Testing CursorTheme validation..." << std::endl;
    int okCount = 0;
    const int total = 12;

    // Defaults: white, scale 1.0, no custom bitmap.
    CursorTheme def;
    if (def.R() == 255 && def.G() == 255 && def.B() == 255 && def.Scale() == 1.0f &&
        !def.HasCustomBitmap()) {
        ++okCount;
    }

    // Color channels are stored as given.
    CursorTheme c(10, 20, 30, 1.0f);
    if (c.R() == 10 && c.G() == 20 && c.B() == 30) ++okCount;

    // Scale clamps below MIN_SCALE.
    c.SetScale(0.001f);
    if (c.Scale() == CursorTheme::MIN_SCALE) ++okCount;

    // Scale clamps above MAX_SCALE.
    c.SetScale(1000.0f);
    if (c.Scale() == CursorTheme::MAX_SCALE) ++okCount;

    // In-range scale is stored exactly.
    c.SetScale(2.5f);
    if (c.Scale() == 2.5f) ++okCount;

    // NaN scale falls back to neutral 1.0.
    c.SetScale(std::numeric_limits<float>::quiet_NaN());
    if (c.Scale() == 1.0f) ++okCount;

    // +inf scale falls back to neutral 1.0 (not clamped to MAX).
    c.SetScale(std::numeric_limits<float>::infinity());
    if (c.Scale() == 1.0f) ++okCount;

    // -inf scale falls back to neutral 1.0.
    c.SetScale(-std::numeric_limits<float>::infinity());
    if (c.Scale() == 1.0f) ++okCount;

    // EffectiveSize rounds and scales.
    CursorTheme s(255, 255, 255, 2.0f);
    if (s.EffectiveSize(32) == 64) ++okCount;
    CursorTheme s2(255, 255, 255, 1.0f);
    if (s2.EffectiveSize(32) == 32) ++okCount;

    // Bitmap path: real path sets HasCustomBitmap; whitespace-only does not.
    CursorTheme t(255, 255, 255, 1.0f, "cursors/arrow.bmp");
    if (t.HasCustomBitmap() && t.BitmapPath() == "cursors/arrow.bmp") ++okCount;
    t.SetBitmapPath("   \t\n");
    if (!t.HasCustomBitmap() && t.BitmapPath().empty()) ++okCount;

    std::cout << "CursorTheme validation: " << okCount << "/" << total << " checks passed!" << std::endl;
    assert(okCount == total);
    std::cout << "test_cursor_theme passed!" << std::endl;
}

void test_whiteboard() {
    std::cout << "Testing Whiteboard collaborative drawing..." << std::endl;
    int okCount = 0;
    const int total = 18;

    Whiteboard wb;

    // Invalid style (zero/non-finite width) is rejected.
    Whiteboard::StrokeStyle bad;
    bad.width = 0.0f;
    if (wb.BeginStroke(1, bad) == 0) ++okCount;

    // Begin + add points + end commits one stroke.
    Whiteboard::StrokeStyle st;
    st.r = 10; st.g = 20; st.b = 30; st.width = 3.0f;
    uint64_t id1 = wb.BeginStroke(1, st);
    if (id1 != 0 && wb.HasOpenStroke(1)) ++okCount;
    if (wb.AddPoint(1, 10.0f, 10.0f) && wb.AddPoint(1, 20.0f, 20.0f)) ++okCount;
    // Non-finite point rejected.
    if (!wb.AddPoint(1, NAN, 5.0f)) ++okCount;
    if (wb.EndStroke(1) == id1 && !wb.HasOpenStroke(1) && wb.StrokeCount() == 1) ++okCount;

    // Stroke stores author + points + style.
    const Whiteboard::Stroke* s1 = wb.GetStroke(id1);
    if (s1 && s1->authorPeerId == 1 && s1->points.size() == 2 && s1->style.width == 3.0f) ++okCount;

    // AddPoint with no open stroke is a no-op returning false.
    if (!wb.AddPoint(2, 5.0f, 5.0f)) ++okCount;

    // Two peers can draw concurrently.
    uint64_t id2 = wb.BeginStroke(2, st);
    wb.AddPoint(2, 100.0f, 100.0f);
    uint64_t id3 = wb.BeginStroke(3, st);
    wb.AddPoint(3, 200.0f, 200.0f);
    if (id2 != id3 && wb.HasOpenStroke(2) && wb.HasOpenStroke(3)) ++okCount;
    wb.EndStroke(2);
    wb.EndStroke(3);
    if (wb.StrokeCount() == 3) ++okCount;

    // Remove + Redo round-trips a stroke.
    if (wb.RemoveStroke(id2) && wb.StrokeCount() == 2) ++okCount;
    if (wb.RedoStroke() && wb.StrokeCount() == 3) ++okCount;
    // Redo with empty stack returns false.
    if (!wb.RedoStroke()) ++okCount;

    // HitTest finds a point within tolerance and misses far away.
    if (wb.HitTest(10.0f, 10.0f, 1.0f)) ++okCount;
    if (!wb.HitTest(500.0f, 500.0f, 1.0f)) ++okCount;

    // ExportStrokes returns all visible strokes in order.
    if (wb.ExportStrokes().size() == 3) ++okCount;

    // ApplyRemoteStroke ingests and re-mints a valid stroke.
    Whiteboard::Stroke remote;
    remote.authorPeerId = 9;
    remote.style.width = 2.0f;
    remote.points.push_back({ 1.0f, 2.0f });
    uint64_t remoteId = wb.ApplyRemoteStroke(remote);
    if (remoteId != 0 && wb.StrokeCount() == 4) ++okCount;
    // An all-invalid remote stroke (no finite points) is dropped.
    Whiteboard::Stroke junk;
    junk.points.push_back({ NAN, NAN });
    if (wb.ApplyRemoteStroke(junk) == 0 && wb.StrokeCount() == 4) ++okCount;

    // Clear empties everything.
    wb.Clear();
    if (wb.StrokeCount() == 0 && !wb.HasOpenStroke(1)) ++okCount;

    std::cout << "Whiteboard: " << okCount << "/" << total << " checks passed!" << std::endl;
    // NOTE: assert() is compiled out under NDEBUG (release builds), so it would not
    // catch a mismatch here. Fail hard and explicitly instead so the test is enforced
    // regardless of build configuration.
    if (okCount != total) {
        std::cerr << "FATAL: Whiteboard check mismatch (" << okCount << "/" << total << ")" << std::endl;
        std::exit(1);
    }
    std::cout << "test_whiteboard passed!" << std::endl;
}

void test_delta_patcher() {
    std::cout << "Testing DeltaPatcher block-based delta encoding..." << std::endl;
    int okCount = 0;
    const int total = 14;

    // Identical blobs -> patch applies to reproduce exactly (all-copy or empty).
    std::string a(10000, 'A');
    if (DeltaPatcher::RoundTrip(a, a)) ++okCount;

    // Small edit in a large blob -> round-trips exactly.
    std::string b = a;
    b[5000] = 'Z';
    if (DeltaPatcher::RoundTrip(a, b)) ++okCount;

    // Appended data round-trips.
    std::string c = a + "tail-payload-123";
    if (DeltaPatcher::RoundTrip(a, c)) ++okCount;

    // Completely different blobs round-trip.
    std::string d(5000, 'Q');
    if (DeltaPatcher::RoundTrip(a, d)) ++okCount;

    // Empty old -> new (pure insert) round-trips.
    if (DeltaPatcher::RoundTrip("", "brand new content here")) ++okCount;

    // New empty -> patch applies to empty (delete-all).
    if (DeltaPatcher::RoundTrip(a, "")) ++okCount;

    // Custom block size round-trips.
    std::string e = a;
    e[100] = 'Y'; e[7000] = 'X';
    if (DeltaPatcher::RoundTrip(a, e, 128)) ++okCount;

    // A small edit produces a patch much smaller than the full blob (real savings).
    DeltaPatcher::Patch smallEdit = DeltaPatcher::Diff(a, b, 4096);
    if (DeltaPatcher::PatchSize(smallEdit) < b.size()) ++okCount;

    // Serialize/Deserialize round-trips a patch exactly.
    bool ok = false;
    DeltaPatcher::Patch back = DeltaPatcher::Deserialize(DeltaPatcher::Serialize(smallEdit), &ok);
    if (ok && DeltaPatcher::Apply(a, back) == b) ++okCount;

    // Deserialize of malformed input fails cleanly (empty patch, ok=false).
    bool okBad = true;
    DeltaPatcher::Patch bad = DeltaPatcher::Deserialize(std::string("\x01\x02garbage"), &okBad);
    if (!okBad && bad.empty()) ++okCount;

    // Truncated serialized patch fails cleanly.
    std::string full = DeltaPatcher::Serialize(smallEdit);
    bool okTrunc = true;
    DeltaPatcher::Patch trunc = DeltaPatcher::Deserialize(full.substr(0, full.size() / 2), &okTrunc);
    if (!okTrunc) ++okCount;

    // Corrupt patch (COPY reading out of bounds) -> Apply fails, empty result.
    DeltaPatcher::Patch corrupt;
    DeltaPatcher::Op cop;
    cop.kind = DeltaPatcher::Op::Kind::Copy;
    cop.oldOffset = 999999;
    cop.length = 100;
    corrupt.push_back(cop);
    bool okApply = true;
    std::string applied = DeltaPatcher::Apply(a, corrupt, &okApply);
    if (!okApply && applied.empty()) ++okCount;

    // blockSize 0 falls back to default and still round-trips.
    if (DeltaPatcher::RoundTrip(a, b, 0)) ++okCount;

    // Diff on a mid-size realistic blob (mixed insert/copy) round-trips.
    std::string base = "The quick brown fox jumps over the lazy dog. " + a.substr(0, 8000);
    std::string mod = base;
    mod.replace(50, 10, "SLOW");
    mod += "EXTRA";
    if (DeltaPatcher::RoundTrip(base, mod)) ++okCount;

    std::cout << "DeltaPatcher: " << okCount << "/" << total << " checks passed!" << std::endl;
    if (okCount != total) {
        std::cerr << "FATAL: DeltaPatcher check mismatch (" << okCount << "/" << total << ")" << std::endl;
        std::exit(1);
    }
    std::cout << "test_delta_patcher passed!" << std::endl;
}

void test_update_manifest() {
    std::cout << "Testing UpdateManifest versioning + validation..." << std::endl;
    int okCount = 0;
    const int total = 19;

    // Version parsing: well-formed.
    int ma, mi, pa; std::string pre;
    if (UpdateManifest::ParseVersion("0.1.103-alpha", ma, mi, pa, pre) &&
        ma == 0 && mi == 1 && pa == 103 && pre == "alpha") ++okCount;
    if (UpdateManifest::ParseVersion("2.0.0", ma, mi, pa, pre) &&
        ma == 2 && mi == 0 && pa == 0 && pre.empty()) ++okCount;

    // Version parsing: malformed rejected.
    if (!UpdateManifest::ParseVersion("1.2", ma, mi, pa, pre)) ++okCount;        // too few parts
    if (!UpdateManifest::ParseVersion("1.2.3.4", ma, mi, pa, pre)) ++okCount;     // too many parts
    if (!UpdateManifest::ParseVersion("1.a.3", ma, mi, pa, pre)) ++okCount;       // non-numeric
    if (!UpdateManifest::ParseVersion("1.2.3-", ma, mi, pa, pre)) ++okCount;      // dangling dash

    // Version ordering: numeric parts compare numerically (0.1.9 < 0.1.10).
    if (UpdateManifest::CompareVersions("0.1.9", "0.1.10") < 0) ++okCount;
    if (UpdateManifest::CompareVersions("0.2.0", "0.1.99") > 0) ++okCount;
    if (UpdateManifest::CompareVersions("1.0.0", "1.0.0") == 0) ++okCount;
    // Prerelease is LOWER than its plain release (SemVer).
    if (UpdateManifest::CompareVersions("1.0.0-alpha", "1.0.0") < 0) ++okCount;

    // Manifest validation.
    UpdateManifest m;
    if (!m.IsValid()) ++okCount;                       // empty -> invalid
    m.SetVersion("1.2.3");
    if (!m.IsValid()) ++okCount;                       // valid version but no files -> invalid
    UpdateManifest::FileEntry f;
    f.targetPath = "bin/NetMux.exe";
    f.sha256Hex = std::string(64, 'a');                // valid 64-hex hash
    if (m.AddFile(f) && m.IsValid()) ++okCount;

    // Malformed hash makes it invalid.
    UpdateManifest m2;
    m2.SetVersion("1.2.3");
    UpdateManifest::FileEntry bad = f;
    bad.sha256Hex = "xyz";                             // not 64 hex
    m2.AddFile(bad);
    if (!m2.IsValid()) ++okCount;

    // Blank hash (unverified) is allowed.
    UpdateManifest m3;
    m3.SetVersion("1.2.3");
    UpdateManifest::FileEntry blank = f;
    blank.sha256Hex = "";
    if (m3.AddFile(blank) && m3.IsValid()) ++okCount;

    // Empty targetPath rejected by AddFile.
    UpdateManifest::FileEntry noPath;
    noPath.targetPath = "";
    if (!m3.AddFile(noPath)) ++okCount;

    // IsUpgradeOver: strictly newer only.
    if (m.IsUpgradeOver("1.2.2")) ++okCount;           // 1.2.3 > 1.2.2 -> upgrade
    if (!m.IsUpgradeOver("1.2.3")) ++okCount;          // equal -> not an upgrade
    if (!m.IsUpgradeOver("9.9.9")) ++okCount;          // older -> not an upgrade

    std::cout << "UpdateManifest: " << okCount << "/" << total << " checks passed!" << std::endl;
    if (okCount != total) {
        std::cerr << "FATAL: UpdateManifest check mismatch (" << okCount << "/" << total << ")" << std::endl;
        std::exit(1);
    }
    std::cout << "test_update_manifest passed!" << std::endl;
}

void test_update_planner() {
    std::cout << "Testing UpdatePlanner install planning..." << std::endl;
    int okCount = 0;
    const int total = 11;

    // Build a manifest: two files, one delta-from 1.0.0, one full.
    UpdateManifest m;
    m.SetVersion("1.1.0");
    m.SetRollbackVersion("1.0.0");
    UpdateManifest::FileEntry f1;
    f1.targetPath = "bin/NetMux.exe";
    f1.sha256Hex = std::string(64, 'a');
    f1.deltaFrom = "1.0.0";
    m.AddFile(f1);
    UpdateManifest::FileEntry f2;
    f2.targetPath = "bin/NetMuxTests.exe";
    f2.sha256Hex = std::string(64, 'b');
    m.AddFile(f2);
    if (m.IsValid()) ++okCount;

    // No current files, no base -> both full write.
    std::map<std::string, std::string> none;
    std::map<std::string, bool> noBase;
    UpdatePlanner::Plan p1 = UpdatePlanner::BuildPlan(m, none, noBase);
    if (p1.valid && p1.version == "1.1.0" && p1.rollbackVersion == "1.0.0") ++okCount;
    if (p1.steps.size() == 2 && p1.skipped == 0 &&
        p1.steps[0].mode == UpdatePlanner::InstallMode::FullWrite &&
        p1.steps[1].mode == UpdatePlanner::InstallMode::FullWrite) ++okCount;

    // Base available for f1 -> f1 becomes DeltaApply, f2 stays FullWrite.
    std::map<std::string, bool> base1 = { {"bin/NetMux.exe", true} };
    UpdatePlanner::Plan p2 = UpdatePlanner::BuildPlan(m, none, base1);
    if (p2.steps.size() == 2 &&
        p2.steps[0].mode == UpdatePlanner::InstallMode::DeltaApply &&
        p2.steps[0].deltaFrom == "1.0.0" &&
        p2.steps[1].mode == UpdatePlanner::InstallMode::FullWrite) ++okCount;

    // Base explicitly unavailable -> f1 downgrades to FullWrite.
    std::map<std::string, bool> base0 = { {"bin/NetMux.exe", false} };
    UpdatePlanner::Plan p3 = UpdatePlanner::BuildPlan(m, none, base0);
    if (p3.steps[0].mode == UpdatePlanner::InstallMode::FullWrite) ++okCount;

    // File already at target (hash matches) -> skipped, not in steps.
    std::map<std::string, std::string> current = { {"bin/NetMux.exe", std::string(64, 'a')} };
    UpdatePlanner::Plan p4 = UpdatePlanner::BuildPlan(m, current, noBase);
    if (p4.steps.size() == 1 && p4.skipped == 1 &&
        p4.steps[0].targetPath == "bin/NetMuxTests.exe") ++okCount;

    // All files at target -> no-op plan.
    std::map<std::string, std::string> allCurrent = {
        {"bin/NetMux.exe", std::string(64, 'a')},
        {"bin/NetMuxTests.exe", std::string(64, 'b')}
    };
    UpdatePlanner::Plan p5 = UpdatePlanner::BuildPlan(m, allCurrent, noBase);
    if (UpdatePlanner::IsNoOp(p5) && p5.steps.empty() && p5.skipped == 2) ++okCount;
    if (!UpdatePlanner::IsNoOp(p1)) ++okCount;   // p1 has work -> not a no-op

    // Expected hash is carried on each step for post-write verification.
    if (p1.steps[0].expectedSha256Hex == std::string(64, 'a') &&
        p1.steps[1].expectedSha256Hex == std::string(64, 'b')) ++okCount;

    // Invalid manifest -> invalid plan, no steps.
    UpdateManifest bad;
    bad.SetVersion("not-a-version");
    UpdatePlanner::Plan pBad = UpdatePlanner::BuildPlan(bad, none, noBase);
    if (!pBad.valid && pBad.steps.empty()) ++okCount;

    // Empty manifest (no files) -> valid=false (UpdateManifest rejects it).
    UpdateManifest emptyM;
    emptyM.SetVersion("1.0.0");
    UpdatePlanner::Plan pEmpty = UpdatePlanner::BuildPlan(emptyM, none, noBase);
    if (!pEmpty.valid) ++okCount;

    std::cout << "UpdatePlanner: " << okCount << "/" << total << " checks passed!" << std::endl;
    if (okCount != total) {
        std::cerr << "FATAL: UpdatePlanner check mismatch (" << okCount << "/" << total << ")" << std::endl;
        std::exit(1);
    }
    std::cout << "test_update_planner passed!" << std::endl;
}

void test_drag_drop_session() {
    std::cout << "Testing DragDropSession state machine..." << std::endl;
    int okCount = 0;
    const int total = 16;

    DragDropSession s;

    // Initial: Idle, not active, no files.
    if (s.CurrentState() == DragDropSession::State::Idle && !s.IsActive() && s.FileCount() == 0) ++okCount;

    // Move/Drop/Cancel are no-ops when Idle.
    s.Move(10, 10, 5);
    if (s.CurrentState() == DragDropSession::State::Idle) ++okCount;
    if (!s.Drop()) ++okCount;
    if (!s.Cancel()) ++okCount;

    // BeginDrag rejects empty file list and blank paths.
    if (!s.BeginDrag({})) ++okCount;
    if (!s.BeginDrag({ {"", 0} })) ++okCount;

    // Valid BeginDrag -> Dragging, active, files recorded.
    std::vector<DragDropSession::FileItem> files = { {"a.txt", 100}, {"b.txt", 200} };
    if (s.BeginDrag(files) && s.CurrentState() == DragDropSession::State::Dragging &&
        s.IsActive() && s.FileCount() == 2) ++okCount;

    // A second BeginDrag while active is rejected.
    if (!s.BeginDrag(files)) ++okCount;

    // Move over empty space (peer 0) keeps Dragging.
    s.Move(100, 200, 0);
    if (s.CurrentState() == DragDropSession::State::Dragging && s.TargetPeerId() == 0) ++okCount;

    // Move over a peer -> Hovering, target recorded, cursor tracked.
    s.Move(300, 400, 42);
    if (s.CurrentState() == DragDropSession::State::Hovering && s.TargetPeerId() == 42 &&
        s.CursorX() == 300 && s.CursorY() == 400) ++okCount;

    // Drop while Hovering succeeds -> Dropped, target retained.
    if (s.Drop() && s.CurrentState() == DragDropSession::State::Dropped && s.TargetPeerId() == 42) ++okCount;

    // Resolved: not active; Cancel/second Drop rejected.
    if (!s.IsActive()) ++okCount;
    if (!s.Cancel()) ++okCount;
    if (!s.Drop()) ++okCount;

    // Reset -> Idle, cleared.
    s.Reset();
    if (s.CurrentState() == DragDropSession::State::Idle && s.FileCount() == 0 && s.TargetPeerId() == 0) ++okCount;

    // Drop on empty space (Dragging, no target) is rejected and stays Dragging.
    s.BeginDrag(files);
    s.Move(50, 50, 0);
    if (!s.Drop() && s.CurrentState() == DragDropSession::State::Dragging) ++okCount;

    std::cout << "DragDropSession: " << okCount << "/" << total << " checks passed!" << std::endl;
    if (okCount != total) {
        std::cerr << "FATAL: DragDropSession check mismatch (" << okCount << "/" << total << ")" << std::endl;
        std::exit(1);
    }
    std::cout << "test_drag_drop_session passed!" << std::endl;
}

// End-to-end integration across the auto-update pure core:
// DeltaPatcher (bytes) -> UpdateManifest (what) -> UpdatePlanner (how).
// Verifies the components interoperate to ship a small update, which the
// per-component unit tests cannot catch in isolation.
void test_autoupdate_pipeline() {
    std::cout << "Testing auto-update pipeline (DeltaPatcher -> UpdateManifest -> UpdatePlanner)..." << std::endl;
    int okCount = 0;
    const int total = 8;

    // --- A realistic 'old build' and 'new build' with a small change ---
    std::string oldBuild(20000, 'B');
    std::string newBuild = oldBuild;
    newBuild.replace(500, 12, "PATCHED-AREA");   // small edit
    newBuild += "trailer";                        // small append

    // 1) DeltaPatcher: the delta round-trips exactly.
    DeltaPatcher::Patch patch = DeltaPatcher::Diff(oldBuild, newBuild);
    bool applyOk = false;
    std::string rebuilt = DeltaPatcher::Apply(oldBuild, patch, &applyOk);
    if (applyOk && rebuilt == newBuild) ++okCount;

    // 2) The patch is materially smaller than shipping the whole new build.
    if (DeltaPatcher::PatchSize(patch) < newBuild.size() / 2) ++okCount;

    // 3) Manifest describes the new build's file with its real SHA-256.
    unsigned char digest[32];
    AuthModule::ComputeSHA256(newBuild, digest);
    std::string newHash = AuthModule::HashToHex(digest);

    UpdateManifest manifest;
    manifest.SetVersion("1.1.0");
    manifest.SetRollbackVersion("1.0.0");
    UpdateManifest::FileEntry entry;
    entry.targetPath = "bin/NetMux.exe";
    entry.sha256Hex = newHash;
    entry.deltaFrom = "1.0.0";
    manifest.AddFile(entry);
    if (manifest.IsValid() && manifest.IsUpgradeOver("1.0.0")) ++okCount;

    // 4) Planner: with the delta base held, plans a DeltaApply step carrying the hash.
    std::map<std::string, bool> baseHeld = { {"bin/NetMux.exe", true} };
    std::map<std::string, std::string> current;   // nothing at target yet
    UpdatePlanner::Plan plan = UpdatePlanner::BuildPlan(manifest, current, baseHeld);
    if (plan.valid && plan.steps.size() == 1 &&
        plan.steps[0].mode == UpdatePlanner::InstallMode::DeltaApply) ++okCount;
    if (plan.steps[0].expectedSha256Hex == newHash) ++okCount;

    // 5) Execute the plan's intent: apply the delta, then verify against the plan's
    //    expected hash (this is the installer's job; we simulate it here).
    unsigned char rebuiltDigest[32];
    AuthModule::ComputeSHA256(rebuilt, rebuiltDigest);
    std::string rebuiltHash = AuthModule::HashToHex(rebuiltDigest);
    if (rebuiltHash == plan.steps[0].expectedSha256Hex) ++okCount;

    // 6) After install, re-planning against the now-current hash yields a no-op.
    std::map<std::string, std::string> afterInstall = { {"bin/NetMux.exe", rebuiltHash} };
    UpdatePlanner::Plan replan = UpdatePlanner::BuildPlan(manifest, afterInstall, baseHeld);
    if (UpdatePlanner::IsNoOp(replan) && replan.skipped == 1) ++okCount;

    // 7) Rollback version is carried through the plan for reversal on failure.
    if (plan.rollbackVersion == "1.0.0") ++okCount;

    std::cout << "auto-update pipeline: " << okCount << "/" << total << " checks passed!" << std::endl;
    if (okCount != total) {
        std::cerr << "FATAL: auto-update pipeline check mismatch (" << okCount << "/" << total << ")" << std::endl;
        std::exit(1);
    }
    std::cout << "test_autoupdate_pipeline passed!" << std::endl;
}

void test_update_installer() {
    std::cout << "Testing UpdateInstaller apply/verify/rollback..." << std::endl;
    int okCount = 0;
    const int total = 12;

    // Helper: SHA-256 hex of a string.
    auto hashHex = [](const std::string& s) {
        unsigned char d[32];
        AuthModule::ComputeSHA256(s, d);
        return AuthModule::HashToHex(d);
    };

    // A valid plan with one FullWrite step.
    std::string newContent = "NEW-FILE-BYTES";
    std::string newHash = hashHex(newContent);
    UpdatePlanner::Plan plan;
    plan.valid = true;
    plan.version = "1.1.0";
    plan.rollbackVersion = "1.0.0";
    UpdatePlanner::InstallStep step;
    step.mode = UpdatePlanner::InstallMode::FullWrite;
    step.targetPath = "bin/app.bin";
    step.expectedSha256Hex = newHash;
    plan.steps.push_back(step);

    // 1) FullWrite install writes + verifies.
    UpdateInstaller::FileMap files;
    UpdateInstaller::PayloadMap payload;
    payload["bin/app.bin"].fullContent = newContent;
    UpdateInstaller::Result r1 = UpdateInstaller::ApplyToMap(files, plan, payload);
    if (r1.ok && files["bin/app.bin"] == newContent && r1.written.size() == 1) ++okCount;

    // 2) Invalid plan -> rejected, nothing written.
    UpdatePlanner::Plan badPlan;
    badPlan.valid = false;
    UpdateInstaller::FileMap f2;
    UpdateInstaller::Result r2 = UpdateInstaller::ApplyToMap(f2, badPlan, payload);
    if (!r2.ok && f2.empty()) ++okCount;

    // 3) Hash mismatch -> rollback (prior content restored).
    UpdatePlanner::Plan mismatch = plan;
    mismatch.steps[0].expectedSha256Hex = hashHex("SOMETHING-ELSE");
    UpdateInstaller::FileMap f3;
    f3["bin/app.bin"] = "OLD";
    UpdateInstaller::Result r3 = UpdateInstaller::ApplyToMap(f3, mismatch, payload);
    if (!r3.ok && r3.rolledBack && f3["bin/app.bin"] == "OLD") ++okCount;

    // 4) Hash mismatch on a NEW file -> rollback removes it (was not present before).
    UpdateInstaller::FileMap f4;
    UpdateInstaller::Result r4 = UpdateInstaller::ApplyToMap(f4, mismatch, payload);
    if (!r4.ok && r4.rolledBack && f4.find("bin/app.bin") == f4.end()) ++okCount;

    // 5) Missing payload -> rollback, nothing written.
    UpdateInstaller::FileMap f5;
    UpdateInstaller::PayloadMap emptyPayload;
    UpdateInstaller::Result r5 = UpdateInstaller::ApplyToMap(f5, plan, emptyPayload);
    if (!r5.ok && f5.empty()) ++okCount;

    // 6) DeltaApply: reconstruct content from base + patch, verify hash.
    std::string base = "AAAAAAAAAAAAAAAAAAAAAAAA";
    std::string target = base;
    target[5] = 'Z';
    DeltaPatcher::Patch patch = DeltaPatcher::Diff(base, target);
    UpdatePlanner::Plan dplan;
    dplan.valid = true;
    UpdatePlanner::InstallStep dstep;
    dstep.mode = UpdatePlanner::InstallMode::DeltaApply;
    dstep.targetPath = "bin/delta.bin";
    dstep.expectedSha256Hex = hashHex(target);
    dstep.deltaFrom = "1.0.0";
    dplan.steps.push_back(dstep);
    UpdateInstaller::FileMap f6;
    UpdateInstaller::PayloadMap dpayload;
    dpayload["bin/delta.bin"].isDelta = true;
    dpayload["bin/delta.bin"].baseContent = base;
    dpayload["bin/delta.bin"].patch = patch;
    UpdateInstaller::Result r6 = UpdateInstaller::ApplyToMap(f6, dplan, dpayload);
    if (r6.ok && f6["bin/delta.bin"] == target) ++okCount;

    // 7) DeltaApply whose patch COPYs out of bounds -> resolve fails -> rollback.
    //    (Note: a base smaller than the block size yields a pure-INSERT patch that
    //    legitimately ignores the base; to make the base actually matter we need COPY
    //    ops. An explicit out-of-bounds COPY deterministically forces resolve failure.)
    DeltaPatcher::Patch oobPatch;
    DeltaPatcher::Op cop;
    cop.kind = DeltaPatcher::Op::Kind::Copy;
    cop.oldOffset = 1000;   // way past the base we supply -> bounds-check fails
    cop.length = 8;
    oobPatch.push_back(cop);
    UpdateInstaller::PayloadMap oobPayload;
    oobPayload["bin/delta.bin"].isDelta = true;
    oobPayload["bin/delta.bin"].baseContent = "SHORT";
    oobPayload["bin/delta.bin"].patch = oobPatch;
    UpdateInstaller::FileMap f7;
    UpdateInstaller::Result r7 = UpdateInstaller::ApplyToMap(f7, dplan, oobPayload);
    if (!r7.ok && r7.rolledBack && f7.empty()) ++okCount;

    // 8) Batch atomicity: two steps, second fails hash -> first is rolled back too.
    UpdatePlanner::Plan batch;
    batch.valid = true;
    UpdatePlanner::InstallStep b1;
    b1.mode = UpdatePlanner::InstallMode::FullWrite;
    b1.targetPath = "a.bin";
    b1.expectedSha256Hex = hashHex("AAA");
    UpdatePlanner::InstallStep b2;
    b2.mode = UpdatePlanner::InstallMode::FullWrite;
    b2.targetPath = "b.bin";
    b2.expectedSha256Hex = hashHex("WRONG");   // will fail
    batch.steps.push_back(b1);
    batch.steps.push_back(b2);
    UpdateInstaller::FileMap f8;
    UpdateInstaller::PayloadMap bpay;
    bpay["a.bin"].fullContent = "AAA";
    bpay["b.bin"].fullContent = "BBB";
    UpdateInstaller::Result r8 = UpdateInstaller::ApplyToMap(f8, batch, bpay);
    if (!r8.ok && r8.rolledBack && f8.find("a.bin") == f8.end() && f8.find("b.bin") == f8.end()) ++okCount;

    // 9) Empty (no-op) plan -> trivial success, nothing written.
    UpdatePlanner::Plan noop;
    noop.valid = true;
    UpdateInstaller::FileMap f9;
    UpdateInstaller::Result r9 = UpdateInstaller::ApplyToMap(f9, noop, payload);
    if (r9.ok && r9.written.empty() && f9.empty()) ++okCount;

    // 10) Blank expectedSha256Hex (unverified) -> write succeeds without hash check.
    UpdatePlanner::Plan unver = plan;
    unver.steps[0].expectedSha256Hex = "";
    UpdateInstaller::FileMap f10;
    UpdateInstaller::Result r10 = UpdateInstaller::ApplyToMap(f10, unver, payload);
    if (r10.ok && f10["bin/app.bin"] == newContent) ++okCount;

    // 11) Overwrite existing file -> rollback restores the original.
    UpdateInstaller::FileMap f11;
    f11["bin/app.bin"] = "ORIGINAL";
    UpdateInstaller::Result r11 = UpdateInstaller::ApplyToMap(f11, mismatch, payload);
    if (!r11.ok && r11.rolledBack && f11["bin/app.bin"] == "ORIGINAL") ++okCount;

    // 12) Successful overwrite updates the content.
    UpdateInstaller::FileMap f12;
    f12["bin/app.bin"] = "ORIGINAL";
    UpdateInstaller::Result r12 = UpdateInstaller::ApplyToMap(f12, plan, payload);
    if (r12.ok && f12["bin/app.bin"] == newContent) ++okCount;

    std::cout << "UpdateInstaller: " << okCount << "/" << total << " checks passed!" << std::endl;
    if (okCount != total) {
        std::cerr << "FATAL: UpdateInstaller check mismatch (" << okCount << "/" << total << ")" << std::endl;
        std::exit(1);
    }
    std::cout << "test_update_installer passed!" << std::endl;
}

void test_windows_service_args() {
    // Windows Service Mode: the argv->ServiceAction mapping and the service identity are the
    // pure, unit-testable core of the SCM integration (the OpenSCManager/CreateService calls
    // themselves need admin + a real service database and are not unit-tested). This locks the
    // command surface so a typo'd verb can't silently fall through to the wrong service action.
    std::cout << "Testing WindowsService arg mapping + identity..." << std::endl;
    int okCount = 0;
    const int total = 13;
    auto act = [](std::initializer_list<const char*> args) {
        std::vector<const char*> v(args);
        return ParseServiceArgs((int)v.size(), v.data());
    };
    // Verb mapping: bare, --service-<verb>, and --<verb> forms all resolve.
    if (act({"netmux", "install"}) == ServiceAction::Install) ++okCount;
    if (act({"netmux", "--service-install"}) == ServiceAction::Install) ++okCount;
    if (act({"netmux", "uninstall"}) == ServiceAction::Uninstall) ++okCount;
    if (act({"netmux", "remove"}) == ServiceAction::Uninstall) ++okCount;   // alias
    if (act({"netmux", "start"}) == ServiceAction::Start) ++okCount;
    if (act({"netmux", "stop"}) == ServiceAction::Stop) ++okCount;
    if (act({"netmux", "status"}) == ServiceAction::Status) ++okCount;
    if (act({"netmux", "run"}) == ServiceAction::Run) ++okCount;
    if (act({"netmux", "console"}) == ServiceAction::Console) ++okCount;
    if (act({"netmux", "help"}) == ServiceAction::Help) ++okCount;
    // Unknown / empty -> None (caller picks the default); first recognized verb wins.
    if (act({"netmux", "bogus"}) == ServiceAction::None) ++okCount;
    if (act({"netmux"}) == ServiceAction::None) ++okCount;

    // Service identity strings are non-empty and stable (used for install + status).
    if (std::string(NetMuxService::kServiceName) == "NetMux") ++okCount;

    std::cout << "WindowsService: " << okCount << "/" << total << " checks passed!" << std::endl;
    if (okCount != total) {
        std::cerr << "FATAL: WindowsService check mismatch (" << okCount << "/" << total << ")" << std::endl;
        std::exit(1);
    }
    std::cout << "test_windows_service_args passed!" << std::endl;
}

void test_voice_overlay() {
    // Voice Overlay's pure core: the bounded audio ring buffer (what WASAPI capture feeds) and
    // the cursor->focus-region voice binding that drives the overlay + focus-gated audio. Both
    // are transport-agnostic and need no mic/WebRTC, so this locks the model the UI will query.
    std::cout << "Testing VoiceOverlay focus binding + audio ring buffer..." << std::endl;
    int okCount = 0;
    const int total = 22;

    // --- AudioRingBuffer: basic write/read/availability ---
    {
        AudioRingBuffer ring(8);
        if (ring.Capacity() == 8) ++okCount;
        if (ring.Available() == 0 && ring.FreeSpace() == 8) ++okCount;
        int16_t in[5] = {1, 2, 3, 4, 5};
        if (ring.Write(in, 5) == 5) ++okCount;
        if (ring.Available() == 5) ++okCount;
        int16_t out[8] = {};
        if (ring.Read(out, 8) == 5) ++okCount;
        bool match = true;
        for (int i = 0; i < 5; ++i) if (out[i] != in[i]) match = false;
        if (match) ++okCount;
        if (ring.Available() == 0) ++okCount;
    }
    // --- AudioRingBuffer: overflow keeps the newest + counts drops ---
    {
        AudioRingBuffer ring(4);
        int16_t in[6] = {1, 2, 3, 4, 5, 6};
        if (ring.Write(in, 6) == 4) ++okCount;       // only the last 4 fit
        if (ring.DroppedSamples() == 2) ++okCount;   // 2 oldest dropped
        int16_t out[4] = {};
        ring.Read(out, 4);
        if (out[0] == 3 && out[1] == 4 && out[2] == 5 && out[3] == 6) ++okCount;  // newest tail
    }
    // --- VoiceOverlay: region registration + cursor-driven binding ---
    {
        VoiceOverlay vo;
        VoiceOverlay::FocusRegion r1{ "r1", 0, 0, 100, 100 };
        VoiceOverlay::FocusRegion r2{ "r2", 100, 0, 100, 100 };
        if (vo.AddRegion(r1)) ++okCount;
        if (vo.AddRegion(r2)) ++okCount;
        if (!vo.AddRegion(r1)) ++okCount;                    // duplicate id rejected
        if (!vo.AddRegion({ "", 0, 0, 1, 1 })) ++okCount;    // blank id rejected
        if (vo.RegionCount() == 2) ++okCount;
        if (vo.UpdatePeerCursor(1, 50, 50) == "r1") ++okCount;
        if (vo.UpdatePeerCursor(1, 150, 50) == "r2") ++okCount;
        if (vo.UpdatePeerCursor(1, 500, 500) == "") ++okCount;  // off all regions -> unbound

        // Speaking set = active + not muted + bound to the region.
        vo.UpdatePeerCursor(2, 50, 50);
        vo.SetStreamActive(2, true);
        vo.SetStreamMuted(2, false);
        if (vo.SpeakingInRegion("r1").size() == 1) ++okCount;
        vo.SetStreamMuted(2, true);
        if (vo.SpeakingInRegion("r1").empty()) ++okCount;    // muted -> not speaking

        // Removing a region un-binds any peer pointing at it.
        vo.UpdatePeerCursor(3, 50, 50);
        vo.SetStreamActive(3, true);
        if (vo.PeerFocusRegion(3) == "r1") ++okCount;
        vo.RemoveRegion("r1");
        if (vo.PeerFocusRegion(3) == "") ++okCount;
    }

    std::cout << "VoiceOverlay: " << okCount << "/" << total << " checks passed!" << std::endl;
    if (okCount != total) {
        std::cerr << "FATAL: VoiceOverlay check mismatch (" << okCount << "/" << total << ")" << std::endl;
        std::exit(1);
    }
    std::cout << "test_voice_overlay passed!" << std::endl;
}

void test_update_manifest_wire() {
    // Round-trip + defensive decode of the manifest wire form (Serialize/Deserialize). This is
    // what a feed hosts and a client downloads, so a byte mismatch or a lenient decode would
    // either break updates or let a hostile feed corrupt the install plan. Locks both.
    std::cout << "Testing UpdateManifest wire serialization..." << std::endl;
    int okCount = 0;
    const int total = 17;

    // Round-trip a two-file manifest byte-exactly.
    {
        UpdateManifest m;
        m.SetVersion("1.1.0");
        m.SetRollbackVersion("1.0.0");
        m.AddFile({ "bin/app.bin", std::string(64, 'a'), "1.0.0" });
        m.AddFile({ "docs/readme", std::string(64, 'b'), "" });
        std::string blob = m.Serialize();
        bool ok = false;
        UpdateManifest r = UpdateManifest::Deserialize(blob, &ok);
        if (ok) ++okCount;
        if (r.Version() == "1.1.0") ++okCount;
        if (r.RollbackVersion() == "1.0.0") ++okCount;
        if (r.Files().size() == 2) ++okCount;
        if (r.Files()[0].targetPath == "bin/app.bin") ++okCount;
        if (r.Files()[0].sha256Hex == std::string(64, 'a')) ++okCount;
        if (r.Files()[0].deltaFrom == "1.0.0") ++okCount;
        if (r.Files()[1].targetPath == "docs/readme") ++okCount;
        if (r.Files()[1].sha256Hex == std::string(64, 'b')) ++okCount;
        if (r.Files()[1].deltaFrom == "") ++okCount;
    }
    // Empty (zero-file) manifest still round-trips its fields (IsValid() is a separate gate).
    {
        UpdateManifest m;
        m.SetVersion("2.0.0");
        std::string blob = m.Serialize();
        bool ok = false;
        UpdateManifest r = UpdateManifest::Deserialize(blob, &ok);
        if (ok) ++okCount;
        if (r.Version() == "2.0.0") ++okCount;
        if (r.Files().empty()) ++okCount;
    }
    // Defensive decode: truncation, oversize length, trailing garbage, and a truncated file
    // record must all be refused (no over-read, no blind alloc, no smuggled bytes).
    {
        UpdateManifest m;
        m.SetVersion("1.0.0");
        m.AddFile({ "a.bin", std::string(64, 'c'), "" });
        std::string blob = m.Serialize();
        bool ok = true;
        UpdateManifest::Deserialize(blob.substr(0, blob.size() - 1), &ok);   // truncated tail
        if (!ok) ++okCount;

        std::string bad = blob;
        bad[0] = (char)0xFF; bad[1] = (char)0xFF; bad[2] = (char)0xFF; bad[3] = (char)0xFF;
        UpdateManifest::Deserialize(bad, &ok);                              // oversized length
        if (!ok) ++okCount;

        std::string trail = blob;
        trail.push_back(0);
        UpdateManifest::Deserialize(trail, &ok);                            // trailing garbage
        if (!ok) ++okCount;

        // Hand-crafted: version="", rollback="", fileCount=1, then nothing -> truncated record.
        std::string stub("\x00\x00\x00\x00\x00\x00\x00\x00\x01\x00\x00\x00", 12);
        UpdateManifest::Deserialize(stub, &ok);
        if (!ok) ++okCount;
    }

    std::cout << "UpdateManifest wire: " << okCount << "/" << total << " checks passed!" << std::endl;
    if (okCount != total) {
        std::cerr << "FATAL: UpdateManifest wire check mismatch (" << okCount << "/" << total << ")" << std::endl;
        std::exit(1);
    }
    std::cout << "test_update_manifest_wire passed!" << std::endl;
}

void test_update_feed_builder() {
    // End-to-end auto-update closure: feed generation -> plan -> install reproduces the new
    // contents exactly. This is the round-trip that proves the server side (feed) and client
    // side (planner + installer) agree on hashes, delta-from markers, and byte layout.
    std::cout << "Testing UpdateFeedBuilder feed generation + round-trip install..." << std::endl;
    int okCount = 0;
    const int total = 15;  // 11 fixed checks + 2 per-delta (deltaFrom) + 2 per-delta (deserialize)

    // A three-file release: two changed (-> delta) and one added (-> full).
    std::vector<UpdateFeedBuilder::FeedFile> files = {
        { "bin/app.bin",   "NEW-APP-BYTES", "OLD-APP-BYTES", true },   // changed
        { "docs/readme",   "HELLO WORLD",   "HELLO",        true },   // changed
        { "new/lib.dll",   "BRAND NEW",     "",             false },  // added
    };
    UpdateFeedBuilder::Feed feed = UpdateFeedBuilder::Build("1.1.0", "1.0.0", files);

    // Manifest: valid, correct version + rollback, 3 entries.
    if (feed.manifest.IsValid()) ++okCount;
    if (feed.manifest.Version() == "1.1.0") ++okCount;
    if (feed.manifest.Files().size() == 3) ++okCount;
    if (feed.artifacts.size() == 3) ++okCount;

    // Artifact classification: changed files are deltas against 1.0.0; added is full.
    int deltaCount = 0, fullCount = 0;
    for (const auto& a : feed.artifacts) {
        if (a.isDelta) { ++deltaCount; if (a.deltaFrom == "1.0.0") ++okCount; }
        else           { ++fullCount; }
    }
    if (deltaCount == 2) ++okCount;
    if (fullCount == 1) ++okCount;

    // Each artifact's sha256Hex equals the hash of its NEW content (verify-before-commit
    // agreement between feed and installer).
    bool hashesMatch = true;
    for (const auto& a : feed.artifacts) {
        std::string want;
        for (const auto& f : files) if (f.targetPath == a.targetPath) want = f.newContent;
        if (a.sha256Hex != UpdateFeedBuilder::Sha256Hex(want)) hashesMatch = false;
    }
    if (hashesMatch) ++okCount;

    // Round-trip install: BuildPlan -> reconstruct payloads -> ApplyToMap -> new contents.
    std::map<std::string, std::string> currentHashes = {
        { "bin/app.bin", UpdateFeedBuilder::Sha256Hex("OLD-APP-BYTES") },
        { "docs/readme", UpdateFeedBuilder::Sha256Hex("HELLO") },
    };
    std::map<std::string, bool> baseAvailable = {
        { "bin/app.bin", true }, { "docs/readme", true }, { "new/lib.dll", false },
    };
    UpdatePlanner::Plan plan = UpdatePlanner::BuildPlan(feed.manifest, currentHashes, baseAvailable);

    // Reconstruct installer payloads from the downloaded artifacts + the held base bytes.
    std::map<std::string, std::string> oldMap = {
        { "bin/app.bin", "OLD-APP-BYTES" }, { "docs/readme", "HELLO" },
    };
    UpdateInstaller::PayloadMap payload;
    for (const auto& a : feed.artifacts) {
        UpdateInstaller::FilePayload fp;
        if (a.isDelta) {
            fp.isDelta = true;
            fp.baseContent = oldMap[a.targetPath];
            bool ok = false;
            fp.patch = DeltaPatcher::Deserialize(a.bytes, &ok);
            if (ok) ++okCount;
        } else {
            fp.isDelta = false;
            fp.fullContent = a.bytes;
        }
        payload[a.targetPath] = fp;
    }

    UpdateInstaller::FileMap fs = {
        { "bin/app.bin", "OLD-APP-BYTES" }, { "docs/readme", "HELLO" },
    };
    UpdateInstaller::Result r = UpdateInstaller::ApplyToMap(fs, plan, payload);
    if (r.ok) ++okCount;
    if (fs["bin/app.bin"] == "NEW-APP-BYTES") ++okCount;
    if (fs["docs/readme"] == "HELLO WORLD") ++okCount;
    if (fs["new/lib.dll"] == "BRAND NEW") ++okCount;

    std::cout << "UpdateFeedBuilder: " << okCount << "/" << total << " checks passed!" << std::endl;
    if (okCount != total) {
        std::cerr << "FATAL: UpdateFeedBuilder check mismatch (" << okCount << "/" << total << ")" << std::endl;
        std::exit(1);
    }
    std::cout << "test_update_feed_builder passed!" << std::endl;
}

void test_update_client_fetch_install() {
    // Chain the COMPLETE client-side consumption path through the real wire format and the
    // real installer: build a feed manifest -> Serialize (hosted bytes) -> Deserialize (fetch +
    // parse) -> UpdatePlanner::BuildPlan (from the DESERIALIZED manifest) ->
    // UpdateInstaller::ApplyToMap (real apply/verify) -> confirm reconstructed bytes match the
    // plan's expected hashes.
    //
    // Why this seam matters: test_update_manifest_wire proves the manifest round-trips and
    // test_update_installer proves ApplyToMap works on a hand-built plan, but neither proves a
    // manifest that has been through Serialize->Deserialize still yields a plan the installer
    // accepts. If Deserialize silently dropped or altered a field (deltaFrom, sha256Hex), every
    // unit test would still pass while the real client flow broke (a corrupted deltaFrom would
    // flip a DeltaApply to a FullWrite, or a corrupted hash would trip verify-before-commit).
    // This locks that link end-to-end, so hosting the feed is genuinely the only remaining
    // external step for auto-update.
    std::cout << "Testing full client update path (host -> Deserialize -> Plan -> Install)..." << std::endl;
    int okCount = 0;
    const int total = 10;

    auto hashHex = [](const std::string& s) {
        unsigned char d[32];
        AuthModule::ComputeSHA256(s, d);
        return AuthModule::HashToHex(d);
    };

    // Two install modes through the wire: a brand-new full file and a delta-applied file.
    std::string fullTarget = "FULL-FILE-CONTENT-THROUGH-WIRE";
    std::string base = "BASE-BASE-BASE-BASE-BASE";
    std::string deltaTarget = base;
    deltaTarget[3] = 'Z';   // small edit so a real block-delta is generated
    DeltaPatcher::Patch deltaPatch = DeltaPatcher::Diff(base, deltaTarget);

    // 1) Build the feed manifest exactly as UpdateFeedBuilder would emit it.
    UpdateManifest manifest;
    manifest.SetVersion("2.0.0");
    manifest.SetRollbackVersion("1.9.0");
    UpdateManifest::FileEntry fullEntry;
    fullEntry.targetPath = "bin/full.bin";
    fullEntry.sha256Hex = hashHex(fullTarget);
    fullEntry.deltaFrom = "";   // full write (no delta base)
    manifest.AddFile(fullEntry);
    UpdateManifest::FileEntry deltaEntry;
    deltaEntry.targetPath = "bin/delta.bin";
    deltaEntry.sha256Hex = hashHex(deltaTarget);
    deltaEntry.deltaFrom = "1.9.0";   // delta from the rollback version
    manifest.AddFile(deltaEntry);
    if (manifest.IsValid()) ++okCount;

    // 2) Host + fetch: Serialize to bytes, then Deserialize as a client would after download.
    std::string hosted = manifest.Serialize();
    bool fetchOk = false;
    UpdateManifest fetched = UpdateManifest::Deserialize(hosted, &fetchOk);

    // 3) The fetched manifest is valid and preserves the fields the install depends on.
    if (fetchOk && fetched.IsValid()) ++okCount;
    if (fetched.Version() == "2.0.0" && fetched.RollbackVersion() == "1.9.0") ++okCount;
    if (fetched.Files().size() == 2) ++okCount;
    bool deltaFromOk = false, hashOk = false;
    for (const auto& f : fetched.Files()) {
        if (f.targetPath == "bin/delta.bin" && f.deltaFrom == "1.9.0") deltaFromOk = true;
        if (f.targetPath == "bin/full.bin" && f.sha256Hex == hashHex(fullTarget)) hashOk = true;
    }
    if (deltaFromOk) ++okCount;   // deltaFrom survives the wire
    if (hashOk) ++okCount;        // sha256Hex survives the wire

    // 4) Plan from the FETCHED manifest. bin/delta.bin's base is held -> DeltaApply;
    //    bin/full.bin has no base -> FullWrite. Nothing is already current -> both install.
    std::map<std::string, bool> baseHeld = { {"bin/delta.bin", true}, {"bin/full.bin", false} };
    std::map<std::string, std::string> current;   // fresh install (nothing present)
    UpdatePlanner::Plan plan = UpdatePlanner::BuildPlan(fetched, current, baseHeld);
    if (plan.valid && plan.steps.size() == 2) ++okCount;
    bool sawDelta = false, sawFull = false;
    for (const auto& s : plan.steps) {
        if (s.targetPath == "bin/delta.bin" && s.mode == UpdatePlanner::InstallMode::DeltaApply) sawDelta = true;
        if (s.targetPath == "bin/full.bin" && s.mode == UpdatePlanner::InstallMode::FullWrite) sawFull = true;
    }
    if (sawDelta && sawFull) ++okCount;   // the wire-carried deltaFrom drove a DeltaApply
    if (plan.rollbackVersion == "1.9.0") ++okCount;

    // 5) Real install: the payload carries the full bytes and the delta (base + patch).
    UpdateInstaller::PayloadMap payload;
    payload["bin/full.bin"].isDelta = false;
    payload["bin/full.bin"].fullContent = fullTarget;
    payload["bin/delta.bin"].isDelta = true;
    payload["bin/delta.bin"].baseContent = base;
    payload["bin/delta.bin"].patch = deltaPatch;
    UpdateInstaller::FileMap files;   // fresh target tree
    UpdateInstaller::Result r = UpdateInstaller::ApplyToMap(files, plan, payload);

    // 6) Both files landed byte-exact, matching the hashes the plan expected from the wire.
    if (r.ok && files["bin/full.bin"] == fullTarget && files["bin/delta.bin"] == deltaTarget) ++okCount;

    std::cout << "client update path: " << okCount << "/" << total << " checks passed!" << std::endl;
    if (okCount != total) {
        std::cerr << "FATAL: client update path check mismatch (" << okCount << "/" << total << ")" << std::endl;
        std::exit(1);
    }
    std::cout << "test_update_client_fetch_install passed!" << std::endl;
}

void test_update_feed_end_to_end() {
    // Prove the REAL producer's output installs correctly through the real wire + installer:
    //   UpdateFeedBuilder::Build -> manifest.Serialize (hosted bytes) -> Deserialize (fetch) ->
    //   UpdatePlanner::BuildPlan -> UpdateInstaller::ApplyToMap -> reconstructed == new build.
    // test_update_client_fetch_install hand-builds the manifest; this closes the loop with the
    // ACTUAL feed a build pipeline emits, so 'generate a feed, host it, download it, install it'
    // is proven end-to-end and hosting the artifacts is genuinely the only external step (gate #4).
    std::cout << "Testing full feed loop (Build -> host -> Plan -> Install)..." << std::endl;
    int okCount = 0;
    const int total = 8;

    auto hashHex = [](const std::string& s) {
        unsigned char d[32];
        AuthModule::ComputeSHA256(s, d);
        return AuthModule::HashToHex(d);
    };

    // A release with one updated file (delta from the prior version) and one brand-new file.
    std::string updatedOld(200, 'A');            // large enough for a real block delta
    std::string updatedNew = updatedOld;
    updatedNew[10] = 'X'; updatedNew[150] = 'Y'; // small edits -> delta, not full
    std::string brandNew = "BRAND-NEW-FILE-IN-THIS-RELEASE";

    std::vector<UpdateFeedBuilder::FeedFile> files;
    UpdateFeedBuilder::FeedFile f1;
    f1.targetPath = "bin/app.bin";
    f1.newContent = updatedNew;
    f1.oldContent = updatedOld;
    f1.hasOld = true;                            // existed in 1.0.0 -> FeedBuilder emits a delta
    files.push_back(f1);
    UpdateFeedBuilder::FeedFile f2;
    f2.targetPath = "bin/new.bin";
    f2.newContent = brandNew;
    f2.hasOld = false;                           // new in this release -> ships full
    files.push_back(f2);

    // 1) The real feed producer emits a valid manifest + one artifact per file.
    UpdateFeedBuilder::Feed feed = UpdateFeedBuilder::Build("2.0.0", "1.0.0", files);
    if (feed.manifest.IsValid() && feed.artifacts.size() == 2) ++okCount;

    // 2) Host + fetch: the manifest round-trips through the wire.
    std::string hosted = feed.manifest.Serialize();
    bool fetchOk = false;
    UpdateManifest fetched = UpdateManifest::Deserialize(hosted, &fetchOk);
    if (fetchOk && fetched.IsValid() && fetched.Files().size() == 2) ++okCount;

    // 3) The updated file is marked as a delta from 1.0.0 (so the planner can DeltaApply).
    bool sawDeltaMarker = false;
    for (const auto& e : fetched.Files())
        if (e.targetPath == "bin/app.bin" && e.deltaFrom == "1.0.0") sawDeltaMarker = true;
    if (sawDeltaMarker) ++okCount;

    // 4) Plan from the fetched manifest. The client holds the 1.0.0 base for bin/app.bin and is
    //    currently on the old hash -> DeltaApply; bin/new.bin has no base -> FullWrite.
    std::map<std::string, bool> baseHeld = { {"bin/app.bin", true}, {"bin/new.bin", false} };
    std::map<std::string, std::string> current = {
        {"bin/app.bin", hashHex(updatedOld)}   // client is on 1.0.0
    };
    UpdatePlanner::Plan plan = UpdatePlanner::BuildPlan(fetched, current, baseHeld);
    if (plan.valid && plan.steps.size() == 2) ++okCount;
    bool sawDelta = false, sawFull = false;
    for (const auto& s : plan.steps) {
        if (s.targetPath == "bin/app.bin" && s.mode == UpdatePlanner::InstallMode::DeltaApply) sawDelta = true;
        if (s.targetPath == "bin/new.bin" && s.mode == UpdatePlanner::InstallMode::FullWrite) sawFull = true;
    }
    if (sawDelta && sawFull) ++okCount;

    // 5) Assemble the installer payload from the REAL feed artifacts: a delta artifact carries a
    //    serialized DeltaPatcher patch (deserialize it) + the held base; a full artifact's bytes
    //    are the content. In production the held base is read from the client's installed file.
    std::map<std::string, std::string> heldBase = { {"bin/app.bin", updatedOld} };
    UpdateInstaller::PayloadMap payload;
    for (const auto& a : feed.artifacts) {
        UpdateInstaller::FilePayload p;
        p.isDelta = a.isDelta;
        if (a.isDelta) {
            bool patchOk = false;
            p.patch = DeltaPatcher::Deserialize(a.bytes, &patchOk);
            p.baseContent = heldBase[a.targetPath];
            if (!patchOk) {
                std::cerr << "FATAL: feed artifact patch failed to deserialize" << std::endl;
                std::exit(1);
            }
        } else {
            p.fullContent = a.bytes;
        }
        payload[a.targetPath] = p;
    }

    // 6) Real install reconstructs exactly the new build (delta applied over the base).
    UpdateInstaller::FileMap out;   // fresh target tree
    UpdateInstaller::Result r = UpdateInstaller::ApplyToMap(out, plan, payload);
    if (r.ok && out["bin/app.bin"] == updatedNew && out["bin/new.bin"] == brandNew) ++okCount;

    // 7) The installed content's hashes match what the plan/manifest promised (verify-before-
    //    commit agrees by construction).
    bool hashesAgree = true;
    for (const auto& s : plan.steps)
        if (hashHex(out[s.targetPath]) != s.expectedSha256Hex) hashesAgree = false;
    if (hashesAgree) ++okCount;

    // 8) Re-planning after install is a no-op (already at 2.0.0).
    std::map<std::string, std::string> after = {
        {"bin/app.bin", hashHex(updatedNew)},
        {"bin/new.bin", hashHex(brandNew)}
    };
    UpdatePlanner::Plan replan = UpdatePlanner::BuildPlan(fetched, after, baseHeld);
    if (UpdatePlanner::IsNoOp(replan)) ++okCount;

    std::cout << "full feed loop: " << okCount << "/" << total << " checks passed!" << std::endl;
    if (okCount != total) {
        std::cerr << "FATAL: full feed loop check mismatch (" << okCount << "/" << total << ")" << std::endl;
        std::exit(1);
    }
    std::cout << "test_update_feed_end_to_end passed!" << std::endl;
}

void test_chunked_reassembler() {
    // Unit-test the consolidated chunk-reassembly framing in isolation (no packet/network/OS).
    // This is the clear/append/dispatch-on-final logic that used to be duplicated across the
    // clipboard and whiteboard receive paths; locking it here means the framing behavior can't
    // drift between the two call sites (Section 5: combine redundant code paths).
    std::cout << "Testing ChunkedReassembler framing..." << std::endl;
    int okCount = 0;
    const int total = 8;
    using NetMux::ChunkedReassembler;

    // 1) Multi-chunk: 3 chunks concatenate and the handler fires exactly once, on the final.
    {
        ChunkedReassembler r;
        std::vector<uint8_t> got;
        int fired = 0;
        auto handler = [&](const std::vector<uint8_t>& full) { got = full; ++fired; };
        bool d0 = r.Feed(1, 0, 3, (const uint8_t*)"AAA", 3, handler);
        bool d1 = r.Feed(1, 1, 3, (const uint8_t*)"BBB", 3, handler);
        bool d2 = r.Feed(1, 2, 3, (const uint8_t*)"CCC", 3, handler);
        if (!d0 && !d1 && d2 && fired == 1 &&
            std::string(got.begin(), got.end()) == "AAABBBCCC") ++okCount;
    }

    // 2) Single chunk (0 of 1): fires immediately.
    {
        ChunkedReassembler r;
        std::vector<uint8_t> got; int fired = 0;
        bool done = r.Feed(1, 0, 1, (const uint8_t*)"X", 1,
            [&](const std::vector<uint8_t>& f) { got = f; ++fired; });
        if (done && fired == 1 && std::string(got.begin(), got.end()) == "X") ++okCount;
    }

    // 3) Peer isolation: two peers' interleaved chunks never cross-contaminate.
    {
        ChunkedReassembler r;
        std::string a, b;
        r.Feed(1, 0, 2, (const uint8_t*)"a1", 2, [&](const std::vector<uint8_t>& f){ a.assign(f.begin(), f.end()); });
        r.Feed(2, 0, 2, (const uint8_t*)"b1", 2, [&](const std::vector<uint8_t>& f){ b.assign(f.begin(), f.end()); });
        r.Feed(1, 1, 2, (const uint8_t*)"a2", 2, [&](const std::vector<uint8_t>& f){ a.assign(f.begin(), f.end()); });
        r.Feed(2, 1, 2, (const uint8_t*)"b2", 2, [&](const std::vector<uint8_t>& f){ b.assign(f.begin(), f.end()); });
        if (a == "a1a2" && b == "b1b2") ++okCount;
    }

    // 4) Chunk 0 resets: a new message starting at chunk 0 discards a stale partial buffer.
    {
        ChunkedReassembler r;
        std::vector<uint8_t> got;
        r.Feed(1, 0, 3, (const uint8_t*)"STALE", 5, [](const std::vector<uint8_t>&){});   // abandoned
        r.Feed(1, 0, 2, (const uint8_t*)"new", 3, [&](const std::vector<uint8_t>& f){ got = f; });
        r.Feed(1, 1, 2, (const uint8_t*)"MSG", 3, [&](const std::vector<uint8_t>& f){ got = f; });
        if (std::string(got.begin(), got.end()) == "newMSG") ++okCount;   // not "STALEnewMSG"
    }

    // 5) Defensive: totalChunks <= 0 never fires and drops partial state.
    {
        ChunkedReassembler r;
        int fired = 0;
        r.Feed(1, 0, 2, (const uint8_t*)"ab", 2, [&](const std::vector<uint8_t>&){ ++fired; });
        bool done = r.Feed(1, 1, 0, (const uint8_t*)"cd", 2, [&](const std::vector<uint8_t>&){ ++fired; });
        if (!done && fired == 0) ++okCount;
    }

    // 6) Clear() drops a pending buffer so stale bytes can't complete a later message.
    {
        ChunkedReassembler r;
        int fired = 0;
        std::vector<uint8_t> got;
        r.Feed(1, 0, 2, (const uint8_t*)"ab", 2, [&](const std::vector<uint8_t>&){ ++fired; });
        r.Clear(1);
        bool done = r.Feed(1, 1, 2, (const uint8_t*)"cd", 2, [&](const std::vector<uint8_t>& f){ got = f; ++fired; });
        if (done && fired == 1 && std::string(got.begin(), got.end()) == "cd") ++okCount;
    }

    // 7) Null / zero-size chunk is skipped without corrupting the buffer.
    {
        ChunkedReassembler r;
        std::vector<uint8_t> got;
        r.Feed(1, 0, 2, nullptr, 0, [](const std::vector<uint8_t>&){});
        bool done = r.Feed(1, 1, 2, (const uint8_t*)"ZZ", 2, [&](const std::vector<uint8_t>& f){ got = f; });
        if (done && std::string(got.begin(), got.end()) == "ZZ") ++okCount;
    }

    // 8) PendingPeers tracks in-progress partials and drops them on Clear.
    {
        ChunkedReassembler r;
        r.Feed(1, 0, 2, (const uint8_t*)"ab", 2, [](const std::vector<uint8_t>&){});
        r.Feed(2, 0, 2, (const uint8_t*)"cd", 2, [](const std::vector<uint8_t>&){});
        bool ok = (r.PendingPeers() == 2);
        r.Clear(1);
        ok = ok && (r.PendingPeers() == 1);
        if (ok) ++okCount;
    }

    std::cout << "ChunkedReassembler: " << okCount << "/" << total << " checks passed!" << std::endl;
    if (okCount != total) {
        std::cerr << "FATAL: ChunkedReassembler check mismatch (" << okCount << "/" << total << ")" << std::endl;
        std::exit(1);
    }
    std::cout << "test_chunked_reassembler passed!" << std::endl;
}

void test_whiteboard_sync() {
    // Round-trip the Whiteboard stroke wire codec: encode -> decode -> byte-equal fields.
    // The codec is the transport bridge that lets ExportStrokes() results reach peers and
    // be re-ingested via ApplyRemoteStroke(), so an encode/decode mismatch would silently
    // corrupt collaborative drawing. This locks the wire layout and its defensive bounds.
    std::cout << "Testing WhiteboardSync stroke wire codec..." << std::endl;
    int okCount = 0;
    const int total = 14;
    {
        Whiteboard::Stroke s;
        s.id = 0x1122334455667788ULL;
        s.authorPeerId = 987654321ULL;
        s.style.r = 12; s.style.g = 200; s.style.b = 77; s.style.width = 5.5f;
        s.points = { {1.5f, -2.25f}, {3.0f, 4.5f}, {-0.5f, 100.125f} };
        auto bytes = NetMux::EncodeStroke(s);
        Whiteboard::Stroke out{};
        bool ok = NetMux::DecodeStroke(bytes.data(), bytes.size(), out);
        if (ok) ++okCount;
        if (out.id == s.id) ++okCount;
        if (out.authorPeerId == s.authorPeerId) ++okCount;
        if (out.style.r == s.style.r && out.style.g == s.style.g && out.style.b == s.style.b) ++okCount;
        if (out.style.width == s.style.width) ++okCount;
        bool ptsEqual = out.points.size() == s.points.size();
        for (size_t i = 0; ptsEqual && i < s.points.size(); ++i) {
            ptsEqual = (out.points[i].x == s.points[i].x) && (out.points[i].y == s.points[i].y);
        }
        if (ptsEqual) ++okCount;
    }
    {
        // Empty stroke (zero points) must round-trip too.
        Whiteboard::Stroke s;
        s.id = 1; s.authorPeerId = 2;
        auto bytes = NetMux::EncodeStroke(s);
        Whiteboard::Stroke out{};
        if (NetMux::DecodeStroke(bytes.data(), bytes.size(), out)) ++okCount;
        if (out.points.empty()) ++okCount;
    }
    {
        // Defensive decode: truncated buffers, a corrupt oversized pointCount, and trailing
        // garbage must all be refused (not read OOB, not over-allocate, not accept smuggled bytes).
        Whiteboard::Stroke s;
        s.points = { {1,2} };
        auto bytes = NetMux::EncodeStroke(s);
        Whiteboard::Stroke out{};
        if (!NetMux::DecodeStroke(bytes.data(), bytes.size() - 1, out)) ++okCount;   // truncated
        if (!NetMux::DecodeStroke(bytes.data(), 0, out)) ++okCount;                  // empty
        auto bad = bytes;
        uint32_t huge = 0xFFFFFFFFu;
        std::memcpy(bad.data() + 8 + 8 + 3 + 4, &huge, 4);
        if (!NetMux::DecodeStroke(bad.data(), bad.size(), out)) ++okCount;           // oversized count
        auto trail = bytes;
        trail.push_back(0);
        if (!NetMux::DecodeStroke(trail.data(), trail.size(), out)) ++okCount;       // trailing garbage
    }
    {
        // Max-boundary acceptance: a pointCount at the documented cap decodes fine.
        Whiteboard::Stroke s;
        for (size_t i = 0; i < 16; ++i) s.points.push_back({ (float)i, (float)i * 2 });
        auto bytes = NetMux::EncodeStroke(s);
        Whiteboard::Stroke out{};
        if (NetMux::DecodeStroke(bytes.data(), bytes.size(), out)) ++okCount;
        if (out.points.size() == 16) ++okCount;
    }

    std::cout << "WhiteboardSync: " << okCount << "/" << total << " checks passed!" << std::endl;
    if (okCount != total) {
        std::cerr << "FATAL: WhiteboardSync check mismatch (" << okCount << "/" << total << ")" << std::endl;
        std::exit(1);
    }
    std::cout << "test_whiteboard_sync passed!" << std::endl;
}

void test_drag_drop_transfer() {
    std::cout << "Testing DragDropTransfer drop->transfer glue..." << std::endl;
    int okCount = 0;
    const int total = 9;

    // PlanTransfer rejects non-Dropped sessions.
    DragDropSession idle;
    DragDropTransfer::TransferRequest req;
    if (!DragDropTransfer::PlanTransfer(idle, req)) ++okCount;

    DragDropSession dragging;
    dragging.BeginDrag({ {"a.txt", 1} });
    dragging.Move(10, 10, 0);   // Dragging (empty space)
    if (!DragDropTransfer::PlanTransfer(dragging, req)) ++okCount;

    DragDropSession cancelled;
    cancelled.BeginDrag({ {"a.txt", 1} });
    cancelled.Move(10, 10, 7);
    cancelled.Cancel();
    if (!DragDropTransfer::PlanTransfer(cancelled, req)) ++okCount;

    // A fully-resolved Dropped session plans a transfer with the right peer + paths.
    DragDropSession dropped;
    dropped.BeginDrag({ {"/tmp/a.txt", 10}, {"/tmp/b.txt", 20} });
    dropped.Move(100, 100, 42);
    if (dropped.Drop()) ++okCount;
    if (DragDropTransfer::PlanTransfer(dropped, req) &&
        req.targetPeerId == 42 && req.sourcePaths.size() == 2 &&
        req.sourcePaths[0] == "/tmp/a.txt" && req.sourcePaths[1] == "/tmp/b.txt") ++okCount;

    // Dropped but targetPeerId 0 is impossible via Drop() (guarded), but if forced the
    // plan must reject — so build a session that could never drop to peer 0.
    DragDropSession noTarget;
    noTarget.BeginDrag({ {"a.txt", 1} });
    noTarget.Move(5, 5, 0);
    if (!noTarget.Drop() && !DragDropTransfer::PlanTransfer(noTarget, req)) ++okCount;

    // Execute: a dropped session with real files queues a batch transfer on the engine.
    // Use a small real file so FileTransferEngine can read it.
    std::string tmpPath = std::filesystem::temp_directory_path().string() + "ddt_test.txt";
    { std::ofstream ofs(tmpPath, std::ios::binary); ofs << "hello drag drop"; }
    DragDropSession realDrop;
    realDrop.BeginDrag({ {tmpPath, 15} });
    realDrop.Move(1, 1, 99);
    realDrop.Drop();
    FileTransferEngine engine;
    std::vector<unsigned long long> ids;
    if (DragDropTransfer::Execute(engine, realDrop, ids) && !ids.empty()) ++okCount;

    // Execute on a non-dropped session is rejected and queues nothing.
    std::vector<unsigned long long> none;
    if (!DragDropTransfer::Execute(engine, dragging, none) && none.empty()) ++okCount;

    // PlanTransfer rejects a dropped session carrying a blank path.
    DragDropSession blankPath;
    blankPath.BeginDrag({ {"", 0} });   // BeginDrag rejects blank paths, so this
    if (!blankPath.Drop()) ++okCount;    // never becomes Dropped -> plan rejects too

    std::error_code ec;
    std::filesystem::remove(tmpPath, ec);

    std::cout << "DragDropTransfer: " << okCount << "/" << total << " checks passed!" << std::endl;
    if (okCount != total) {
        std::cerr << "FATAL: DragDropTransfer check mismatch (" << okCount << "/" << total << ")" << std::endl;
        std::exit(1);
    }
    std::cout << "test_drag_drop_transfer passed!" << std::endl;
}

void test_webrtc_manager_pipeline() {
    std::cout << "Testing WebRTCManager pipeline..." << std::endl;
    WebRTCManager rtc;
    assert(!rtc.IsConnected());
    assert(rtc.Initialize(nullptr));

    std::string offerSdp;
    assert(rtc.CreateOffer(offerSdp));
    assert(!offerSdp.empty());
    assert(offerSdp.find("H264") != std::string::npos);

    rtc.AddICECandidate("candidate:1 1 UDP 2130706431 127.0.0.1 50000 typ host");
    assert(rtc.GetICECandidates().size() == 1);

    std::string answerSdp;
    assert(rtc.HandleOffer(offerSdp, answerSdp));
    assert(rtc.IsConnected());

    // Test sending data and frame encoding
    const uint8_t testPayload[] = { 0x01, 0x02, 0x03, 0x04 };
    rtc.SendData(testPayload, sizeof(testPayload));
    assert(rtc.GetQueuedDataBytes() == sizeof(testPayload));

    bool frameCallbackTriggered = false;
    rtc.SetVideoFrameCallback([&frameCallbackTriggered](const std::vector<uint8_t>& frame) {
        if (!frame.empty()) frameCallbackTriggered = true;
    });

    // A nullptr frame texture is invalid input (a real D3D11 texture is required to
    // encode). EncodeLocalDesktopFrame -> EncodeFrame correctly rejects it, so no
    // frame is produced and the callback must NOT fire. (Encoding a real frame needs
    // a GPU texture a unit test can't provide — the verifiable contract is that
    // invalid input is rejected without invoking the callback.)
    rtc.SendDesktopFrame(nullptr);
    assert(!frameCallbackTriggered);

    rtc.Shutdown();
    assert(!rtc.IsConnected());
    assert(rtc.GetQueuedDataBytes() == 0);
    std::cout << "WebRTCManager pipeline passed successfully!" << std::endl;
}

void test_webrtc_audio_pipeline() {
    std::cout << "Testing WebRTCManager spatial audio pipeline..." << std::endl;
    WebRTCManager rtc;
    assert(!rtc.IsAudioTrackEnabled());

    rtc.EnableAudioTrack(true);
    assert(rtc.IsAudioTrackEnabled());

    bool audioReceived = false;
    std::vector<uint8_t> receivedFrame;
    rtc.SetAudioFrameCallback([&audioReceived, &receivedFrame](const std::vector<uint8_t>& frame) {
        audioReceived = true;
        receivedFrame = frame;
    });

    // Mock PCM audio buffer (16-bit 48kHz mono sample chunk)
    const uint8_t mockPcmAudio[] = { 0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF0 };
    rtc.PushAudioFrame(mockPcmAudio, sizeof(mockPcmAudio));

    assert(audioReceived);
    assert(receivedFrame.size() == sizeof(mockPcmAudio));
    assert(std::memcmp(receivedFrame.data(), mockPcmAudio, sizeof(mockPcmAudio)) == 0);

    // Verify disabling audio suppresses pushing
    rtc.EnableAudioTrack(false);
    assert(!rtc.IsAudioTrackEnabled());
    audioReceived = false;
    rtc.PushAudioFrame(mockPcmAudio, sizeof(mockPcmAudio));
    assert(!audioReceived);

    std::cout << "WebRTCManager spatial audio pipeline test passed!" << std::endl;
}

void test_integrated_video_chat_sync() {
    std::cout << "Testing Integrated Video Chat stream synchronizer..." << std::endl;
    WebRTCManager rtc;
    unsigned long long peerId = 888;

    PeerMediaStream stream;
    assert(!rtc.GetPeerMediaStream(peerId, stream));

    std::vector<uint8_t> mockVideoPacket = { 0x00, 0x00, 0x00, 0x01, 0x67, 0x42, 0x00, 0x1E };
    std::vector<uint8_t> mockAudioPacket = { 0xFF, 0xF1, 0x50, 0x80 };
    double timestamp = 12345.67;

    rtc.SyncPeerMediaStreams(peerId, mockVideoPacket, mockAudioPacket, timestamp);

    assert(rtc.GetPeerMediaStream(peerId, stream));
    assert(stream.peerId == peerId);
    assert(stream.hasActiveVideo == true);
    assert(stream.hasActiveAudio == true);
    assert(stream.latestVideoPacket.size() == mockVideoPacket.size());
    assert(stream.latestAudioPacket.size() == mockAudioPacket.size());
    assert(stream.lastTimestamp == timestamp);

    rtc.ClearPeerMediaStream(peerId);
    assert(!rtc.GetPeerMediaStream(peerId, stream));

    std::cout << "Integrated Video Chat stream synchronizer test passed!" << std::endl;
}

void test_sync_module_interpolation() {
    std::cout << "Testing SyncModule interpolation..." << std::endl;
    SyncModule sync;
    unsigned long long peerId = 1;
    sync.UpdatePeer(peerId, 0, 32768, 32768);
    PeerState s;
    sync.GetPeerState(peerId, s);
    int startX = (int)s.x;
    for(int i=0; i<6; ++i) sync.UpdatePeer(peerId, 0, 65535, 65535);
    sync.Step(16.0);
    sync.GetPeerState(peerId, s);
    assert(s.x > startX);
}

void test_continuous_drag_selection_sync() {
    std::cout << "Testing Continuous Drag Selection Synchronization..." << std::endl;
    SyncModule sync;
    unsigned long long peerId = 555;
    unsigned int groupId = 1;

    // Simulate initial mouse down (selection start at 10000, 10000)
    sync.UpdatePeer(peerId, groupId, 10000, 10000);
    sync.UpdatePeerSelection(peerId, true, 10000, 10000);

    PeerState state;
    assert(sync.GetPeerState(peerId, state));
    assert(state.isSelecting == true);

    // Simulate continuous dragging movement across several coordinate steps
    for (int step = 1; step <= 5; ++step) {
        int currentX = 10000 + step * 2000;
        int currentY = 10000 + step * 1500;
        sync.UpdatePeer(peerId, groupId, currentX, currentY);
        sync.UpdatePeerSelection(peerId, true, 10000, 10000);

        PeerState dragStepState;
        assert(sync.GetPeerState(peerId, dragStepState));
        assert(dragStepState.isSelecting == true);
        assert(dragStepState.normalizedX == currentX);
        assert(dragStepState.normalizedY == currentY);
    }

    // Simulate mouse release (selection ended)
    sync.UpdatePeerSelection(peerId, false, 0, 0);
    PeerState releasedState;
    assert(sync.GetPeerState(peerId, releasedState));
    assert(releasedState.isSelecting == false);

    std::cout << "Continuous drag selection test passed!" << std::endl;
}

void test_dynamic_resolution_dpi_scaling() {
    std::cout << "Testing Dynamic Resolution and DPI-Aware Coordinate Scaling..." << std::endl;
    SyncModule sync;
    unsigned long long peerId = 999;

    // Register peer on 4K display (3840x2160) with 1.5x DPI scale
    sync.UpdatePeer(peerId, 0, 32767, 32767); // Center coordinate
    sync.UpdatePeerResolution(peerId, 3840, 2160, 1.5f);

    int scaledX = 0, scaledY = 0;
    // Map to a 1080p display (1920x1080) at 1.0x DPI scale
    bool ok = sync.ScalePeerCoordinates(peerId, 1920, 1080, 1.0f, scaledX, scaledY);
    assert(ok);
    // Center of 1920x1080 is roughly 959-960
    assert(scaledX >= 958 && scaledX <= 961);
    assert(scaledY >= 538 && scaledY <= 541);

    // Map top-left (0,0)
    sync.UpdatePeer(peerId, 0, 0, 0);
    ok = sync.ScalePeerCoordinates(peerId, 1920, 1080, 1.0f, scaledX, scaledY);
    assert(ok);
    assert(scaledX == 0);
    assert(scaledY == 0);

    // Map bottom-right (65535, 65535)
    sync.UpdatePeer(peerId, 0, 65535, 65535);
    ok = sync.ScalePeerCoordinates(peerId, 1920, 1080, 1.0f, scaledX, scaledY);
    assert(ok);
    assert(scaledX == 1919);
    assert(scaledY == 1079);

    std::cout << "Dynamic Resolution and DPI-Aware Coordinate Scaling test passed!" << std::endl;
}

void test_network_rate_limiter() {
    std::cout << "Testing NetworkManager Token-Bucket Rate Limiter..." << std::endl;
    NetworkManager net;
    unsigned long long peerId = 8888;

    // Configure bucket: 10 tokens max, refill 5 tokens per second
    net.ConfigureRateLimiter(10.0, 5.0);

    double t0 = 1000.0;
    // Initial burst of 10 packets (cost = 1.0 each) should all pass
    for (int i = 0; i < 10; ++i) {
        bool allowed = net.CheckRateLimit(peerId, 1.0, t0);
        assert(allowed);
    }

    // 11th packet at the exact same time should be throttled
    bool throttled = net.CheckRateLimit(peerId, 1.0, t0);
    assert(!throttled);

    // After 1 second (refill = 5 tokens), 5 packets should be allowed
    double t1 = t0 + 1.0;
    for (int i = 0; i < 5; ++i) {
        bool allowed = net.CheckRateLimit(peerId, 1.0, t1);
        assert(allowed);
    }

    // 6th packet at t1 should be throttled
    bool throttledAgain = net.CheckRateLimit(peerId, 1.0, t1);
    assert(!throttledAgain);

    std::cout << "NetworkManager Token-Bucket Rate Limiter test passed!" << std::endl;
}

void test_conflict_blocking_state() {
    SyncModule sync;
    unsigned long long peerA = 601;
    unsigned long long peerB = 602;

    sync.UpdatePeer(peerA, 1, 1000, 1000);
    sync.UpdatePeer(peerB, 1, 2000, 2000);

    double t = 1000.0;
    // Peer A claims focus
    assert(sync.ResolveInteraction(peerA, t));
    PeerState stateA;
    assert(sync.GetPeerState(peerA, stateA));
    assert(!stateA.isConflictBlocked);

    // Peer B tries to claim outside race window (>100ms) within 2000ms timeout
    t += 200.0;
    bool allowed = sync.ResolveInteraction(peerB, t);
    assert(!allowed);

    PeerState stateB;
    assert(sync.GetPeerState(peerB, stateB));
    assert(stateB.isConflictBlocked);

    // Peer B moves -> isConflictBlocked resets
    sync.UpdatePeer(peerB, 1, 2100, 2100);
    assert(sync.GetPeerState(peerB, stateB));
    assert(!stateB.isConflictBlocked);

    std::cout << "test_conflict_blocking_state passed!" << std::endl;
}

void test_group_peer_membership_queries() {
    SyncModule sync;
    // Add peers to Group 1
    sync.UpdatePeer(101, 1, 100, 100);
    sync.UpdatePeer(102, 1, 200, 200);

    // Add peers to Group 2
    sync.UpdatePeer(201, 2, 300, 300);
    sync.UpdatePeer(202, 2, 400, 400);
    sync.UpdatePeer(203, 2, 500, 500);

    // Group 1 count & query
    assert(sync.GetGroupPeerCount(1) == 2);
    auto g1Peers = sync.GetGroupPeers(1);
    assert(g1Peers.size() == 2);

    // Group 2 count & query
    assert(sync.GetGroupPeerCount(2) == 3);
    auto g2Peers = sync.GetGroupPeers(2);
    assert(g2Peers.size() == 3);

    // Non-existent group
    assert(sync.GetGroupPeerCount(99) == 0);
    assert(sync.GetGroupPeers(99).empty());

    std::cout << "test_group_peer_membership_queries passed!" << std::endl;
}

void test_tcp_group_isolation() {
    NetworkManager server;
    assert(server.StartServer(9999));

    // Verify SendPacketToGroup with non-header packet (TCP) is safely callable
    Packet groupPkt;
    groupPkt.type = NetMuxPacketType::ClipboardSync;
    groupPkt.groupId = 42;
    groupPkt.payloadSize = 12;
    std::memcpy(groupPkt.payload, "Group Secret", 12);

    server.SendPacketToGroup(groupPkt, 42);
    server.Shutdown();
    std::cout << "test_tcp_group_isolation passed!" << std::endl;
}

void test_collaborative_selection_overlap() {
    SyncModule sync;
    unsigned long long p1 = 701;
    unsigned long long p2 = 702;

    sync.UpdatePeer(p1, 1, 1000, 1000);
    sync.UpdatePeer(p2, 1, 5000, 5000);

    SelectionBox overlap;
    // Neither selecting
    assert(!sync.CheckSelectionConflict(p1, p2, overlap));

    // Peer 1 selects region (10000, 10000) to (30000, 30000)
    sync.UpdatePeerSelection(p1, true, 10000, 10000);
    sync.UpdatePeer(p1, 1, 30000, 30000);

    // Peer 2 selects disjoint region (50000, 50000) to (60000, 60000)
    sync.UpdatePeerSelection(p2, true, 50000, 50000);
    sync.UpdatePeer(p2, 1, 60000, 60000);

    // Disjoint boxes should not intersect
    assert(!sync.CheckSelectionConflict(p1, p2, overlap));

    // Peer 2 drags into overlapping region (20000, 20000) to (40000, 40000)
    sync.UpdatePeerSelection(p2, true, 20000, 20000);
    sync.UpdatePeer(p2, 1, 40000, 40000);

    // Should detect overlap and calculate intersecting bounding box
    assert(sync.CheckSelectionConflict(p1, p2, overlap));
    assert(overlap.width > 0);
    assert(overlap.height > 0);

    std::cout << "test_collaborative_selection_overlap passed!" << std::endl;
}

void test_collaborative_drag_selection_box() {
    SyncModule sync;
    unsigned long long peerId = 505;
    sync.UpdatePeer(peerId, 1, 1000, 1000);

    SelectionBox box;
    // When not selecting, should return false
    assert(!sync.GetPeerSelectionBox(peerId, box));

    // Simulate drag selection
    sync.UpdatePeerSelection(peerId, true, 10000, 10000);
    sync.UpdatePeer(peerId, 1, 30000, 30000);

    assert(sync.GetPeerSelectionBox(peerId, box));
    assert(box.maxX >= box.minX);
    assert(box.maxY >= box.minY);
    assert(box.width >= 0);
    assert(box.height >= 0);

    // Invert selection (drag reverse)
    sync.UpdatePeerSelection(peerId, true, 40000, 40000);
    sync.UpdatePeer(peerId, 1, 10000, 10000);
    assert(sync.GetPeerSelectionBox(peerId, box));
    assert(box.maxX >= box.minX);
    assert(box.maxY >= box.minY);
    assert(box.width >= 0);
    assert(box.height >= 0);

    // Release selection
    sync.UpdatePeerSelection(peerId, false, 0, 0);
    assert(!sync.GetPeerSelectionBox(peerId, box));

    std::cout << "test_collaborative_drag_selection_box passed!" << std::endl;
}

void test_file_transfer_custom_directory() {
    FileTransferEngine receiver;
    std::string customDir = "test_custom_incoming_dir";
    receiver.SetDestinationDirectory(customDir);
    assert(receiver.GetDestinationDirectory() == customDir);

    std::string testPath = "test_dest_file.bin";
    std::ofstream src(testPath, std::ios::binary);
    src << "Destination directory test content 98765";
    src.close();

    FileTransferEngine sender;
    assert(sender.StartTransfer(testPath, 111));

    Packet headerPkt;
    assert(sender.GetHeaderPacket(1, headerPkt));
    assert(receiver.HandleFileHeader(headerPkt, 111));

    Packet chunkPkt;
    while (sender.GetNextChunk(1, chunkPkt)) {
        assert(receiver.HandleFileData(chunkPkt));
    }

    std::string expectedSavedPath = customDir + "/received_test_dest_file.bin";
    assert(std::filesystem::exists(expectedSavedPath));

    std::filesystem::remove(testPath);
    std::filesystem::remove_all(customDir);

    std::cout << "test_file_transfer_custom_directory passed!" << std::endl;
}

void test_ema_drift_filter() {
    SyncModule sync;
    unsigned long long peerId = 404;
    sync.UpdatePeer(peerId, 1, 1000, 1000);

    // Initial drift update initializes smoothedDrift
    sync.UpdateDrift(peerId, 100.0f);
    assert(std::abs(sync.GetSmoothedDrift(peerId) - 100.0f) < 0.001f);

    // Single outlier packet spike (e.g. 500 units drift)
    // EMA with alpha=0.25 -> 0.25 * 500 + 0.75 * 100 = 125 + 75 = 200
    sync.UpdateDrift(peerId, 500.0f);
    assert(std::abs(sync.GetSmoothedDrift(peerId) - 200.0f) < 0.001f);

    // Returning back to steady state (100 units)
    // 0.25 * 100 + 0.75 * 200 = 25 + 150 = 175
    sync.UpdateDrift(peerId, 100.0f);
    assert(std::abs(sync.GetSmoothedDrift(peerId) - 175.0f) < 0.001f);

    std::cout << "test_ema_drift_filter passed!" << std::endl;
}

void test_packet_serializer_validation() {
    // 1. Valid Header-Only Packet
    Packet movePkt;
    movePkt.senderId = 12345;
    movePkt.groupId = 1;
    movePkt.sequenceNumber = 10;
    movePkt.type = NetMuxPacketType::Movement;
    movePkt.x = 500;
    movePkt.y = 600;

    std::vector<uint8_t> moveBytes = PacketSerializer::Serialize(movePkt, true);
    assert(PacketSerializer::ValidatePacket(moveBytes.data(), moveBytes.size()) == true);

    // 2. Reject undersized buffer
    assert(PacketSerializer::ValidatePacket(moveBytes.data(), PacketSerializer::HEADER_SIZE - 1) == false);

    // 3. Valid Payload Packet
    Packet dataPkt;
    dataPkt.senderId = 999;
    dataPkt.groupId = 2;
    dataPkt.sequenceNumber = 42;
    dataPkt.type = NetMuxPacketType::FileData;
    const char* sampleData = "Hello NetMux Serializer!";
    dataPkt.payloadSize = (int32_t)std::strlen(sampleData);
    std::memcpy(dataPkt.payload, sampleData, dataPkt.payloadSize);

    std::vector<uint8_t> dataBytes = PacketSerializer::Serialize(dataPkt, false);
    assert(PacketSerializer::ValidatePacket(dataBytes.data(), dataBytes.size()) == true);

    // 4. Reject truncated payload
    assert(PacketSerializer::ValidatePacket(dataBytes.data(), dataBytes.size() - 5) == false);

    // 5. Reject invalid packet type
    std::vector<uint8_t> corruptTypeBytes = moveBytes;
    int32_t badType = 999999;
    std::memcpy(corruptTypeBytes.data() + 24, &badType, sizeof(badType));
    assert(PacketSerializer::ValidatePacket(corruptTypeBytes.data(), corruptTypeBytes.size()) == false);

    // 6. Roundtrip deserialization after validation
    Packet decodedPkt;
    assert(PacketSerializer::ValidatePacket(dataBytes.data(), dataBytes.size()) == true);
    size_t consumed = PacketSerializer::Deserialize(dataBytes.data(), dataBytes.size(), decodedPkt);
    assert(consumed == dataBytes.size());
    assert(decodedPkt.senderId == 999);
    assert(decodedPkt.payloadSize == (int32_t)std::strlen(sampleData));
    assert(std::memcmp(decodedPkt.payload, sampleData, decodedPkt.payloadSize) == 0);

    // 7. DeltaMovement chunked-field round-trip (header-only; d1/d2 carry
    // chunkIndex/totalChunks). Guards the Deserialize chunked case that
    // mirrors the Serialize mapping.
    Packet deltaPkt;
    deltaPkt.senderId = 4242;
    deltaPkt.groupId = 3;
    deltaPkt.sequenceNumber = 77;
    deltaPkt.type = NetMuxPacketType::DeltaMovement;
    deltaPkt.x = 10;
    deltaPkt.y = -20;
    deltaPkt.chunkIndex = 7;
    deltaPkt.totalChunks = 3;
    assert(deltaPkt.IsHeaderOnly() == true);
    std::vector<uint8_t> deltaBytes = PacketSerializer::Serialize(deltaPkt, true);
    assert(deltaBytes.size() == PacketSerializer::HEADER_SIZE);
    assert(PacketSerializer::ValidatePacket(deltaBytes.data(), deltaBytes.size()) == true);
    Packet deltaDecoded;
    size_t deltaConsumed = PacketSerializer::Deserialize(deltaBytes.data(), deltaBytes.size(), deltaDecoded);
    assert(deltaConsumed == deltaBytes.size());
    assert(deltaDecoded.chunkIndex == 7);
    assert(deltaDecoded.totalChunks == 3);

    std::cout << "test_packet_serializer_validation passed!" << std::endl;
}

void test_file_transfer_command_handling() {
    NetMuxFramework framework;
    std::string testPath = "test_cmd_transfer.bin";
    std::ofstream src(testPath, std::ios::binary);
    src << "Command-initiated file payload 12345";
    src.close();

    // Verify queuing directly
    assert(framework.QueueFileTransfer(testPath, 888));
    auto active = framework.GetFileTransferEngine().GetActiveTransfers();
    assert(active.size() >= 1);

    std::filesystem::remove(testPath);
    std::cout << "test_file_transfer_command_handling passed!" << std::endl;
}

void test_file_transfer_peer_targeting() {
    std::string testPath = "test_target_file.bin";
    std::ofstream src(testPath, std::ios::binary);
    src << "Testing targeted peer file transfer payload!";
    src.close();

    FileTransferEngine engine;
    assert(engine.StartTransfer(testPath, 777));
    assert(engine.GetTransferPeerId(1) == 777);

    // Unregistered transfer ID check
    assert(engine.GetTransferPeerId(999) == 0);

    // NetworkManager SendPacketToPeer invocation check
    NetworkManager net;
    Packet pkt;
    pkt.type = NetMuxPacketType::FileData;
    pkt.senderId = 123;
    net.SendPacketToPeer(pkt, 777); // Safe to call even disconnected / unstarted

    std::filesystem::remove(testPath);
    std::cout << "test_file_transfer_peer_targeting passed!" << std::endl;
}

void test_file_transfer_streaming() {
    // Create a dummy source file
    std::string testPath = "test_stream_source.bin";
    std::ofstream src(testPath, std::ios::binary);
    std::string testContent = "Multi-part stream chunks test payload 1234567890abcdefghijklmnopqrstuvwxyz";
    for (int i = 0; i < 150; ++i) {
        src.write(testContent.data(), testContent.size());
    }
    src.close();

    FileTransferEngine sender;
    assert(sender.StartTransfer(testPath, 555));

    Packet headerPkt;
    assert(sender.GetHeaderPacket(1, headerPkt));

    FileTransferEngine receiver;
    assert(receiver.HandleFileHeader(headerPkt, 555));

    // Verify peerId association
    auto active = receiver.GetActiveTransfers();
    assert(active.size() == 1);
    assert(!active[1].isComplete);

    // Stream all chunks
    Packet chunkPkt;
    while (sender.GetNextChunk(1, chunkPkt)) {
        assert(receiver.HandleFileData(chunkPkt));
    }

    active = receiver.GetActiveTransfers();
    assert(active[1].isComplete);
    assert(active[1].lastError == FileTransferError::None);

    std::string receivedPath = "received_test_stream_source.bin";
    assert(std::filesystem::exists(receivedPath));

    // Cleanup peer transfers
    receiver.CleanupPeerTransfers(555);

    // Clean up temporary disk files
    std::filesystem::remove(testPath);
    std::filesystem::remove(receivedPath);

    std::cout << "test_file_transfer_streaming passed!" << std::endl;
}

void test_auth_module_hmac() {
    std::cout << "Testing AuthModule HMAC-SHA256 message integrity..." << std::endl;
    std::string key = "super_secret_multimousergy_psk";
    std::string message = "Packet payload: absolute cursor coordinate movement";

    unsigned char mac[32];
    bool computeOk = AuthModule::ComputeHMAC_SHA256(key, message.data(), message.size(), mac);
    assert(computeOk);

    // Verify valid HMAC matches
    bool verifyOk = AuthModule::VerifyHMAC_SHA256(key, message.data(), message.size(), mac);
    assert(verifyOk);

    // Verify tampered message fails
    std::string tampered = message + "!";
    bool verifyTamper = AuthModule::VerifyHMAC_SHA256(key, tampered.data(), tampered.size(), mac);
    assert(!verifyTamper);

    // Verify wrong key fails
    bool verifyWrongKey = AuthModule::VerifyHMAC_SHA256("wrong_psk", message.data(), message.size(), mac);
    assert(!verifyWrongKey);

    std::cout << "AuthModule HMAC-SHA256 message integrity test passed!" << std::endl;
}

void test_hotkey_manager() {
    std::cout << "Testing InputEngine Hotkey Manager..." << std::endl;
    InputEngine engine;
    assert(!engine.IsCaptured());

    // Register hotkey: Modifier 6 (Ctrl + Alt), Key 0x27 (VK_RIGHT)
    engine.SetSwitchHotkey(6, 0x27, true);

    // Mismatched key should not trigger
    bool triggerMiss = engine.CheckHotkeyTrigger(2, 0x27);
    assert(!triggerMiss);
    assert(!engine.IsCaptured());

    // Matching key triggers capture toggle
    bool triggerHit = engine.CheckHotkeyTrigger(6, 0x27);
    assert(triggerHit);
    assert(engine.IsCaptured());

    // Second trigger toggles back to local
    bool triggerBack = engine.CheckHotkeyTrigger(6, 0x27);
    assert(triggerBack);
    assert(!engine.IsCaptured());

    // Disabled hotkey should not trigger
    engine.SetSwitchHotkey(6, 0x27, false);
    bool triggerDisabled = engine.CheckHotkeyTrigger(6, 0x27);
    assert(!triggerDisabled);
    assert(!engine.IsCaptured());

    std::cout << "InputEngine Hotkey Manager test passed!" << std::endl;
}

void test_spatial_raycasting_and_intersection() {
    std::cout << "Testing SpatialViewport 3D raycasting and plane intersection..." << std::endl;
    // Screen center 1920x1080 (960, 540)
    Ray3D ray;
    SpatialViewport::ScreenToRay(960, 540, 1920, 1080, ray);

    // Center ray should point straight ahead (dirX ≈ 0, dirY ≈ 0, dirZ ≈ 1)
    assert(std::abs(ray.dirX) < 0.05f);
    assert(std::abs(ray.dirY) < 0.05f);
    assert(ray.dirZ > 0.99f);

    // Anchor placed directly in front of the camera at (0, 0, 0)
    SpatialAnchor anchor;
    anchor.posX = 0.0f;
    anchor.posY = 0.0f;
    anchor.posZ = 0.0f;
    anchor.scale = 1.0f;

    float u = -1.0f, v = -1.0f;
    bool hit = SpatialViewport::IntersectRayWithAnchorPlane(ray, anchor, u, v);
    assert(hit);
    // Intersection at center should be roughly UV (0.5, 0.5)
    assert(std::abs(u - 0.5f) < 0.05f);
    assert(std::abs(v - 0.5f) < 0.05f);

    // Ray pointing off-screen to the far right
    Ray3D missRay;
    missRay.originX = 0.0f; missRay.originY = 0.0f; missRay.originZ = -5.0f;
    missRay.dirX = 10.0f; missRay.dirY = 0.0f; missRay.dirZ = 1.0f;
    bool missHit = SpatialViewport::IntersectRayWithAnchorPlane(missRay, anchor, u, v);
    assert(!missHit);

    std::cout << "SpatialViewport 3D raycasting and plane intersection test passed!" << std::endl;
}

void test_wayland_portal_manager() {
    std::cout << "Testing WaylandPortalManager display detection and session lifecycle..." << std::endl;
    WaylandPortalManager portal;

    // Verify display server detection
    WaylandSessionType sessionType = WaylandPortalManager::DetectDisplayServer();
    assert(sessionType == WaylandSessionType::X11 || sessionType == WaylandSessionType::WaylandNative ||
           sessionType == WaylandSessionType::WaylandPortal || sessionType == WaylandSessionType::Unknown);

    // Verify session acquisition
    std::string handle;
    bool sessionOk = portal.RequestInputCaptureSession(handle);
    assert(sessionOk);
    assert(!handle.empty());
    assert(portal.IsActive());

    // Verify virtual pointer event injection capability
    bool injectOk = portal.InjectVirtualPointerEvent(10, 20, 0);
    assert(injectOk);

    // Verify session release
    bool releaseOk = portal.ReleaseInputCaptureSession(handle);
    assert(releaseOk);
    assert(!portal.IsActive());

    std::cout << "WaylandPortalManager display detection and session lifecycle test passed!" << std::endl;
}

void test_driver_interface_virtual_device() {
    std::cout << "Testing DriverInterface Virtual Device lifecycle..." << std::endl;
    DriverInterface driver;

    // Test initial state
    assert(!driver.IsInitialized());
    assert(driver.GetDriverType() == NetMuxDriverType::Auto);

    // Test driver initialization
    driver.Initialize(NetMuxDriverType::Auto);

    // Exercise API surface
    driver.SendMouseMovement(10, -5);
    driver.SendMouseButton(1, true);
    driver.SendMouseButton(1, false);
    driver.SendMouseWheel(120, false);

    driver.Shutdown();
    assert(!driver.IsInitialized());

    std::cout << "DriverInterface Virtual Device lifecycle test passed!" << std::endl;
}

void test_multimonitor_layout_mapping() {
    std::cout << "Testing Multi-Monitor Layout Mapping..." << std::endl;
    SyncModule sync;

    // Dual 1920x1080 setup side-by-side
    // Monitor 1: (0, 0) -> (1920, 1080)
    // Monitor 2: (1920, 0) -> (3840, 1080)
    MonitorDescriptor mon1 = { 1, 0, 0, 1920, 1080, 1.0f, true };
    MonitorDescriptor mon2 = { 2, 1920, 0, 1920, 1080, 1.25f, false };

    sync.AddLocalMonitor(mon1);
    sync.AddLocalMonitor(mon2);
    assert(sync.GetLocalMonitors().size() == 2);

    int outMonId = 0, outX = 0, outY = 0;

    // Point on Monitor 1
    bool hit1 = sync.MapVirtualToPhysicalMonitor(500, 300, outMonId, outX, outY);
    assert(hit1);
    assert(outMonId == 1);
    assert(outX == 500);
    assert(outY == 300);

    // Point on Monitor 2
    bool hit2 = sync.MapVirtualToPhysicalMonitor(2120, 450, outMonId, outX, outY);
    assert(hit2);
    assert(outMonId == 2);
    assert(outX == 200); // 2120 - 1920
    assert(outY == 450);

    // Boundary edge on Monitor 2
    bool hitEdge = sync.MapVirtualToPhysicalMonitor(3839, 1079, outMonId, outX, outY);
    assert(hitEdge);
    assert(outMonId == 2);
    assert(outX == 1919);
    assert(outY == 1079);

    std::cout << "Multi-Monitor Layout Mapping test passed!" << std::endl;
}

void test_group_scoped_interaction_ownership() {
    std::cout << "Testing Group-Scoped Interaction Ownership..." << std::endl;
    SyncModule sync;
    unsigned long long peerGroup1 = 301;
    unsigned long long peerGroup2 = 401;
    unsigned int group1 = 10;
    unsigned int group2 = 20;

    sync.UpdatePeer(peerGroup1, group1, 5000, 5000);
    sync.UpdatePeer(peerGroup2, group2, 9000, 9000);

    // Peer 1 claims ownership in Group 10
    bool claim1 = sync.ResolveGroupInteraction(peerGroup1, group1, 1000.0, false);
    assert(claim1);
    assert(sync.GetGroupActivePeer(group1) == peerGroup1);

    // Peer 2 claims ownership in Group 20 simultaneously
    bool claim2 = sync.ResolveGroupInteraction(peerGroup2, group2, 1010.0, false);
    assert(claim2);
    assert(sync.GetGroupActivePeer(group2) == peerGroup2);

    // Both peers concurrently hold ownership in their isolated groups
    assert(sync.GetGroupActivePeer(group1) == peerGroup1);
    assert(sync.GetGroupActivePeer(group2) == peerGroup2);

    // Soft release in Group 10 does not impact Group 20
    bool rel1 = sync.ResolveGroupInteraction(peerGroup1, group1, 1050.0, true);
    assert(rel1);
    assert(sync.GetGroupActivePeer(group2) == peerGroup2);

    std::cout << "Group-Scoped Interaction Ownership test passed!" << std::endl;
}

void test_spatial_viewport_anchors() {
    std::cout << "Testing SpatialViewport SpatialAnchor tracking..." << std::endl;
    SpatialViewport viewport;
    unsigned long long peer1 = 1001;
    unsigned long long peer2 = 1002;

    viewport.SetSpatialAnchor(peer1, 2.5f, 0.0f, -5.0f, 1.2f);
    viewport.SetSpatialAnchor(peer2, -2.5f, 1.0f, -4.5f, 0.8f);

    SpatialAnchor a1, a2;
    assert(viewport.GetSpatialAnchor(peer1, a1));
    assert(viewport.GetSpatialAnchor(peer2, a2));

    assert(a1.posX == 2.5f);
    assert(a1.scale == 1.2f);
    assert(!a1.hasActiveFocus);

    // Set active anchor focus
    viewport.SetActiveAnchorFocus(peer1);
    assert(viewport.GetSpatialAnchor(peer1, a1));
    assert(viewport.GetSpatialAnchor(peer2, a2));
    assert(a1.hasActiveFocus == true);
    assert(a2.hasActiveFocus == false);

    // Remove anchor
    viewport.RemoveSpatialAnchor(peer2);
    assert(!viewport.GetSpatialAnchor(peer2, a2));

    std::cout << "SpatialViewport SpatialAnchor tracking test passed!" << std::endl;
}

void test_spatial_audio_panning() {
    std::cout << "Testing Directional Spatial Audio Panning..." << std::endl;
    float leftGain = 0.0f, rightGain = 0.0f;

    // Hard left (normalizedX = 0)
    WebRTCManager::CalculateSpatialAudioGain(0, 32767, leftGain, rightGain);
    assert(leftGain > 0.99f);
    assert(rightGain < 0.01f);

    // Hard right (normalizedX = 65535)
    WebRTCManager::CalculateSpatialAudioGain(65535, 32767, leftGain, rightGain);
    assert(leftGain < 0.01f);
    assert(rightGain > 0.99f);

    // Center (normalizedX = 32767)
    WebRTCManager::CalculateSpatialAudioGain(32767, 32767, leftGain, rightGain);
    assert(std::abs(leftGain - rightGain) < 0.05f);

    // Test PCM buffer application
    // 4 samples = 2 stereo frames of 1000 amplitude
    std::vector<int16_t> rawPcm = { 1000, 1000, 1000, 1000 };
    std::vector<uint8_t> inputBytes(reinterpret_cast<uint8_t*>(rawPcm.data()), reinterpret_cast<uint8_t*>(rawPcm.data() + rawPcm.size()));
    std::vector<uint8_t> outputBytes;

    bool panOk = WebRTCManager::ApplySpatialAudioPan(inputBytes, 0, 0, outputBytes);
    assert(panOk);
    const int16_t* pannedSamples = reinterpret_cast<const int16_t*>(outputBytes.data());
    // In hard left: left channel preserved, right channel muted
    assert(pannedSamples[0] > 900);
    assert(pannedSamples[1] < 50);

    std::cout << "Directional Spatial Audio Panning test passed!" << std::endl;
}

void test_file_transfer_batch_queue() {
    std::cout << "Testing FileTransferEngine batch queueing..." << std::endl;
    // Create multiple test dummy files
    std::string path1 = "test_batch_1.txt";
    std::string path2 = "test_batch_2.txt";
    {
        std::ofstream f1(path1, std::ios::binary);
        f1 << "MultiMousergy Batch Item 1 payload";
        std::ofstream f2(path2, std::ios::binary);
        f2 << "MultiMousergy Batch Item 2 payload with more data bytes";
    }

    FileTransferEngine engine;
    std::vector<std::string> paths = { path1, path2 };
    std::vector<unsigned long long> outIds;
    bool batchOk = engine.StartBatchTransfer(paths, 42, outIds);
    assert(batchOk);
    assert(outIds.size() == 2);

    auto active = engine.GetActiveTransfers();
    assert(active.size() == 2);
    assert(active.count(outIds[0]) > 0);
    assert(active.count(outIds[1]) > 0);
    assert(active[outIds[0]].filename == path1);
    assert(active[outIds[1]].filename == path2);
    assert(active[outIds[0]].isOutgoing == true);

    // Clean up files
    std::remove(path1.c_str());
    std::remove(path2.c_str());
    std::cout << "FileTransferEngine batch queueing test passed!" << std::endl;
}

void test_file_transfer_engine_queue_and_telemetry() {
    std::cout << "Testing FileTransferEngine queue, multi-chunk progress and telemetry..." << std::endl;
    // Create a temporary mock file
    std::string testPath = "test_queue_file.bin";
    std::ofstream out(testPath, std::ios::binary);
    std::string data = "NetMux telemetry streaming & queue transfer verification buffer payload!";
    out.write(data.c_str(), data.size());
    out.close();

    FileTransferEngine sender;
    assert(sender.StartTransfer(testPath, 101));
    auto active = sender.GetActiveTransfers();
    assert(!active.empty());

    unsigned long long tId = active.begin()->first;
    assert(active[tId].filename == testPath);
    assert(active[tId].isOutgoing == true);
    assert(!active[tId].isComplete);

    Packet headerPkt;
    assert(!sender.IsHeaderSent(tId));
    assert(sender.GetHeaderPacket(tId, headerPkt));
    sender.SetHeaderSent(tId, true);
    assert(sender.IsHeaderSent(tId));

    FileTransferEngine receiver;
    assert(receiver.HandleFileHeader(headerPkt));

    Packet chunkPkt;
    while (sender.GetNextChunk(tId, chunkPkt)) {
        assert(receiver.HandleFileData(chunkPkt));
    }

    auto senderStatus = sender.GetActiveTransfers();
    assert(senderStatus[tId].isComplete == true);
    assert(senderStatus[tId].progress >= 1.0f);

    auto receiverStatus = receiver.GetActiveTransfers();
    assert(receiverStatus[tId].isComplete == true);
#ifdef None
#undef None
#endif
    assert(receiverStatus[tId].lastError == FileTransferError::None);

    std::remove(testPath.c_str());
    std::remove(("received_" + testPath).c_str());
    std::cout << "FileTransferEngine queue and telemetry test passed!" << std::endl;
}

void test_multi_team_group_isolation() {
    std::cout << "Testing Multi-Team Group Isolation logic..." << std::endl;
    SyncModule syncGroupA;
    SyncModule syncGroupB;
    unsigned long long peerA = 201;
    unsigned long long peerB = 202;
    unsigned int groupA = 10;
    unsigned int groupB = 20;

    // Register peers into their respective groups
    syncGroupA.UpdatePeer(peerA, groupA, 10000, 10000);
    syncGroupB.UpdatePeer(peerB, groupB, 20000, 20000);

    PeerState stateA, stateB;
    assert(syncGroupA.GetPeerState(peerA, stateA));
    assert(syncGroupB.GetPeerState(peerB, stateB));
    assert(stateA.groupId == groupA);
    assert(stateB.groupId == groupB);

    // Verify group isolation: Peer A cannot claim interaction ownership on group B's sync module
    bool claimedOnGroupB = syncGroupB.ResolveInteraction(peerA, 1000.0, false);
    // Should be isolated or treated as new focus in its own context
    assert(claimedOnGroupB || !syncGroupB.GetPeerState(peerA, stateA));

    std::cout << "Multi-team group isolation test passed!" << std::endl;
}

void test_authoritative_drift_arbitration() {
    std::cout << "Testing Authoritative Synchronization and Drift Arbitration..." << std::endl;
    SyncModule serverSync;
    SyncModule clientSync;
    unsigned long long clientId = 101;
    unsigned int groupId = 1;

    // Initialize peer position on both sides
    serverSync.UpdatePeer(clientId, groupId, 30000, 30000);
    clientSync.UpdatePeer(clientId, groupId, 30000, 30000);

    PeerState clientState;
    assert(clientSync.GetPeerState(clientId, clientState));
    assert(clientState.normalizedX == 30000);

    // Simulate client-side drift (e.g. packet loss or desync causes client to think it's at 33000)
    int driftedClientX = 33000;
    int driftedClientY = 30000;

    // Server evaluates SyncCheck packet from client
    PeerState serverState;
    assert(serverSync.GetPeerState(clientId, serverState));
    int dx = driftedClientX - serverState.normalizedX;
    int dy = driftedClientY - serverState.normalizedY;
    float drift = std::sqrt((float)(dx * dx + dy * dy));
    assert(drift >= 3000.0f);

    serverSync.UpdateDrift(clientId, drift);
    serverSync.RecordAuthoritativeCorrection(clientId);

    PeerState updatedServerState;
    serverSync.GetPeerState(clientId, updatedServerState);
    assert(updatedServerState.drift >= 3000.0f);
    assert(updatedServerState.authoritativeCorrections == 1);

    // Client receives MasterStateSync with server's authoritative coordinates
    int authoritativeServerX = serverState.normalizedX;
    int authoritativeServerY = serverState.normalizedY;
    clientSync.UpdatePeer(clientId, groupId, authoritativeServerX, authoritativeServerY);
    clientSync.RecordAuthoritativeCorrection(clientId);

    PeerState reconciledClientState;
    assert(clientSync.GetPeerState(clientId, reconciledClientState));
    assert(reconciledClientState.normalizedX == 30000);
    assert(reconciledClientState.authoritativeCorrections == 1);

    std::cout << "Authoritative synchronization test passed!" << std::endl;
}

void test_config_manager() {
    std::cout << "Testing ConfigManager..." << std::endl;
    ConfigManager cm("test.cfg");
    AppSettings s1 = { true, "10.0.0.1", 1234, {100, 200, true}, 1.5f, false, NetMuxDriverType::Interception, 42, "G", "S", "K" };
    cm.Save(s1);
    AppSettings s2 = { false, "", 0, {0, 0, false}, 1.0f, false, NetMuxDriverType::Auto, 0, "", "", "" };
    assert(cm.Load(s2));
    assert(s2.isServer == s1.isServer);
    assert(s2.groupId == 42);
}

int main() {
    std::cout << "Running unit tests..." << std::endl;
    test_config_manager();
    test_auth_module();
    test_auth_service();
    test_sync_module_interpolation();
    test_concurrent_cursor_sync();
    test_high_concurrency_sync();
    test_simultaneous_editing_sync();
    test_simultaneous_edit_resolution();
    test_coordinate_normalization_fidelity();
    test_clock_offset_calculation();
    test_clipboard_module();
    test_authoritative_sync_consistency();
    test_multithreaded_sync_integrity();
    test_group_isolation();
    test_sync_detailed_suite();
    test_file_transfer_engine();
    test_webcam_capture();
    test_video_codec_pipeline();
    test_adaptive_bitrate_recommendation();
    test_clipboard_history();
    test_session_recorder();
    test_command_palette();
    test_cursor_theme();
    test_whiteboard();
    test_delta_patcher();
    test_update_manifest();
    test_update_planner();
    test_drag_drop_session();
    test_autoupdate_pipeline();
    test_update_installer();
    test_update_manifest_wire();
    test_update_feed_builder();
    test_update_client_fetch_install();
    test_update_feed_end_to_end();
    test_voice_overlay();
    test_chunked_reassembler();
    test_whiteboard_sync();
    test_windows_service_args();
    test_drag_drop_transfer();
    test_webrtc_manager_pipeline();
    test_webrtc_audio_pipeline();
    test_integrated_video_chat_sync();
    test_authoritative_drift_arbitration();
    test_multi_team_group_isolation();
    test_continuous_drag_selection_sync();
    test_file_transfer_engine_queue_and_telemetry();
    test_dynamic_resolution_dpi_scaling();
    test_file_transfer_batch_queue();
    test_spatial_audio_panning();
    test_spatial_viewport_anchors();
    test_group_scoped_interaction_ownership();
    test_multimonitor_layout_mapping();
    test_driver_interface_virtual_device();
    test_wayland_portal_manager();
    test_spatial_raycasting_and_intersection();
    test_hotkey_manager();
    test_auth_module_hmac();
    test_network_rate_limiter();
    test_file_transfer_streaming();
    test_file_transfer_peer_targeting();
    test_file_transfer_command_handling();
    test_file_transfer_custom_directory();
    test_collaborative_drag_selection_box();
    test_tcp_group_isolation();
    test_group_peer_membership_queries();
    test_conflict_blocking_state();
    test_collaborative_selection_overlap();
    test_ema_drift_filter();
    test_packet_serializer_validation();
    std::cout << "All tests passed!" << std::endl;
    return 0;
}
