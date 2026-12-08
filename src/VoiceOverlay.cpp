#include "VoiceOverlay.hpp"

// ===========================================================================
// AudioRingBuffer
// ===========================================================================

AudioRingBuffer::AudioRingBuffer(size_t capacitySamples)
    : m_buf(capacitySamples > 0 ? capacitySamples : 1, 0),
      m_capacity(m_buf.size()) {}

size_t AudioRingBuffer::Write(const int16_t* samples, size_t count) {
    if (samples == nullptr || count == 0) return 0;

    // If the write is larger than the whole ring, only the LAST `m_capacity` samples can
    // possibly survive (they overwrite everything older). Count the discarded prefix as
    // dropped and keep the tail so the most recent audio is preserved.
    size_t writeCount = count;
    size_t offset = 0;
    if (count > m_capacity) {
        size_t overflow = count - m_capacity;
        m_dropped += overflow;
        offset = overflow;
        writeCount = m_capacity;
    }

    // If what remains still doesn't fit, overwrite the oldest to make room (recency wins).
    size_t need = writeCount;
    if (need > FreeSpace()) {
        size_t mustDrop = need - FreeSpace();
        m_head = (m_head + mustDrop) % m_capacity;
        m_count -= mustDrop;
        m_dropped += mustDrop;
    }

    // Copy in one or two segments (ring wrap).
    size_t tail = (m_head + m_count) % m_capacity;
    for (size_t i = 0; i < writeCount; ++i) {
        m_buf[tail] = samples[offset + i];
        tail = (tail + 1) % m_capacity;
    }
    m_count += writeCount;
    return writeCount;
}

size_t AudioRingBuffer::Read(int16_t* out, size_t count) {
    if (out == nullptr || count == 0) return 0;
    size_t n = count < m_count ? count : m_count;
    for (size_t i = 0; i < n; ++i) {
        out[i] = m_buf[m_head];
        m_head = (m_head + 1) % m_capacity;
    }
    m_count -= n;
    return n;
}

void AudioRingBuffer::Clear() {
    m_head = 0;
    m_count = 0;
    // m_dropped intentionally preserved: it's a lifetime telemetry counter.
}

// ===========================================================================
// VoiceOverlay
// ===========================================================================

bool VoiceOverlay::AddRegion(const FocusRegion& region) {
    if (region.id.empty()) return false;
    if (region.w < 0 || region.h < 0) return false;
    if (GetRegion(region.id) != nullptr) return false;  // ids must be unique
    m_regions.push_back(region);
    return true;
}

bool VoiceOverlay::RemoveRegion(const std::string& id) {
    for (auto it = m_regions.begin(); it != m_regions.end(); ++it) {
        if (it->id == id) {
            m_regions.erase(it);
            // Un-bind any peer that was pointing at the removed region so queries can't
            // return a dangling region id.
            for (auto& kv : m_streams) {
                if (kv.second.focusRegionId == id) kv.second.focusRegionId.clear();
            }
            return true;
        }
    }
    return false;
}

void VoiceOverlay::ClearRegions() {
    m_regions.clear();
    for (auto& kv : m_streams) kv.second.focusRegionId.clear();
}

const VoiceOverlay::FocusRegion* VoiceOverlay::GetRegion(const std::string& id) const {
    for (const auto& r : m_regions) if (r.id == id) return &r;
    return nullptr;
}

const VoiceOverlay::FocusRegion* VoiceOverlay::RegionAt(float x, float y) const {
    // First region containing the point wins (deterministic under overlap).
    for (const auto& r : m_regions) {
        if (x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h) return &r;
    }
    return nullptr;
}

std::string VoiceOverlay::UpdatePeerCursor(uint64_t peerId, float x, float y) {
    const FocusRegion* region = RegionAt(x, y);
    StreamState& s = m_streams[peerId];  // default-constructs if unseen
    s.focusRegionId = region ? region->id : "";
    return s.focusRegionId;
}

void VoiceOverlay::SetStreamActive(uint64_t peerId, bool active) {
    m_streams[peerId].active = active;
}

void VoiceOverlay::SetStreamMuted(uint64_t peerId, bool muted) {
    m_streams[peerId].muted = muted;
}

void VoiceOverlay::SetStreamGain(uint64_t peerId, float gain) {
    m_streams[peerId].gain = gain;
}

void VoiceOverlay::RemoveStream(uint64_t peerId) {
    m_streams.erase(peerId);
}

std::vector<uint64_t> VoiceOverlay::SpeakingInRegion(const std::string& regionId) const {
    std::vector<uint64_t> out;
    for (const auto& kv : m_streams) {
        if (kv.second.focusRegionId == regionId && kv.second.active && !kv.second.muted) {
            out.push_back(kv.first);
        }
    }
    return out;
}

std::string VoiceOverlay::PeerFocusRegion(uint64_t peerId) const {
    auto it = m_streams.find(peerId);
    return it != m_streams.end() ? it->second.focusRegionId : "";
}

const VoiceOverlay::StreamState* VoiceOverlay::GetStream(uint64_t peerId) const {
    auto it = m_streams.find(peerId);
    return it != m_streams.end() ? &it->second : nullptr;
}
