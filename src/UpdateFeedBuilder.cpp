#include "UpdateFeedBuilder.hpp"
#include "DeltaPatcher.hpp"   // Diff/Serialize for delta artifacts (impl-only dependency)
#include "AuthModule.hpp"     // ComputeSHA256/HashToHex for the verify-before-commit hash
#include <map>                // std::map for path de-duplication (impl-only)

std::string UpdateFeedBuilder::Sha256Hex(const std::string& data) {
    unsigned char digest[32];
    AuthModule::ComputeSHA256(data, digest);
    return AuthModule::HashToHex(digest);
}

UpdateFeedBuilder::Feed UpdateFeedBuilder::Build(const std::string& newVersion,
                                                const std::string& oldVersion,
                                                const std::vector<FeedFile>& files) {
    Feed feed;
    feed.manifest.SetVersion(newVersion);
    feed.manifest.SetRollbackVersion(oldVersion);

    // De-duplicate by targetPath keeping the LAST occurrence (a build should never ship two
    // versions of one path, but if it does the last write wins, matching a real file map).
    std::map<std::string, const FeedFile*> byPath;
    for (const auto& f : files) {
        if (f.targetPath.empty()) continue;  // manifest validation rejects blank paths anyway
        byPath[f.targetPath] = &f;
    }

    for (const auto& kv : byPath) {
        const FeedFile& f = *kv.second;

        FeedArtifact art;
        art.targetPath = f.targetPath;
        art.sha256Hex = Sha256Hex(f.newContent);   // hash of the NEW content = verify target
        art.fullSize = f.newContent.size();

        // Delta only when we genuinely hold the previous copy AND the version to diff against;
        // otherwise ship full. A delta with no base would be unreconstructable on the client.
        const bool canDelta = f.hasOld && !oldVersion.empty();
        if (canDelta) {
            DeltaPatcher::Patch patch = DeltaPatcher::Diff(f.oldContent, f.newContent, 64);
            art.bytes = DeltaPatcher::Serialize(patch);
            art.isDelta = true;
            art.deltaFrom = oldVersion;
        } else {
            art.bytes = f.newContent;
            art.isDelta = false;
            art.deltaFrom.clear();
        }

        // The manifest entry records the same hash + deltaFrom so UpdatePlanner can decide
        // FullWrite vs DeltaApply and UpdateInstaller can verify before committing.
        UpdateManifest::FileEntry entry;
        entry.targetPath = f.targetPath;
        entry.sha256Hex = art.sha256Hex;
        entry.deltaFrom = art.deltaFrom;
        feed.manifest.AddFile(entry);

        feed.artifacts.push_back(std::move(art));
    }

    return feed;
}
