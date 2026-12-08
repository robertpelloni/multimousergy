#include "DragDropTransfer.hpp"
#include "FileTransferEngine.hpp"

bool DragDropTransfer::PlanTransfer(const DragDropSession& session, TransferRequest& out) {
    // Only a fully-resolved Dropped session can become a transfer. Dragging/Hovering
    // are still in flight; Cancelled/Idle are not transfers at all.
    if (session.CurrentState() != DragDropSession::State::Dropped) {
        return false;
    }
    if (session.TargetPeerId() == 0) {
        return false;
    }
    if (session.FileCount() == 0) {
        return false;
    }

    TransferRequest req;
    req.targetPeerId = session.TargetPeerId();
    for (const DragDropSession::FileItem& f : session.Files()) {
        // A blank source path can't be read; reject the whole plan rather than queue
        // a transfer that will fail mid-stream.
        if (f.sourcePath.empty()) {
            return false;
        }
        req.sourcePaths.push_back(f.sourcePath);
    }

    out = req;
    return true;
}

bool DragDropTransfer::Execute(FileTransferEngine& engine, const DragDropSession& session,
                               std::vector<unsigned long long>& outTransferIds) {
    TransferRequest req;
    if (!PlanTransfer(session, req)) {
        return false;
    }
    // FileTransferEngine owns framing + integrity; we only hand it the resolved batch.
    return engine.StartBatchTransfer(req.sourcePaths, req.targetPeerId, outTransferIds);
}
