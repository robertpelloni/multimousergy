#pragma once
#include "NetworkManager.hpp"
#include "InputEngine.hpp"
#include "DriverInterface.hpp"
#include "OverlayEngine.hpp"
#include "SyncModule.hpp"
#include "ClipboardModule.hpp"
#include "ClipboardHistory.hpp"
#include "SessionRecorder.hpp"
#include "CommandPalette.hpp"
#include "DragDropSession.hpp"
#include "DragDropTransfer.hpp"
#include "Whiteboard.hpp"
#include "ChunkedReassembler.hpp"
#include "AuthService.hpp"
#include "FileTransferEngine.hpp"
#include "WebRTCManager.hpp"
#include "DesktopCapture.hpp"
#include "SpatialViewport.hpp"
#include "TelemetryServer.hpp"
#include "Timer.hpp"
#include <map>
#include <queue>
#include <mutex>
#include <atomic>

class NetMuxFramework {
public:
    NetMuxFramework();
    ~NetMuxFramework();

    bool Initialize(const AppSettings& settings);
    void Run();
    void Shutdown();

    void SetCursorColor(unsigned char r, unsigned char g, unsigned char b) {
        m_overlay.SetColor(r, g, b);
    }

    void SetCursorScale(float scale) {
        m_overlay.SetScale(scale);
    }

    void SetUseD3D11(bool enable) {
        m_overlay.SetBackend(enable ? OverlayBackend::D3D11 : OverlayBackend::GDI);
    }

    void UpdateSessionMetadata(const std::string& name, unsigned int groupId);

    void EnableBenchmarking(bool enable) { m_benchmarking = enable; }
    SyncModule& GetSyncModule() { return m_sync; }
    InputEngine& GetInputEngine() { return m_input; }
    NetworkManager& GetNetworkManager() { return m_network; }
    FileTransferEngine& GetFileTransferEngine() { return m_fileTransfer; }
    void SetFileTransferDirectory(const std::string& dir) { m_fileTransfer.SetDestinationDirectory(dir); }
    bool IsRunning() const { return m_running; }
    // Returns the current telemetry JSON (same format as stdout). Used by
    // TelemetryServer to serve live dashboard data without duplicating logic.
    std::string GetTelemetryJSON();
    // Returns Prometheus text exposition format (v0.0.4) for GET /metrics.
    // Pulls from the same SyncModule/FileTransferEngine state as GetTelemetryJSON
    // (single source of truth) but renders gauges/counters for scraping rather
    // than re-parsing the JSON. Wired via TelemetryServer::SetMetricsProvider.
    std::string GetPrometheusMetrics();
    bool QueueFileTransfer(const std::string& filePath, unsigned long long targetPeerId = 0);
    bool QueueBatchFileTransfer(const std::vector<std::string>& filePaths, unsigned long long targetPeerId = 0);

#ifdef __linux__
    void* m_xDisplay = nullptr;
#endif

private:
    void ProcessOutgoingPackets();
    void ProcessInteractionQueue();
    void ProcessIncomingPackets();
    void PerformMasterStateSync();
    void PerformSyncCheck();
    void PerformLatencySync();
    void PerformDiscoveryBroadcast();
    void PerformClipboardSync();
    void PerformFileTransfer();
    void PerformPeerCleanup();
    void ProcessStdinCommands();

    bool IsPeerTrusted(unsigned long long peerId, NetMuxPacketType type);

#ifdef __linux__
    void ProcessX11Events();
    unsigned long m_xWindow = 0;
#endif

    NetworkManager m_network;
    InputEngine m_input;
    DriverInterface m_driver;
    OverlayEngine m_overlay;
    SyncModule m_sync;
    FileTransferEngine m_fileTransfer;
    WebRTCManager m_webrtc;
    DesktopCapture m_capture;
    SpatialViewport m_spatialViewport;
    TelemetryServer m_telemetryServer;
#ifdef __linux__
    ClipboardModule m_clipboard{m_xDisplay};
#else
    ClipboardModule m_clipboard;
#endif

    AppSettings m_settings;
    bool m_running;
    // One-shot teardown: the QUIT/tray path sets m_running=false before the
    // main thread reaches Shutdown(), which used to make Shutdown() a silent
    // no-op and left the real teardown to destructor order at exit. The flag
    // below makes the first Shutdown() call perform the ordered teardown
    // (telemetry -> input -> driver -> overlay -> network) exactly once, in
    // every exit path, with later calls (including the destructor) no-ops.
    std::atomic<bool> m_shutdownDone{false};
    bool m_benchmarking = false;
    unsigned long long m_localId;
    unsigned int m_sequenceCounter = 0;

    Timer m_loopTimer;
    Timer m_syncTimer;
    Timer m_renderTimer;
    Timer m_perfTimer;
    double m_lastSyncTime;
    double m_lastPerfLog;
    bool m_overlayDirty;

    struct InteractionEvent {
        unsigned long long peerId;
        int button;
        bool down;
        double timestamp;
        unsigned int groupId;
    };
    std::queue<InteractionEvent> m_interactionQueue;
    std::mutex m_interactionMutex;
    AuthService m_authService;
    std::map<unsigned long long, unsigned int> m_lastSequence;
    std::map<unsigned long long, std::map<unsigned int, double>> m_tcpReplayCache;
    double m_lastClipboardTimestamp = 0;
    // Per-peer chunked-payload reassembly for ClipboardSync (a long paste exceeds one packet).
    // The clear/append/dispatch-on-final framing is consolidated in ChunkedReassembler (shared
    // with the whiteboard stroke path) so it lives in one tested place.
    NetMux::ChunkedReassembler m_clipboardReassembly;
    // Shared clipboard history: accumulates every clipboard snippet that syncs across
    // peers (local sends + remote receives) into a bounded, searchable ring so users can
    // retrieve an earlier copy. Pure model (transport-agnostic); the transport layer owns
    // peer attribution, so this is a session-wide history (ClipboardHistory::ClearPeerEntries
    // is the seam if per-peer tagging is added later).
    ClipboardHistory m_clipboardHistory;
    // Session recorder: captures the outgoing interaction/packet stream while active so
    // a session can be replayed deterministically (debugging + demo videos). Records at
    // the Packet level (the wire format), controlled via the RECORD stdin command.
    SessionRecorder m_sessionRecorder;
    // Command palette: registry of available commands (id + title + category) enabling
    // discoverability (fuzzy Search for a HELP listing) and clean no-arg Dispatch. The
    // arg-taking stdin commands (TRANSFER, RECORD) still parse their args in the switch;
    // the palette handles no-arg commands (HELP, CLEARHISTORY) and powers the listing.
    CommandPalette m_commandPalette;
    // File drag-and-drop: gesture state machine + glue to FileTransferEngine. The
    // Electron UI drives it over the stdin pipe (DRAGSTART/MOVE/DROP commands); a resolved
    // drop queues a real batch transfer via DragDropTransfer::Execute.
    DragDropSession m_dragSession;
    // Collaborative whiteboard: local stroke model + network sync. Strokes drawn locally
    // (WBPOINT/WBEND) are broadcast to peers as WhiteboardStroke packets (chunked via the
    // WhiteboardSync codec) and remote strokes ingested via ApplyRemoteStroke, so all peers
    // share one drawing surface. Transport-agnostic core; this class owns the wiring.
    Whiteboard m_whiteboard;
    // Per-peer reassembly buffer for chunked WhiteboardStroke payloads (a stroke with many
    // points can exceed one packet's payload). Shares the consolidated ChunkedReassembler
    // framing with m_clipboardReassembly.
    NetMux::ChunkedReassembler m_whiteboardReassembly;
    std::map<unsigned long long, std::pair<int, int>> m_lastMasterSyncPos;
};
