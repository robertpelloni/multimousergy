#pragma once
// WhiteboardSync - wire codec for Whiteboard strokes.
//
// Why: Whiteboard is deliberately transport-agnostic (it exposes ExportStrokes() /
// ApplyRemoteStroke() but no networking). This codec is the missing bridge that lets a
// transport broadcast a stroke to peers: it packs a Whiteboard::Stroke into a compact
// byte buffer (the Packet::payload) and decodes it back on the receiving side. Keeping it
// a separate pure codec (rather than baking serialization into Whiteboard or the network
// layer) means the byte layout is unit-testable in isolation and the network code stays
// ignorant of drawing semantics - the same separation the other sync models use.
//
// Wire layout (little-endian, fixed-width for deterministic cross-platform encode/decode):
//   u64  id            - source stroke id (kept for undo/redo identity across peers)
//   u64  authorPeerId  - which peer drew it
//   u8   r, u8 g, u8 b - stroke color (3 bytes; style carries no alpha)
//   f32  width         - stroke width in logical pixels
//   u32  pointCount    - number of following points (bounded on decode to avoid OOM)
//   pointCount * { f32 x, f32 y }
//
// Decode is defensive: it validates the buffer length against the declared pointCount and
// refuses truncated/oversized payloads rather than reading out of bounds or allocating a
// wildly large vector (mirrors PacketSerializer's validate-before-read posture).

#include "Whiteboard.hpp"
#include <cstdint>
#include <vector>

namespace NetMux {

// Maximum points accepted when decoding. Guards against a hostile/corrupt pointCount that
// would otherwise request an enormous allocation. Real strokes are far smaller; this only
// caps the decode, not what a client may legitimately draw locally.
constexpr size_t kWhiteboardMaxStrokePoints = 4096;

// Packs a stroke into a self-describing byte buffer for the wire. Returns an empty vector
// only if the stroke is structurally impossible to encode (currently always encodable).
std::vector<uint8_t> EncodeStroke(const Whiteboard::Stroke& stroke);

// Decodes a buffer produced by EncodeStroke into `out`. Returns false (leaving `out`
// untouched) if the buffer is truncated, declares an oversized point count, or has
// trailing garbage that does not match its own length. Never reads past `size`.
bool DecodeStroke(const uint8_t* data, size_t size, Whiteboard::Stroke& out);

} // namespace NetMux
