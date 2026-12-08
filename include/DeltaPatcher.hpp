#pragma once
#include <string>
#include <vector>
#include <cstdint>

/**
 * DeltaPatcher - Block-based binary delta encoding for auto-update / file sync.
 *
 * Why: Auto-update and file sync ship a new build to peers that already have the old
 * one. Resending a multi-megabyte binary when a few kilobytes changed is wasteful on a
 * LAN and painful on a slow link. This computes a compact *patch* describing only the
 * changed regions between an old blob and a new one, and can apply that patch to the
 * old blob to reconstruct the new one byte-for-byte. It pairs with FileTransferEngine
 * (which moves the patch bytes) and AuthModule's SHA-256 (which hashes blocks).
 *
 * Design decisions:
 *  - Block-based (fixed-size) diff rather than a full bsdiff/GDIFF implementation.
 *    Block diffing is simple, deterministic, and easy to reason about — and for the
 *    typical "one file, small edits" case it captures most of the win. A byte-level
 *    algorithm would shrink patches further at much higher complexity; not worth it here.
 *  - A patch is a list of copy-from-old and insert-new operations. This is the classic
 *    delta shape: it round-trips exactly (Apply(old, Diff(old,new)) == new) and is trivial
 *    to serialize for transport (the transport layer owns framing).
 *  - Pure and transport-agnostic: no network, no files, no OS calls. Everything operates
 *    on std::string blobs so it is unit-testable in isolation (same shape as the other
 *    pure models here: ClipboardHistory, CommandPalette, SessionRecorder, Whiteboard).
 *  - Hashing uses AuthModule's SHA-256 so a block match is collision-safe; two blocks are
 *    considered equal only if their full 32-byte digests match.
 */
class DeltaPatcher {
public:
    // A single patch operation.
    //  - COPY: reproduce `length` bytes from `oldOffset` in the old blob.
    //  - INSERT: emit `data` verbatim (bytes not present in the old blob).
    struct Op {
        enum class Kind { Copy, Insert };
        Kind kind = Kind::Insert;
        size_t oldOffset = 0;   // COPY only
        size_t length = 0;      // COPY only
        std::string data;       // INSERT only
    };

    using Patch = std::vector<Op>;

    // Computes the block-based delta that transforms `oldData` into `newData`.
    // blockSize <= 0 falls back to kDefaultBlockSize.
    static Patch Diff(const std::string& oldData, const std::string& newData,
                      size_t blockSize = kDefaultBlockSize);

    // Applies a patch to `oldData`, returning the reconstructed new blob.
    // Returns an empty string (and sets ok=false) if a COPY op reads out of bounds —
    // a corrupt/truncated patch must never silently produce a wrong result.
    static std::string Apply(const std::string& oldData, const Patch& patch,
                             bool* ok = nullptr);

    // Serialized wire form (transport-agnostic; caller frames it). Round-trips exactly
    // with Deserialize for any patch produced by Diff.
    static std::string Serialize(const Patch& patch);
    // Returns an empty patch and sets ok=false on malformed/truncated input.
    static Patch Deserialize(const std::string& blob, bool* ok = nullptr);

    // Convenience: true when applying Diff(old,new) to old reproduces new exactly.
    static bool RoundTrip(const std::string& oldData, const std::string& newData,
                          size_t blockSize = kDefaultBlockSize);

    // Estimated payload size of a patch in bytes (for reporting transfer savings).
    static size_t PatchSize(const Patch& patch);

    static constexpr size_t kDefaultBlockSize = 4096;
};
