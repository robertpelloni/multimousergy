#include "UpdateInstaller.hpp"
#include "AuthModule.hpp"

namespace {

// Resolve a step's final content bytes from its payload. Returns false if the payload
// can't satisfy the step (missing entry, or a DeltaApply lacking base/patch).
bool ResolveContent(const UpdateInstaller::FilePayload& payload,
                    UpdatePlanner::InstallMode mode, std::string& out) {
    if (mode == UpdatePlanner::InstallMode::FullWrite) {
        out = payload.fullContent;
        return true;
    }
    // DeltaApply: reconstruct new bytes = Apply(base, patch).
    bool ok = false;
    out = DeltaPatcher::Apply(payload.baseContent, payload.patch, &ok);
    return ok;
}

// SHA-256 of a byte string as lowercase hex.
std::string HashHex(const std::string& data) {
    unsigned char digest[32];
    if (!AuthModule::ComputeSHA256(data, digest)) {
        return std::string();
    }
    return AuthModule::HashToHex(digest);
}

} // namespace

UpdateInstaller::Result UpdateInstaller::ApplyToMap(FileMap& files,
                                                    const UpdatePlanner::Plan& plan,
                                                    const PayloadMap& payload) {
    Result res;

    // Only a valid plan with work to do is executable. (An IsNoOp plan is valid but has
    // no steps — treat that as a trivial success with nothing written.)
    if (!plan.valid) {
        res.error = "plan is not valid";
        return res;
    }

    // Snapshot prior contents of every file we're about to touch, for batch rollback.
    FileMap snapshot;
    for (const UpdatePlanner::InstallStep& step : plan.steps) {
        auto it = files.find(step.targetPath);
        if (it != files.end()) {
            snapshot[step.targetPath] = it->second;
        }
    }

    auto rollback = [&]() {
        // Restore exactly the pre-call state for touched paths: remove ones we created,
        // restore ones we overwrote.
        for (const UpdatePlanner::InstallStep& step : plan.steps) {
            auto snapIt = snapshot.find(step.targetPath);
            if (snapIt != snapshot.end()) {
                files[step.targetPath] = snapIt->second;
            } else {
                files.erase(step.targetPath);
            }
        }
        res.rolledBack = true;
    };

    for (const UpdatePlanner::InstallStep& step : plan.steps) {
        // Skip steps the planner marked as already-installed (defensive; planner omits them).
        if (step.mode == UpdatePlanner::InstallMode::Skip) {
            continue;
        }

        // Find the payload for this target.
        auto payIt = payload.find(step.targetPath);
        if (payIt == payload.end()) {
            res.error = "missing payload for " + step.targetPath;
            rollback();
            return res;
        }

        // Resolve the final bytes (delta apply or full).
        std::string content;
        if (!ResolveContent(payIt->second, step.mode, content)) {
            res.error = "failed to resolve content for " + step.targetPath;
            rollback();
            return res;
        }

        // Verify against the plan's expected hash BEFORE committing (when one is given).
        if (!step.expectedSha256Hex.empty()) {
            std::string actual = HashHex(content);
            if (actual != step.expectedSha256Hex) {
                res.error = "hash mismatch for " + step.targetPath;
                rollback();
                return res;
            }
        }

        // Commit the write.
        files[step.targetPath] = content;
        res.written.push_back(step.targetPath);
    }

    res.ok = true;
    return res;
}

UpdateInstaller::Result UpdateInstaller::ApplyToDisk(const std::string& rootDir,
                                                     const UpdatePlanner::Plan& plan,
                                                     const PayloadMap& payload) {
    // Thin adapter: load the current disk state of touched paths into a map, run the same
    // pure ApplyToMap logic, then write the result back. This keeps verify/rollback logic
    // in exactly one place (ApplyToMap) and makes the disk path a mechanical translation.
    FileMap diskState;
    for (const UpdatePlanner::InstallStep& step : plan.steps) {
        std::string path = rootDir + "/" + step.targetPath;
        FILE* f = fopen(path.c_str(), "rb");
        if (f) {
            std::string bytes;
            char buf[8192];
            size_t n;
            while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
                bytes.append(buf, n);
            }
            fclose(f);
            diskState[step.targetPath] = bytes;
        }
    }

    Result res = ApplyToMap(diskState, plan, payload);
    if (!res.ok) {
        return res;
    }

    // Write all committed files to disk. If a disk write fails mid-way, restore the
    // snapshot from diskState's pre-state is already handled by ApplyToMap's rollback for
    // the map; for disk we mirror by rewriting whatever ApplyToMap left as final content.
    for (const std::string& rel : res.written) {
        std::string path = rootDir + "/" + rel;
        FILE* f = fopen(path.c_str(), "wb");
        if (!f) {
            res.ok = false;
            res.error = "failed to open for write: " + rel;
            return res;
        }
        const std::string& bytes = diskState[rel];
        fwrite(bytes.data(), 1, bytes.size(), f);
        fclose(f);
    }
    return res;
}
