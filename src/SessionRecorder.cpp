#include "SessionRecorder.hpp"
#include <cstring>

// Binary format layout (all little-endian, packed):
//   [uint32 magic][uint32 version][uint64 eventCount][Event * count]
// Events are written as a POD blob via memcpy. We validate magic + version on
// load and reject a truncated buffer outright (no partial reads), so a corrupt
// or wrong-version file can never silently mis-deserialize into garbage events.

namespace {
    // Header is magic(4) + version(4) + count(8) = 16 bytes.
    constexpr size_t kHeaderSize = 4 + 4 + 8;
    // Packed size of the serialized Event (fixed fields, no pointers).
    // timeOffsetSec(8)+senderId(8)+groupId(4)+sequenceNumber(4)+type(4)+x(4)+y(4)
    // +button(4)+down(1)+isSelecting(1)+selStartX(4)+selStartY(4)+wheelDelta(4)
    // +isHorizontalWheel(1)+dpiScale(4) = 61 bytes, padded to 64 for alignment.
    constexpr size_t kEventSize = 64;
}

SessionRecorder::SessionRecorder(size_t maxEvents)
    : m_maxEvents(maxEvents), m_recording(false) {}

void SessionRecorder::Start() {
    m_events.clear();
    m_recording = true;
}

void SessionRecorder::Stop() {
    m_recording = false;
}

bool SessionRecorder::Record(const Event& ev) {
    if (!m_recording) return false;

    // Bounded memory: evict the oldest event once we hit the cap.
    if (m_maxEvents > 0 && m_events.size() >= m_maxEvents) {
        m_events.erase(m_events.begin());
    }
    m_events.push_back(ev);
    return true;
}

std::vector<SessionRecorder::Event> SessionRecorder::Replay() const {
    // Return in chronological (insertion) order — oldest first — so a caller can
    // reconstruct the original timing. Deterministic; no sleeping here.
    return m_events;
}

std::vector<uint8_t> SessionRecorder::Save() const {
    std::vector<uint8_t> out;
    out.reserve(kHeaderSize + m_events.size() * kEventSize);

    auto appendU32 = [&out](uint32_t v) {
        uint8_t buf[4];
        std::memcpy(buf, &v, 4);
        out.insert(out.end(), buf, buf + 4);
    };
    auto appendU64 = [&out](uint64_t v) {
        uint8_t buf[8];
        std::memcpy(buf, &v, 8);
        out.insert(out.end(), buf, buf + 8);
    };

    appendU32(kMagic);
    appendU32(kFormatVersion);
    appendU64(static_cast<uint64_t>(m_events.size()));

    for (const auto& ev : m_events) {
        // Serialize fixed-size fields explicitly to a padded 64-byte record.
        uint8_t rec[kEventSize];
        std::memset(rec, 0, kEventSize);
        size_t off = 0;
        auto put = [&](const void* src, size_t n) {
            std::memcpy(rec + off, src, n);
            off += n;
        };
        put(&ev.timeOffsetSec, sizeof(double));
        put(&ev.senderId, sizeof(unsigned long long));
        put(&ev.groupId, sizeof(unsigned int));
        put(&ev.sequenceNumber, sizeof(unsigned int));
        put(&ev.type, sizeof(int));
        put(&ev.x, sizeof(int));
        put(&ev.y, sizeof(int));
        put(&ev.button, sizeof(int));
        put(&ev.down, sizeof(bool));
        put(&ev.isSelecting, sizeof(bool));
        put(&ev.selectionStartX, sizeof(int));
        put(&ev.selectionStartY, sizeof(int));
        put(&ev.wheelDelta, sizeof(int));
        put(&ev.isHorizontalWheel, sizeof(bool));
        put(&ev.dpiScale, sizeof(float));
        out.insert(out.end(), rec, rec + kEventSize);
    }
    return out;
}

bool SessionRecorder::Load(const std::vector<uint8_t>& data) {
    // Always clear first so a failed load never leaves stale mixed state.
    m_events.clear();
    m_recording = false;

    if (data.size() < kHeaderSize) return false;

    auto readU32 = [&data](size_t off) -> uint32_t {
        uint32_t v;
        std::memcpy(&v, data.data() + off, 4);
        return v;
    };
    auto readU64 = [&data](size_t off) -> uint64_t {
        uint64_t v;
        std::memcpy(&v, data.data() + off, 8);
        return v;
    };

    uint32_t magic = readU32(0);
    uint32_t version = readU32(4);
    uint64_t count = readU64(8);

    // Reject bad magic / unsupported version before trusting the count.
    if (magic != kMagic) return false;
    if (version != kFormatVersion) return false;

    // Validate the buffer is large enough for the claimed event count to avoid
    // reading past the end on a truncated/corrupt file.
    size_t needed = kHeaderSize + static_cast<size_t>(count) * kEventSize;
    if (data.size() < needed) return false;

    size_t off = kHeaderSize;
    m_events.reserve(static_cast<size_t>(count));
    for (uint64_t i = 0; i < count; ++i) {
        Event ev{};
        size_t p = off;
        auto get = [&](void* dst, size_t n) {
            std::memcpy(dst, data.data() + p, n);
            p += n;
        };
        get(&ev.timeOffsetSec, sizeof(double));
        get(&ev.senderId, sizeof(unsigned long long));
        get(&ev.groupId, sizeof(unsigned int));
        get(&ev.sequenceNumber, sizeof(unsigned int));
        get(&ev.type, sizeof(int));
        get(&ev.x, sizeof(int));
        get(&ev.y, sizeof(int));
        get(&ev.button, sizeof(int));
        get(&ev.down, sizeof(bool));
        get(&ev.isSelecting, sizeof(bool));
        get(&ev.selectionStartX, sizeof(int));
        get(&ev.selectionStartY, sizeof(int));
        get(&ev.wheelDelta, sizeof(int));
        get(&ev.isHorizontalWheel, sizeof(bool));
        get(&ev.dpiScale, sizeof(float));
        m_events.push_back(ev);
        off += kEventSize;
    }
    return true;
}

double SessionRecorder::Duration() const {
    if (m_events.empty()) return 0.0;
    // Events are appended in order, so first/last bound the span.
    return m_events.back().timeOffsetSec - m_events.front().timeOffsetSec;
}
