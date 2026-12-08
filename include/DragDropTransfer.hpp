#pragma once
#include <string>
#include <vector>
#include "DragDropSession.hpp"

// Forward declaration keeps this header free of FileTransferEngine's Packet/OS surface;
// the .cpp includes the real type. Lets the routing logic be unit-tested without pulling
// in the transfer engine's dependencies.
class FileTransferEngine;

/**
 * DragDropTransfer - Glues a resolved DragDropSession drop to FileTransferEngine.
 *
 * Why: DragDropSession models the *gesture* (drag -> hover -> drop) but on its own a
 * "Dropped" state is inert — nothing turns it into bytes moving to the peer. This is
 * the connective tissue: it takes a dropped session and queues the actual batch transfer
 * through FileTransferEngine. Without it the drag-and-drop feature is a well-tested state
 * machine that never ships a file.
 *
 * Design decisions:
 *  - Split into a pure routing decision (PlanTransfer) and a side-effecting execute
 *    (Execute). PlanTransfer is unit-testable in isolation: it validates the session is
 *    really Dropped (not Dragging/Cancelled), extracts the source paths, and names the
 *    target peer. Execute just forwards that plan to FileTransferEngine::StartBatchTransfer.
 *  - The plan carries the target peer id and the ordered source paths so the transport
 *    layer can attribute the transfer; the transfer engine owns framing/integrity.
 *  - Transport-agnostic: no socket code here. FileTransferEngine moves bytes; this only
 *    decides *what* to hand it and *where* it goes.
 */
class DragDropTransfer {
public:
    // The resolved request: what to send, to whom.
    struct TransferRequest {
        unsigned long long targetPeerId = 0;
        std::vector<std::string> sourcePaths;
    };

    // Pure: turns a Dropped session into a transfer request.
    // Returns false (and leaves `out` untouched) unless the session is Dropped with a
    // real target peer and at least one non-empty path.
    static bool PlanTransfer(const DragDropSession& session, TransferRequest& out);

    // Side-effecting: queues the batch transfer on the engine. Returns false if the
    // plan is invalid or the engine rejects it. outTransferIds receives the engine's ids.
    static bool Execute(FileTransferEngine& engine, const DragDropSession& session,
                        std::vector<unsigned long long>& outTransferIds);
};
