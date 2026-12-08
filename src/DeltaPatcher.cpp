#include "DeltaPatcher.hpp"
#include "AuthModule.hpp"
#include <map>

namespace {

// 32-byte SHA-256 digest of a block, as a hex string (map-friendly key).
std::string HashBlock(const std::string& block) {
    unsigned char digest[32];
    if (!AuthModule::ComputeSHA256(block, digest)) {
        return std::string();
    }
    return AuthModule::HashToHex(digest);
}

} // namespace

DeltaPatcher::Patch DeltaPatcher::Diff(const std::string& oldData,
                                       const std::string& newData,
                                       size_t blockSize) {
    if (blockSize == 0) {
        blockSize = kDefaultBlockSize;
    }

    Patch patch;

    // Index the old blob's blocks by digest -> list of offsets (a digest may repeat).
    std::map<std::string, std::vector<size_t>> oldIndex;
    for (size_t off = 0; off + blockSize <= oldData.size(); off += blockSize) {
        oldIndex[HashBlock(oldData.substr(off, blockSize))].push_back(off);
    }

    // Walk the new blob block by block, emitting COPY when a block matches old,
    // otherwise accumulating bytes into a pending INSERT run.
    std::string pendingInsert;
    auto flushInsert = [&]() {
        if (!pendingInsert.empty()) {
            Op op;
            op.kind = Op::Kind::Insert;
            op.data = pendingInsert;
            patch.push_back(op);
            pendingInsert.clear();
        }
    };

    size_t pos = 0;
    while (pos < newData.size()) {
        size_t len = std::min(blockSize, newData.size() - pos);
        bool matched = false;

        if (len == blockSize) {
            std::string digest = HashBlock(newData.substr(pos, blockSize));
            auto it = oldIndex.find(digest);
            if (it != oldIndex.end()) {
                // Use the first old offset for this digest; verify bytes actually
                // match (SHA-256 collision-safe, but be exact anyway).
                size_t oldOff = it->second.front();
                if (oldData.compare(oldOff, blockSize, newData, pos, blockSize) == 0) {
                    flushInsert();
                    Op op;
                    op.kind = Op::Kind::Copy;
                    op.oldOffset = oldOff;
                    op.length = blockSize;
                    patch.push_back(op);
                    pos += blockSize;
                    matched = true;
                }
            }
        }

        if (!matched) {
            // Emit one byte into the pending insert and advance (fine-grained so a
            // short tail near a match still gets picked up by the next block scan).
            pendingInsert.push_back(newData[pos]);
            ++pos;
        }
    }
    flushInsert();

    return patch;
}

std::string DeltaPatcher::Apply(const std::string& oldData, const Patch& patch, bool* ok) {
    std::string out;
    if (ok) {
        *ok = true;
    }

    for (const Op& op : patch) {
        if (op.kind == Op::Kind::Copy) {
            // Bounds-check: a corrupt patch must not read garbage or crash.
            if (op.oldOffset > oldData.size() ||
                op.length > oldData.size() - op.oldOffset) {
                if (ok) {
                    *ok = false;
                }
                return std::string();
            }
            out.append(oldData, op.oldOffset, op.length);
        } else {
            out.append(op.data);
        }
    }
    return out;
}

std::string DeltaPatcher::Serialize(const Patch& patch) {
    // Simple length-prefixed binary framing. Not tied to any transport.
    std::string blob;
    auto putSize = [&](size_t v) {
        for (int i = 7; i >= 0; --i) {
            blob.push_back((char)((v >> (i * 8)) & 0xFF));
        }
    };

    putSize(patch.size());
    for (const Op& op : patch) {
        blob.push_back(op.kind == Op::Kind::Copy ? 'C' : 'I');
        putSize(op.oldOffset);
        putSize(op.length);
        putSize(op.data.size());
        blob.append(op.data);
    }
    return blob;
}

DeltaPatcher::Patch DeltaPatcher::Deserialize(const std::string& blob, bool* ok) {
    Patch patch;
    if (ok) {
        *ok = true;
    }

    size_t pos = 0;
    auto getSize = [&](size_t& out) -> bool {
        if (pos + 8 > blob.size()) {
            return false;
        }
        size_t v = 0;
        for (int i = 0; i < 8; ++i) {
            v = (v << 8) | (unsigned char)blob[pos + i];
        }
        pos += 8;
        out = v;
        return true;
    };

    size_t count = 0;
    if (!getSize(count)) {
        if (ok) *ok = false;
        return patch;
    }

    for (size_t i = 0; i < count; ++i) {
        if (pos >= blob.size()) {
            if (ok) *ok = false;
            return patch;
        }
        char tag = blob[pos++];
        Op op;
        if (tag == 'C') {
            op.kind = Op::Kind::Copy;
        } else if (tag == 'I') {
            op.kind = Op::Kind::Insert;
        } else {
            if (ok) *ok = false;
            return patch;
        }

        size_t oldOff = 0, length = 0, dataLen = 0;
        if (!getSize(oldOff) || !getSize(length) || !getSize(dataLen)) {
            if (ok) *ok = false;
            return patch;
        }
        if (pos + dataLen > blob.size()) {
            if (ok) *ok = false;
            return patch;
        }
        op.oldOffset = oldOff;
        op.length = length;
        op.data.assign(blob, pos, dataLen);
        pos += dataLen;
        patch.push_back(op);
    }
    return patch;
}

bool DeltaPatcher::RoundTrip(const std::string& oldData, const std::string& newData,
                             size_t blockSize) {
    Patch p = Diff(oldData, newData, blockSize);
    bool ok = false;
    std::string rebuilt = Apply(oldData, p, &ok);
    return ok && rebuilt == newData;
}

size_t DeltaPatcher::PatchSize(const Patch& patch) {
    size_t total = 0;
    for (const Op& op : patch) {
        if (op.kind == Op::Kind::Insert) {
            total += op.data.size();
        }
        // COPY ops contribute a fixed header cost (offset+length), not payload bytes.
        total += 16;
    }
    return total;
}
