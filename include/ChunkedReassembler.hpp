#pragma once
// ChunkedReassembler - reassemble chunked packet payloads into complete messages, per peer.
//
// Why: the clipboard-sync and whiteboard-stroke receive paths each hand-rolled the identical
// clear-on-first-chunk / append / dispatch-on-final-chunk logic, one copy literally commented
// "Mirrors the ClipboardSync chunk-reassembly path". That duplication is exactly where a subtle
// bug (off-by-one on totalChunks, a forgotten clear, a stale buffer bleeding into the next
// message) could hide in one copy but not the other. Consolidating it gives one place to get the
// framing right and lets the logic be unit-tested without a network, packet, or OS hook
// (Section 5: combine redundant code paths aggressively).
//
// Scope: this covers the *sequential append* framing (chunks arrive in order and are concatenated).
// FileTransferEngine deliberately uses a different *offset-based* scheme (random-access writes at
// chunkIndex*CHUNK_SIZE into a pre-sized buffer) and is intentionally NOT forced into this class -
// over-abstracting two genuinely different framing models would hurt clarity, not help it.
//
// Design decisions:
//  - Transport-agnostic and pure: no sockets, no NetMuxPacket dependency. It takes raw bytes plus
//    (chunkIndex, totalChunks) and a completion callback, so it is testable in isolation and any
//    packet/transport layer can drive it.
//  - The completion handler fires exactly once, on the final chunk (chunkIndex == totalChunks-1),
//    with the fully reassembled bytes; the per-peer buffer is cleared right after, so a peer's
//    next message always starts clean (no bleed-through between messages).
//  - Defensive framing: a zero/negative totalChunks or a null/zero-size chunk is handled without
//    corrupting state, because packet fields can arrive malformed or desynced from a hostile or
//    buggy peer. The caller is responsible for clamping a packet's declared payloadSize against
//    its real fixed buffer before calling Feed (that bound is packet-structure-specific).
#include <cstdint>
#include <cstddef>
#include <functional>
#include <map>
#include <vector>

namespace NetMux {

class ChunkedReassembler {
public:
    // Invoked with the complete message bytes when the final chunk lands.
    using CompleteHandler = std::function<void(const std::vector<uint8_t>&)>;

    // Feed one chunk of a (possibly multi-chunk) message from `peerId`. `data`/`size` is this
    // chunk's payload (already bounds-clamped by the caller). Fires `handler` once when the
    // message completes. Returns true if a message completed on this call.
    bool Feed(unsigned long long peerId, int chunkIndex, int totalChunks,
              const uint8_t* data, int size, const CompleteHandler& handler);

    // Drop a peer's in-progress buffer (e.g. on disconnect/timeout) so a half-received message
    // can't be completed by a later, unrelated chunk.
    void Clear(unsigned long long peerId);

    // Number of peers with a partial message in flight (for telemetry/diagnostics).
    size_t PendingPeers() const;

private:
    std::map<unsigned long long, std::vector<uint8_t>> m_buffers;
};

} // namespace NetMux
