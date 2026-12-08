#pragma once
#include <string>
#include <vector>
#include <cstdint>

/**
 * SessionRecorder - Record and replay cursor/interaction event streams.
 *
 * Why: Debugging a multi-cursor session is painful — bugs are timing-dependent,
 * involve several peers, and vanish the moment you try to reproduce them. And
 * demo videos need a deterministic way to re-run a session. Recording the raw
 * event stream (movement, clicks, selection, wheel, keyboard) and replaying it
 * solves both: you get a faithful repro for debugging and a scriptable demo.
 *
 * Design decisions:
 *  - Record at the Packet level (the wire format) rather than at the input-hook
 *    level. This captures exactly what the network layer saw — including peer
 *    attribution and timestamps — which is what actually matters for repro. It
 *    also keeps this class transport-agnostic and unit-testable without a live
 *    network or OS hooks.
 *  - Timestamps are stored relative to the session start (t=0 at Record start),
 *    so a replay can reconstruct inter-event timing precisely regardless of
 *    wall-clock drift. This is the whole point of "replay" versus "just play the
 *    events back as fast as possible."
 *  - Bounded memory: a long session can generate a huge number of movement
 *    events. We support an optional max-event cap (oldest evicted) so a runaway
 *    recording can't exhaust RAM. Default is uncapped (0) for short debug
 *    sessions; callers that stream to disk can raise it as a safety valve.
 *  - Serialization is a simple append-only binary format: a fixed header
 *    (magic + version + event count) followed by packed event records. This is
 *    intentionally minimal — no third-party dependency — and version-tagged so a
 *    future format change can be detected and rejected rather than misread.
 *
 * Replay model: Replay() returns the recorded events in order with their
 * original relative timing, so a caller can either drive the live system in
 * real time (sleeping between events) or process them as fast as possible for
 * analysis/testing. This class does not itself sleep — timing is the caller's
 * concern, which keeps Replay() deterministic and testable.
 */
class SessionRecorder {
public:
    // One recorded event: a snapshot of the relevant Packet fields plus the
    // time offset (in seconds) from session start.
    struct Event {
        double timeOffsetSec;   // seconds since recording start
        unsigned long long senderId;
        unsigned int groupId;
        unsigned int sequenceNumber;
        int type;               // NetMuxPacketType as int (avoid header dep)
        int x;
        int y;
        int button;
        bool down;
        bool isSelecting;
        int selectionStartX;
        int selectionStartY;
        int wheelDelta;
        bool isHorizontalWheel;
        float dpiScale;
    };

    // maxEvents = 0 means uncapped. Otherwise the oldest events are evicted
    // once the cap is exceeded (bounded memory for long recordings).
    explicit SessionRecorder(size_t maxEvents = 0);

    // Mark the recording start (t=0). Clears any previous recording.
    void Start();

    // Stop recording. Further Record() calls are ignored until Start() again.
    void Stop();

    bool IsRecording() const { return m_recording; }

    // Record a single event with its timestamp relative to session start.
    // Ignored (returns false) if not currently recording. timeOffsetSec is
    // supplied by the caller (typically derived from its own clock) so this
    // class stays free of wall-clock dependencies.
    bool Record(const Event& ev);

    // Replay the recorded events in order (oldest first). The caller controls
    // timing (this method does not sleep), keeping it deterministic/testable.
    std::vector<Event> Replay() const;

    // Serialize the recording to a binary buffer (header + packed events).
    std::vector<uint8_t> Save() const;

    // Deserialize a recording previously produced by Save(). Clears the current
    // recording on success. Returns false (leaving state cleared) on a bad
    // magic number, unsupported version, or truncated payload — never a partial
    // misread.
    bool Load(const std::vector<uint8_t>& data);

    size_t Size() const { return m_events.size(); }
    bool Empty() const { return m_events.empty(); }
    void Clear() { m_events.clear(); }

    // Total recorded span in seconds (last event time - first event time).
    double Duration() const;

private:
    std::vector<Event> m_events;
    size_t m_maxEvents;
    bool m_recording;

    // File format constants. Bump kFormatVersion on any layout change.
    static constexpr uint32_t kMagic = 0x4E585245;   // "NXRE" (NetMux Replay)
    static constexpr uint32_t kFormatVersion = 1;
};
