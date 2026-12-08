#include "WhiteboardSync.hpp"
#include <cstring>

namespace NetMux {

// Fixed-width little-endian writers/readers. We memcpy the native little-endian bytes
// directly (all target platforms - Windows x64, Linux x64, macOS arm64 - are little-endian)
// rather than byte-shuffling, which keeps the codec fast and the layout obvious. A
// static_assert below pins the float/int sizes so a surprise platform can't silently
// change the wire format.
static_assert(sizeof(float) == 4, "WhiteboardSync wire format assumes 32-bit float");
static_assert(sizeof(uint32_t) == 4 && sizeof(uint64_t) == 8, "WhiteboardSync assumes fixed-width integers");

// Append a trivially-copyable value to the buffer.
template <typename T>
static void Put(std::vector<uint8_t>& buf, T value) {
    const uint8_t* p = reinterpret_cast<const uint8_t*>(&value);
    buf.insert(buf.end(), p, p + sizeof(T));
}

// Read a trivially-copyable value at `offset`, advancing it. Caller must have validated
// there are at least sizeof(T) bytes remaining; DecodeStroke does that up front.
template <typename T>
static T Get(const uint8_t* data, size_t& offset) {
    T value;
    std::memcpy(&value, data + offset, sizeof(T));
    offset += sizeof(T);
    return value;
}

std::vector<uint8_t> EncodeStroke(const Whiteboard::Stroke& stroke) {
    // Reserve the fixed header plus two floats per point to avoid reallocation churn on
    // long strokes (points can be numerous during fast inking).
    std::vector<uint8_t> buf;
    buf.reserve(8 + 8 + 3 + 4 + 4 + stroke.points.size() * 8);

    Put<uint64_t>(buf, stroke.id);
    Put<uint64_t>(buf, stroke.authorPeerId);
    Put<uint8_t>(buf, stroke.style.r);
    Put<uint8_t>(buf, stroke.style.g);
    Put<uint8_t>(buf, stroke.style.b);
    Put<float>(buf, stroke.style.width);
    Put<uint32_t>(buf, static_cast<uint32_t>(stroke.points.size()));
    for (const auto& pt : stroke.points) {
        Put<float>(buf, pt.x);
        Put<float>(buf, pt.y);
    }
    return buf;
}

bool DecodeStroke(const uint8_t* data, size_t size, Whiteboard::Stroke& out) {
    if (data == nullptr) return false;

    // Fixed header: id(8) + author(8) + rgb(3) + width(4) + pointCount(4) = 27 bytes.
    constexpr size_t kHeader = 8 + 8 + 3 + 4 + 4;
    if (size < kHeader) return false;

    size_t offset = 0;
    Whiteboard::Stroke stroke;
    stroke.id = Get<uint64_t>(data, offset);
    stroke.authorPeerId = Get<uint64_t>(data, offset);
    stroke.style.r = Get<uint8_t>(data, offset);
    stroke.style.g = Get<uint8_t>(data, offset);
    stroke.style.b = Get<uint8_t>(data, offset);
    stroke.style.width = Get<float>(data, offset);
    uint32_t pointCount = Get<uint32_t>(data, offset);

    // Defensive bounds: refuse a corrupt/hostile pointCount instead of allocating blindly.
    if (pointCount > kWhiteboardMaxStrokePoints) return false;

    // The payload must be exactly the header + the declared points - no truncation (would
    // read OOB) and no trailing garbage (would let an attacker smuggle extra bytes).
    const size_t expected = kHeader + static_cast<size_t>(pointCount) * 8;
    if (size != expected) return false;

    stroke.points.reserve(pointCount);
    for (uint32_t i = 0; i < pointCount; ++i) {
        Whiteboard::Point pt;
        pt.x = Get<float>(data, offset);
        pt.y = Get<float>(data, offset);
        stroke.points.push_back(pt);
    }

    out = std::move(stroke);
    return true;
}

} // namespace NetMux
