#include "DragDropSession.hpp"

bool DragDropSession::BeginDrag(const std::vector<FileItem>& files) {
    // Reject empty drags, drags with a blank path, or a second drag while one is live.
    if (m_state == State::Dragging || m_state == State::Hovering) {
        return false;
    }
    if (files.empty()) {
        return false;
    }
    for (const FileItem& f : files) {
        if (f.sourcePath.empty()) {
            return false;
        }
    }

    m_files = files;
    m_targetPeerId = 0;
    m_state = State::Dragging;
    return true;
}

void DragDropSession::Move(int normX, int normY, unsigned long long targetPeerId) {
    // Only meaningful during an active drag; ignore stray moves when Idle/resolved.
    if (!IsActive()) {
        return;
    }
    m_x = normX;
    m_y = normY;

    // Over a real peer -> Hovering; over empty space (0) -> Dragging.
    if (targetPeerId != 0) {
        m_targetPeerId = targetPeerId;
        m_state = State::Hovering;
    } else {
        m_targetPeerId = 0;
        m_state = State::Dragging;
    }
}

bool DragDropSession::Drop() {
    // A drop is only valid while hovering a real peer and carrying at least one file.
    // Dropping on empty space, or with nothing to send, is rejected and leaves the
    // session in its current state (that gesture is not a transfer).
    if (m_state != State::Hovering) {
        return false;
    }
    if (m_targetPeerId == 0 || m_files.empty()) {
        return false;
    }
    m_state = State::Dropped;
    return true;
}

bool DragDropSession::Cancel() {
    // Can abort only from an active drag; already-resolved/Idle sessions can't cancel.
    if (!IsActive()) {
        return false;
    }
    m_state = State::Cancelled;
    return true;
}

void DragDropSession::Reset() {
    // Returns a resolved session to Idle for reuse. Safe to call from Idle too.
    m_state = State::Idle;
    m_files.clear();
    m_targetPeerId = 0;
    m_x = 0;
    m_y = 0;
}
