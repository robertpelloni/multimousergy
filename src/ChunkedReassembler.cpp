#include "ChunkedReassembler.hpp"

namespace NetMux {

bool ChunkedReassembler::Feed(unsigned long long peerId, int chunkIndex, int totalChunks,
                              const uint8_t* data, int size, const CompleteHandler& handler) {
    // Defensive framing (see header): a malformed/desynced packet can carry a non-positive
    // totalChunks or a null/zero-size payload. Handle those without corrupting the buffer rather
    // than trusting the fields blindly.
    if (totalChunks <= 0) {
        // No coherent message framing; drop any partial state so it can't be mis-completed later.
        m_buffers.erase(peerId);
        return false;
    }

    std::vector<uint8_t>& buffer = m_buffers[peerId];

    // Chunk 0 always starts a fresh message, even if a previous message from this peer was
    // abandoned mid-flight (defensive: never append a new message onto stale bytes).
    if (chunkIndex == 0) buffer.clear();

    // Append this chunk's payload (skip null/empty so we never deref a bad pointer).
    if (data != nullptr && size > 0) {
        buffer.insert(buffer.end(), data, data + size);
    }

    // Final chunk: dispatch the complete message, then reset so the next message starts clean.
    if (chunkIndex == totalChunks - 1) {
        if (handler) handler(buffer);
        buffer.clear();
        return true;
    }
    return false;
}

void ChunkedReassembler::Clear(unsigned long long peerId) {
    m_buffers.erase(peerId);
}

size_t ChunkedReassembler::PendingPeers() const {
    return m_buffers.size();
}

} // namespace NetMux
