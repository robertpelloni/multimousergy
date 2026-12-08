#include "UpdatePlanner.hpp"

UpdatePlanner::Plan UpdatePlanner::BuildPlan(
    const UpdateManifest& manifest,
    const std::map<std::string, std::string>& currentHashes,
    const std::map<std::string, bool>& baseAvailable) {

    Plan plan;
    plan.version = manifest.Version();
    plan.rollbackVersion = manifest.RollbackVersion();

    // An invalid manifest can't be planned; return an empty invalid plan so the
    // installer refuses to act on it.
    if (!manifest.IsValid()) {
        plan.valid = false;
        return plan;
    }
    plan.valid = true;

    for (const UpdateManifest::FileEntry& file : manifest.Files()) {
        // Already at target? (current hash present and matches expected) -> Skip.
        auto curIt = currentHashes.find(file.targetPath);
        const std::string curHash = (curIt != currentHashes.end()) ? curIt->second : std::string();
        if (!file.sha256Hex.empty() && !curHash.empty() && curHash == file.sha256Hex) {
            ++plan.skipped;
            continue;
        }

        InstallStep step;
        step.targetPath = file.targetPath;
        step.expectedSha256Hex = file.sha256Hex;
        step.deltaFrom = file.deltaFrom;

        // Delta only when the entry names a base version AND the caller still holds
        // that base's content. Otherwise fall back to a full write — the updater must
        // always be able to reach the target, never fail for lack of a base.
        auto baseIt = baseAvailable.find(file.targetPath);
        bool haveBase = (baseIt != baseAvailable.end()) && baseIt->second;
        if (!file.deltaFrom.empty() && haveBase) {
            step.mode = InstallMode::DeltaApply;
        } else {
            step.mode = InstallMode::FullWrite;
        }

        plan.steps.push_back(step);
    }
    return plan;
}

bool UpdatePlanner::IsNoOp(const Plan& plan) {
    return plan.valid && plan.steps.empty();
}
