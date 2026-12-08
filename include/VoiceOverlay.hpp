#pragma once
// VoiceOverlay - bind live voice streams to named cursor focus regions.
//
// Why: NetMux already pans received audio continuously by a peer's cursor x/y
// (WebRTCManager::CalculateSpatialAudioGain / ApplySpatialAudioPan). "Voice Overlay" is the
// complementary, discrete model: it answers *which focus area a voice belongs to* so the UI
// can show who is speaking in each shared region and audio can be gated/ducked by focus. This
// is a different question from continuous panning - a region is a named rectangle (a shared
// window, a slide, a canvas quadrant) and a peer's voice is bound to the region their cursor
// currently rests in. Keeping it a separate pure model (rather than folding it into
// WebRTCManager) means region membership and speaking-queries are unit-testable without audio
// hardware or the WebRTC pipeline, matching Whiteboard/ClipboardHistory/CommandPalette.
//
// Also provided: AudioRingBuffer, a bounded single-producer sample buffer the (hardware)
// WASAPI capture adapter will feed. It is deliberately independent of WASAPI so the capture
// pacing / overflow policy is testable; only the OS capture call itself needs a live mic.
//
// Design decisions:
//  - Regions are rectangles in the shared normalized screen space SyncModule already uses
//    (so a region drawn on one peer maps to the same place on another). The FIRST region
//    containing a point wins, so overlapping regions resolve deterministically.
//  - Binding is cursor-driven: UpdatePeerCursor re-evaluates which region a peer's cursor is
//    over and re-binds their voice to it (or to none). A peer who moves off every region is
//    un-bound, not stuck to the last one.
//  - "Speaking" = stream active AND not muted. Gain is carried but does not gate membership
//    (a quiet-but-active stream still shows as speaking; the overlay can render gain).
//  - Thread safety is left to the caller (one owner thread), consistent with the other pure
//    data models here; the audio/network layers serialize access. AudioRingBuffer is
//    single-producer/single-consumer safe by construction (index-only updates).
//  - Bounded memory: AudioRingBuffer never grows; on overflow it overwrites the OLDEST
//    samples (a live voice stream cares about recency, not completeness) and counts drops so
//    the caller can report clipping/backpressure.

#include <cstdint>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// AudioRingBuffer - bounded sample buffer for a live capture stream.
// ---------------------------------------------------------------------------
class AudioRingBuffer {
public:
    // `capacitySamples` is the fixed ring size in samples (not bytes). Must be > 0.
    explicit AudioRingBuffer(size_t capacitySamples);

    // Append up to `count` samples. If they don't fit, the OLDEST samples are overwritten and
    // the dropped count is incremented. Returns the number of samples actually retained
    // (may be less than `count` only when the input is larger than the whole ring).
    size_t Write(const int16_t* samples, size_t count);

    // Read up to `count` samples into `out`, consuming them. Returns the number read
    // (0 when empty). Caller drains regularly to bound latency.
    size_t Read(int16_t* out, size_t count);

    size_t Capacity() const { return m_capacity; }
    size_t Available() const { return m_count; }         // samples readable now
    size_t FreeSpace() const { return m_capacity - m_count; }
    uint64_t DroppedSamples() const { return m_dropped; } // overwritten-oldest total
    void Clear();

private:
    std::vector<int16_t> m_buf;
    size_t m_capacity = 0;
    size_t m_head = 0;   // read position
    size_t m_count = 0;  // samples currently stored
    uint64_t m_dropped = 0;
};

// ---------------------------------------------------------------------------
// VoiceOverlay - per-peer voice stream state bound to named focus regions.
// ---------------------------------------------------------------------------
class VoiceOverlay {
public:
    // A named rectangular focus region in shared normalized screen space.
    struct FocusRegion {
        std::string id;         // non-empty unique id (e.g. "window:notepad")
        float x = 0, y = 0;     // top-left
        float w = 0, h = 0;     // size (w,h >= 0)
    };

    // Per-peer voice stream state. `focusRegionId` is "" when the peer's cursor is over no
    // region (their voice is then un-bound and not attributed to any overlay area).
    struct StreamState {
        bool active = false;
        bool muted = false;
        float gain = 1.0f;
        std::string focusRegionId;
    };

    // --- Focus regions ---
    // Register a region. Returns false (and stores nothing) if id is blank, w/h negative, or
    // the id is already used (regions must be uniquely named to keep queries unambiguous).
    bool AddRegion(const FocusRegion& region);
    // Remove a region; peers bound to it become un-bound. Returns false if not present.
    bool RemoveRegion(const std::string& id);
    void ClearRegions();
    size_t RegionCount() const { return m_regions.size(); }
    const FocusRegion* GetRegion(const std::string& id) const;

    // --- Cursor-driven binding ---
    // Re-evaluate which region (x,y) falls in and re-bind the peer's voice to it (or un-bind).
    // Creates the stream entry if unseen. Returns the bound region id, or "" for none.
    std::string UpdatePeerCursor(uint64_t peerId, float x, float y);

    // --- Stream control ---
    void SetStreamActive(uint64_t peerId, bool active);
    void SetStreamMuted(uint64_t peerId, bool muted);
    void SetStreamGain(uint64_t peerId, float gain);
    // Drop a peer's stream entirely (they left).
    void RemoveStream(uint64_t peerId);

    // --- Queries (for the overlay + focus-gated audio) ---
    // Peers that are active + not muted + bound to `regionId` (the "who's speaking here" set).
    std::vector<uint64_t> SpeakingInRegion(const std::string& regionId) const;
    // The region a peer is bound to ("" if un-bound / unknown peer).
    std::string PeerFocusRegion(uint64_t peerId) const;
    const StreamState* GetStream(uint64_t peerId) const;
    size_t StreamCount() const { return m_streams.size(); }

private:
    // The region containing (x,y), or nullptr. First match wins for determinism.
    const FocusRegion* RegionAt(float x, float y) const;

    std::vector<FocusRegion> m_regions;
    std::map<uint64_t, StreamState> m_streams;
};
