#include "NetMuxFramework.hpp"
#include "WhiteboardSync.hpp"
#include "AuthModule.hpp"
#include "Logger.hpp"

#ifdef __linux__
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#endif
#include <iostream>
#include <cmath>
#include <algorithm>
#include <thread>
#include <cstring>
#include <fstream>
#include <chrono>

#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#include <sys/select.h>
#endif
#include <sstream>

NetMuxFramework::NetMuxFramework()
    : m_running(false), m_lastSyncTime(0), m_lastPerfLog(0), m_overlayDirty(false) {
    m_localId = (unsigned long long)std::chrono::system_clock::now().time_since_epoch().count();
#ifdef __linux__
    m_xDisplay = XOpenDisplay(NULL);
    if (m_xDisplay) {
        m_xWindow = XCreateSimpleWindow((Display*)m_xDisplay, DefaultRootWindow((Display*)m_xDisplay), 0, 0, 1, 1, 0, 0, 0);
    }
#endif
}

NetMuxFramework::~NetMuxFramework() {
    Shutdown();
#ifdef __linux__
    if (m_xDisplay) {
        XDestroyWindow((Display*)m_xDisplay, (Window)m_xWindow);
        XCloseDisplay((Display*)m_xDisplay);
        m_xDisplay = nullptr;
    }
#endif
}

bool NetMuxFramework::Initialize(const AppSettings& settings) {
    m_settings = settings;
    m_network.SetIsServer(m_settings.isServer);

    // Ensure SyncModule knows our local ID for filtering
    m_sync.UpdateLocalState(m_localId, m_settings.groupId, 0, 0, false, 0, 0);

    if (m_settings.isServer) {
        if (!m_network.StartServer(m_settings.port)) {
            Logger::Log(LogLevel::Error, "Failed to start server on port " + std::to_string(m_settings.port));
            return false;
        }
        Logger::Log(LogLevel::Info, "Server started on port " + std::to_string(m_settings.port));
    } else {
        if (!m_network.Connect(m_settings.remoteIp, m_settings.port)) {
            Logger::Log(LogLevel::Error, "Failed to connect to " + m_settings.remoteIp + ":" + std::to_string(m_settings.port));
            return false;
        }
        Logger::Log(LogLevel::Info, "Connecting to " + m_settings.remoteIp + ":" + std::to_string(m_settings.port));

        // Handshake: Defer until TCP connection is confirmed in Run loop
        if (m_network.GetTcpState() == ConnectionState::Connected) {
            Packet handshake = { m_localId, m_settings.groupId, m_sequenceCounter++, 0.0, NetMuxPacketType::Handshake, 0, 0, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
            std::string meta = m_settings.sessionName + "|" + m_settings.groupName + "|" + m_settings.displayName;
            strncpy(handshake.payload, meta.c_str(), sizeof(handshake.payload) - 1);
            handshake.payloadSize = (int)meta.size();
            m_network.SendPacket(handshake);
        }
    }

#ifdef _WIN32
    // Set rendering backend before overlay initialization
    if (m_settings.useD3D11 || m_settings.spatialMode) {
        m_overlay.SetBackend(OverlayBackend::D3D11);
    }
#endif

    if (!m_overlay.Initialize()) {
        std::cerr << "Failed to initialize overlay components." << std::endl;
        return false;
    }

    if (!m_settings.cursorThemePath.empty()) {
        m_overlay.LoadCursorTheme(m_settings.cursorThemePath);
    }

    // Register the command palette entries. Arg-taking commands (TRANSFER, RECORD) are
    // registered for discoverability (their args are parsed in ProcessStdinCommands'
    // switch, so their handlers are no-ops); no-arg commands (HELP, CLEARHISTORY) are
    // dispatched directly through the palette. This gives one searchable command surface.
    m_commandPalette.Register("transfer", "Transfer File", "Files", []{});
    m_commandPalette.Register("record", "Toggle Session Recording", "Session", []{});
    m_commandPalette.Register("help", "List Commands", "Help", [this]{
        for (const auto& r : m_commandPalette.Search("")) {
            std::cout << "  " << r.id << " - " << r.title << " [" << r.category << "]" << std::endl;
        }
    });
    m_commandPalette.Register("clearhistory", "Clear Clipboard History", "Clipboard", [this]{
        m_clipboardHistory.Clear();
        std::cout << "[ClipboardHistory] cleared" << std::endl;
    });

#ifdef _WIN32
    if (m_settings.useD3D11 || m_settings.spatialMode) {
        m_spatialViewport.SetBoundaryConfig(m_settings.inputConfig.boundaryX, m_settings.inputConfig.boundaryY, m_settings.inputConfig.isLeft);
        ID3D11Device* d3dDevice = (ID3D11Device*)m_overlay.GetD3D11Device();
        ID3D11DeviceContext* d3dContext = (ID3D11DeviceContext*)m_overlay.GetD3D11Context();
        if (d3dDevice) {
            if (!m_spatialViewport.Initialize(d3dDevice)) {
                std::cerr << "[Warning] Failed to initialize Spatial Viewport." << std::endl;
            }
            if (!m_capture.Initialize(d3dDevice, d3dContext)) {
                std::cerr << "[Warning] Failed to initialize DXGI Desktop Duplication." << std::endl;
            } else {
                std::cout << "[Info] D3D11 Spatial pipeline active (SpatialViewport + DXGI Capture)." << std::endl;
            }
        } else {
            std::cout << "[Info] D3D11 not available, using GDI overlay." << std::endl;
        }
    }
#endif

    if (!m_webrtc.Initialize()) {
        std::cerr << "[Warning] WebRTC initialization failed. High-bandwidth media streams will be unavailable." << std::endl;
    } else {
        m_webrtc.AddVideoTrack();
        m_webrtc.AddAudioTrack();
        if (m_settings.isServer) {
            std::string offerSdp;
            m_webrtc.CreateOffer(offerSdp);
        }
    }

    if (!m_driver.Initialize(m_settings.driverType)) {
        std::cout << "[Warning] Virtual HID Driver not available. Using software fallback." << std::endl;
    }

    // Broadcast initial resolution and DPI
    int sw = 1920;
    int sh = 1080;
    float dpi = 1.0f;
#ifdef _WIN32
    sw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    sh = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    // Retrieve system DPI scale
    HDC hdc = GetDC(NULL);
    if (hdc) {
        dpi = (float)GetDeviceCaps(hdc, LOGPIXELSX) / 96.0f;
        ReleaseDC(NULL, hdc);
    }
#endif
    Packet resPkt = { m_localId, m_settings.groupId, m_sequenceCounter++, 0.0, NetMuxPacketType::ResolutionUpdate, sw, sh, 0, false, false, 0, 0, 0, false, 0, 0, dpi, "", 0 };
    m_network.SendPacket(resPkt);

    // Default color
    m_overlay.SetColor(255, 0, 0);
    m_overlay.SetSelectionColor(m_settings.selectionColorR, m_settings.selectionColorG, m_settings.selectionColorB);

    if (settings.benchmarking) m_benchmarking = true;

    // Start HTTP telemetry dashboard (localhost only, port 8377).
    // Provides browser-based monitoring without Electron dependency.
    // Serves three routes: / (HTML dashboard), /api/status (JSON), /metrics
    // (Prometheus text exposition) — all from the same live framework state.
    m_telemetryServer.Start(8377, [this]() { return GetTelemetryJSON(); });
    m_telemetryServer.SetMetricsProvider([this]() { return GetPrometheusMetrics(); });

    m_running = true;
    return true;
}

void NetMuxFramework::Run() {
    Timer frameTimer;
    const int MAX_PEER_COUNT = 20;
    bool warningLogged = false;

    ConnectionState lastTcpState = m_network.GetTcpState();

    while (m_running) {
        double dt = frameTimer.ElapsedMilliseconds();
        frameTimer.Reset();

        ConnectionState currentTcpState = m_network.GetTcpState();
        if (!m_settings.isServer && lastTcpState == ConnectionState::Connecting && currentTcpState == ConnectionState::Connected) {
            std::cout << "[Framework] TCP Connected. Sending handshake..." << std::endl;
            Packet handshake = { m_localId, m_settings.groupId, m_sequenceCounter++, 0.0, NetMuxPacketType::Handshake, 0, 0, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
            std::string meta = m_settings.sessionName + "|" + m_settings.groupName + "|" + m_settings.displayName;
            strncpy(handshake.payload, meta.c_str(), sizeof(handshake.payload) - 1);
            handshake.payloadSize = (int)meta.size();
            m_network.SendPacket(handshake);
        }
        lastTcpState = currentTcpState;

        PerformLatencySync();
        PerformDiscoveryBroadcast();
        PerformClipboardSync();
        PerformMasterStateSync();
        PerformSyncCheck();
        PerformFileTransfer();
        PerformPeerCleanup();
        ProcessStdinCommands();
#ifdef __linux__
        ProcessX11Events();
#endif
        ProcessOutgoingPackets();
        ProcessIncomingPackets();
        ProcessInteractionQueue();

        m_sync.Step(dt);

        // Update MultiMousergy Spatial Viewport
        m_spatialViewport.Update((float)dt / 1000.0f, m_input.IsCaptured());

#ifdef _WIN32
        if (m_settings.useD3D11) {
            if (m_capture.AcquireFrame()) {
                // Pass the frame to the viewport, which will manage the SRV lifecycle
                // to prevent memory leaks from creating SRVs every frame.
                m_spatialViewport.UpdateLocalDesktopFrame(m_capture.GetCurrentFrameTexture(), (ID3D11Device*)m_overlay.GetD3D11Device());

                // Pass the frame to WebRTC Manager for encoding
                WebRTCManager::GetInstance()->EncodeLocalDesktopFrame(m_capture.GetCurrentFrameTexture());

                m_capture.ReleaseFrame();
            }
        }
#endif

        // Update input capture permission based on connectivity (cached, only check periodically)
        static double lastPeerCheck = 0;
        static bool s_hasExternalPeers = false;
        if (m_loopTimer.ElapsedMilliseconds() - lastPeerCheck > 500.0) {
            auto allPeers = m_sync.GetAllPeers();
            s_hasExternalPeers = false;
            for (auto const& [id, p] : allPeers) {
                if (id != m_localId) {
                    s_hasExternalPeers = true;
                    break;
                }
            }
            m_input.SetPeerConnected(s_hasExternalPeers);
            lastPeerCheck = m_loopTimer.ElapsedMilliseconds();
        }

        // Output UI Telemetry to stdout (JSON format) — only when headless/piped
        static double lastUIUpdate = 0;
        if (m_settings.headless && m_loopTimer.ElapsedMilliseconds() - lastUIUpdate > 100.0) {
            std::map<unsigned long long, PeerState> peers = m_sync.GetAllPeers();
            std::cout << "{\"type\":\"telemetry\",\"peers\":[";
            bool first = true;
            for (auto& p : peers) {
                if (p.first == m_localId) continue; // Skip self
                if (!first) std::cout << ",";
                std::cout << "{\"id\":" << p.first
                          << ",\"x\":" << p.second.x
                          << ",\"y\":" << p.second.y
                          << ",\"latency\":" << p.second.latency
                          << ",\"isSelecting\":" << (p.second.isSelecting ? "true" : "false")
                          << ",\"isConflictBlocked\":" << (p.second.isConflictBlocked ? "true" : "false")
                          << ",\"selStartX\":" << p.second.selStartX
                          << ",\"selStartY\":" << p.second.selStartY
                          << ",\"drift\":" << p.second.drift
                          << ",\"corrections\":" << p.second.authoritativeCorrections
                          << ",\"groupId\":" << p.second.groupId
                          << "}";
                first = false;
            }
            std::cout << "],\"transfers\":[";
            auto activeTransfers = m_fileTransfer.GetActiveTransfers();
            bool firstTx = true;
            for (auto const& [tId, tStatus] : activeTransfers) {
                if (!firstTx) std::cout << ",";
                std::cout << "{\"id\":" << tId
                          << ",\"filename\":\"" << tStatus.filename << "\""
                          << ",\"progress\":" << tStatus.progress
                          << ",\"isComplete\":" << (tStatus.isComplete ? "true" : "false")
                          << ",\"isOutgoing\":" << (tStatus.isOutgoing ? "true" : "false")
                          << ",\"error\":" << static_cast<int>(tStatus.lastError)
                          << "}";
                firstTx = false;
            }
            std::cout << "]}" << std::endl;
            lastUIUpdate = m_loopTimer.ElapsedMilliseconds();
        }

        // Load Balancing / Connection Management
        if (m_settings.isServer) {
            int currentClients = m_network.GetClientCount();
            if (currentClients > MAX_PEER_COUNT && !warningLogged) {
                std::cerr << "[Warning] Connection threshold exceeded (" << currentClients << "/" << MAX_PEER_COUNT << "). Performance may degrade." << std::endl;
                warningLogged = true;
            } else if (currentClients <= MAX_PEER_COUNT) {
                warningLogged = false;
            }
        }

        if (m_loopTimer.ElapsedMilliseconds() - m_lastPerfLog > (m_benchmarking ? 1000.0 : 5000.0)) {
            std::map<unsigned long long, PeerState> peers = m_sync.GetAllPeers();
            double avgLatency = 0;
            double avgE2ELatency = 0;
            int remoteCount = 0;
            for (auto const& [id, s] : peers) {
                if (id == m_localId) continue;
                avgLatency += s.latency;
                avgE2ELatency += s.e2eLatency;
                remoteCount++;
            }
            if (remoteCount > 0) {
                avgLatency /= remoteCount;
                avgE2ELatency /= remoteCount;
            }

            std::cout << "[Perf] Frame: " << dt << "ms | RTT: " << avgLatency << "ms | E2E: " << avgE2ELatency << "ms | Peers: " << remoteCount << std::endl;

            if (m_benchmarking) {
                std::ofstream benchFile("BENCHMARK_RESULTS.csv", std::ios::app);
                if (benchFile.is_open()) {
                    benchFile << m_loopTimer.ElapsedMilliseconds() << "," << dt << "," << avgLatency << "," << avgE2ELatency << "," << remoteCount << "\n";
                }
            }

            m_lastPerfLog = m_loopTimer.ElapsedMilliseconds();
        }

        // Ultra-Smooth Rendering: Match monitor refresh at 60fps
        if (m_renderTimer.ElapsedMilliseconds() > 16.0) {
            std::map<unsigned long long, RemoteCursorState> overlayPeers;
            auto peers = m_sync.GetAllPeers();
            unsigned long long activeId = m_sync.GetActivePeer();

            for (auto const& [id, peer] : peers) {
                // Skip self — we render our own cursor via the system cursor
                if (id == m_localId) continue;
                // Client-side filtering: Only show peers in our group
                if (!m_settings.isServer && peer.groupId != m_settings.groupId) {
                    continue;
                }

                overlayPeers[id] = { (int)peer.x, (int)peer.y, peer.colorR, peer.colorG, peer.colorB, peer.groupId, peer.isSelecting, peer.isConflictBlocked, (int)peer.selStartX, (int)peer.selStartY };

                // Active cursor visual indicator (White for owner, original for others)
                if (id == activeId) {
                    overlayPeers[id].r = 255; overlayPeers[id].g = 255; overlayPeers[id].b = 255;
                }
            }
            if (!overlayPeers.empty()) {
                m_overlay.SetActivePeer(activeId);
                m_overlay.RenderPeers(overlayPeers);
            }
            
#ifdef _WIN32
            // Delegate spatial rendering to SpatialViewport if D3D11 is used
            if (m_settings.useD3D11 && m_overlay.GetD3D11Context() != nullptr && !overlayPeers.empty()) {
                // Get local DPI scale
                float localDpi = 1.0f;
                HDC hdc = GetDC(NULL);
                if (hdc) {
                    localDpi = (float)GetDeviceCaps(hdc, LOGPIXELSX) / 96.0f;
                    ReleaseDC(NULL, hdc);
                }
                m_spatialViewport.Render((ID3D11DeviceContext*)m_overlay.GetD3D11Context(), overlayPeers, localDpi);
            }
#endif

            m_renderTimer.Reset();
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

void NetMuxFramework::UpdateSessionMetadata(const std::string& name, unsigned int groupId) {
    m_settings.sessionName = name;
    m_settings.groupId = groupId;

    Packet update = { m_localId, m_settings.groupId, m_sequenceCounter++, 0.0, NetMuxPacketType::SessionUpdate, 0, 0, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
    std::string meta = m_settings.sessionName + "|" + m_settings.groupName + "|" + m_settings.displayName;
    strncpy(update.payload, meta.c_str(), sizeof(update.payload) - 1);
    update.payloadSize = (int)meta.size();
    m_network.SendPacket(update);

    std::cout << "[Framework] Local session updated: " << name << " (Group: " << groupId << ")" << std::endl;
}


// Returns Prometheus text exposition format (v0.0.4) for GET /metrics, scraped
// by Prometheus / OpenTelemetry collectors. Pulls from the same SyncModule and
// FileTransferEngine state as GetTelemetryJSON so the two never disagree, but
// renders named gauges/counters instead of re-parsing the JSON. Metric naming
// follows Prometheus convention: netmux_<noun>_<unit>, with peer/transfer id as a
// label rather than in the metric name (keeps cardinality controllable).
std::string NetMuxFramework::GetPrometheusMetrics() {
    std::ostringstream oss;
    std::map<unsigned long long, PeerState> peers = m_sync.GetAllPeers();

    // Excluding the local id, matching GetTelemetryJSON's peer view. The peer id
    // is the map key (PeerState carries no id field), so we iterate the map
    // directly to keep it available for metric labels.
    auto isRemote = [this](unsigned long long id) { return id != m_localId; };
    size_t remoteCount = 0;
    for (auto& p : peers) if (isRemote(p.first)) ++remoteCount;

    // ---- Peer gauges ----
    oss << "# HELP netmux_peers_connected Number of remote peers currently connected.\n";
    oss << "# TYPE netmux_peers_connected gauge\n";
    oss << "netmux_peers_connected " << remoteCount << "\n";

    // Cursor position (raw normalized coordinates).
    oss << "# HELP netmux_peer_cursor_x Peer cursor X coordinate.\n";
    oss << "# TYPE netmux_peer_cursor_x gauge\n";
    for (auto& p : peers) if (isRemote(p.first)) oss << "netmux_peer_cursor_x{peer_id=\"" << p.first << "\"} " << p.second.x << "\n";
    oss << "# HELP netmux_peer_cursor_y Peer cursor Y coordinate.\n";
    oss << "# TYPE netmux_peer_cursor_y gauge\n";
    for (auto& p : peers) if (isRemote(p.first)) oss << "netmux_peer_cursor_y{peer_id=\"" << p.first << "\"} " << p.second.y << "\n";

    oss << "# HELP netmux_peer_latency_ms Peer round-trip latency in milliseconds.\n";
    oss << "# TYPE netmux_peer_latency_ms gauge\n";
    for (auto& p : peers) if (isRemote(p.first)) oss << "netmux_peer_latency_ms{peer_id=\"" << p.first << "\"} " << p.second.latency << "\n";

    oss << "# HELP netmux_peer_drift Peer cursor drift from authoritative position.\n";
    oss << "# TYPE netmux_peer_drift gauge\n";
    for (auto& p : peers) if (isRemote(p.first)) oss << "netmux_peer_drift{peer_id=\"" << p.first << "\"} " << p.second.drift << "\n";

    // Authoritative corrections behave as a monotonic counter over the session.
    oss << "# HELP netmux_peer_corrections_total Authoritative cursor corrections applied to this peer.\n";
    oss << "# TYPE netmux_peer_corrections_total counter\n";
    for (auto& p : peers) if (isRemote(p.first)) oss << "netmux_peer_corrections_total{peer_id=\"" << p.first << "\"} " << p.second.authoritativeCorrections << "\n";

    // Boolean states as 0/1 gauges (Prometheus has no bool type).
    oss << "# HELP netmux_peer_selecting Whether the peer has an active drag selection (0 or 1).\n";
    oss << "# TYPE netmux_peer_selecting gauge\n";
    for (auto& p : peers) if (isRemote(p.first)) oss << "netmux_peer_selecting{peer_id=\"" << p.first << "\"} " << (p.second.isSelecting ? 1 : 0) << "\n";
    oss << "# HELP netmux_peer_conflict_blocked Whether the peer is conflict-blocked (0 or 1).\n";
    oss << "# TYPE netmux_peer_conflict_blocked gauge\n";
    for (auto& p : peers) if (isRemote(p.first)) oss << "netmux_peer_conflict_blocked{peer_id=\"" << p.first << "\"} " << (p.second.isConflictBlocked ? 1 : 0) << "\n";

    // ---- File transfer gauges ----
    auto activeTransfers = m_fileTransfer.GetActiveTransfers();
    oss << "# HELP netmux_transfers_active Number of file transfers currently tracked.\n";
    oss << "# TYPE netmux_transfers_active gauge\n";
    oss << "netmux_transfers_active " << activeTransfers.size() << "\n";

    oss << "# HELP netmux_transfer_progress_ratio File transfer completion ratio (0.0 to 1.0).\n";
    oss << "# TYPE netmux_transfer_progress_ratio gauge\n";
    for (auto const& [tId, tStatus] : activeTransfers) {
        oss << "netmux_transfer_progress_ratio{transfer_id=\"" << tId << "\"} " << tStatus.progress << "\n";
    }
    oss << "# HELP netmux_transfer_complete Whether the transfer is complete (0 or 1).\n";
    oss << "# TYPE netmux_transfer_complete gauge\n";
    for (auto const& [tId, tStatus] : activeTransfers) {
        oss << "netmux_transfer_complete{transfer_id=\"" << tId << "\"} " << (tStatus.isComplete ? 1 : 0) << "\n";
    }

    return oss.str();
}

// Returns the current telemetry JSON. This is the single source of truth for
// both stdout output (headless mode) and the HTTP dashboard (TelemetryServer).
// Keeping one function prevents format drift between the two output paths.
std::string NetMuxFramework::GetTelemetryJSON() {
    std::ostringstream oss;
    std::map<unsigned long long, PeerState> peers = m_sync.GetAllPeers();
    oss << "{\"type\":\"telemetry\",\"peers\":[";
    bool first = true;
    for (auto& p : peers) {
        if (p.first == m_localId) continue;
        if (!first) oss << ",";
        oss << "{\"id\":" << p.first
            << ",\"x\":" << p.second.x
            << ",\"y\":" << p.second.y
            << ",\"latency\":" << p.second.latency
            << ",\"isSelecting\":" << (p.second.isSelecting ? "true" : "false")
            << ",\"isConflictBlocked\":" << (p.second.isConflictBlocked ? "true" : "false")
            << ",\"selStartX\":" << p.second.selStartX
            << ",\"selStartY\":" << p.second.selStartY
            << ",\"drift\":" << p.second.drift
            << ",\"corrections\":" << p.second.authoritativeCorrections
            << ",\"groupId\":" << p.second.groupId
            << "}";
        first = false;
    }
    oss << "],\"transfers\":[";
    auto activeTransfers = m_fileTransfer.GetActiveTransfers();
    bool firstTx = true;
    for (auto const& [tId, tStatus] : activeTransfers) {
        if (!firstTx) oss << ",";
        oss << "{\"id\":" << tId
            << ",\"filename\":\"" << tStatus.filename << "\""
            << ",\"progress\":" << tStatus.progress
            << ",\"isComplete\":" << (tStatus.isComplete ? "true" : "false")
            << ",\"isOutgoing\":" << (tStatus.isOutgoing ? "true" : "false")
            << ",\"error\":" << static_cast<int>(tStatus.lastError)
            << "}";
        firstTx = false;
    }
    // Shared clipboard history: expose the live ring size so the dashboard reflects how
    // many synced snippets are retained (bounded by ClipboardHistory's capacity).
    oss << "],\"clipboardHistory\":{";
    oss << "\"count\":" << m_clipboardHistory.Size();
    oss << ",\"capacity\":" << m_clipboardHistory.Capacity();
    oss << "},\"sessionRecording\":{";
    oss << "\"active\":" << (m_sessionRecorder.IsRecording() ? "true" : "false");
    oss << "},\"commands\":{";
    oss << "\"count\":" << m_commandPalette.Size();
    oss << "},\"whiteboard\":{";
    oss << "\"strokes\":" << m_whiteboard.StrokeCount();
    oss << "}}";
    return oss.str();
}

void NetMuxFramework::Shutdown() {
    if (!m_shutdownDone.exchange(true)) {
        m_running = false;

        // Broadcast disconnect to peers
        Packet discPkt = { m_localId, m_settings.groupId, m_sequenceCounter++, 0.0, NetMuxPacketType::Disconnect, 0, 0, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
        m_network.SendPacket(discPkt);

        m_telemetryServer.Stop();
        m_input.Shutdown();
        m_driver.Shutdown();
        // Capture BEFORE WebRTC: the retained last-acquired DXGI frame must die
        // before its duplication (see DesktopCapture::Shutdown), and both must
        // go while the D3D11 device is still alive for the MFT flush below.
        m_capture.Shutdown();
        // WebRTC BEFORE overlay: the H.264 MFTs were created on the overlay's
        // D3D11 device, and releasing them after the device is destroyed stalls
        // intermittently in the driver. (Destructor order used to provide this
        // for free; now that Shutdown() is the real teardown path, say it.)
        m_webrtc.Shutdown();
        m_overlay.Shutdown();
        m_network.Shutdown();
    }
}

void NetMuxFramework::ProcessInteractionQueue() {
    std::lock_guard<std::mutex> lock(m_interactionMutex);
    while (!m_interactionQueue.empty()) {
        auto event = m_interactionQueue.front();
        m_interactionQueue.pop();

        PeerState peer;
        if (m_sync.GetPeerState(event.peerId, peer)) {
            unsigned long long previousOwner = m_sync.GetActivePeer();

            if (m_sync.ResolveGroupInteraction(event.peerId, peer.groupId, event.timestamp, !event.down)) {
                if (!m_driver.SendMouseButton(event.button, event.down)) {
                    m_input.PerformWarpClickRestore((int)peer.x, (int)peer.y, event.button, event.down);
                }

                // Rebroadcast focus update if owner changed (isolated strictly to the peer's collaborative group)
                if (m_settings.isServer && previousOwner != event.peerId) {
                    Packet focusPkt = { m_localId, peer.groupId, m_sequenceCounter++, 0.0, NetMuxPacketType::FocusUpdate, 0, 0, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
                    focusPkt.button = (int)event.peerId; // Reuse button field for peer ID
                    m_network.SendPacketToGroup(focusPkt, peer.groupId);
                }
            } else {
                std::cout << "[Conflict] Peer " << event.peerId << " denied focus ownership." << std::endl;
            }
        }
    }
}

bool NetMuxFramework::QueueFileTransfer(const std::string& filePath, unsigned long long targetPeerId) {
    return m_fileTransfer.StartTransfer(filePath, targetPeerId);
}

bool NetMuxFramework::QueueBatchFileTransfer(const std::vector<std::string>& filePaths, unsigned long long targetPeerId) {
    std::vector<unsigned long long> outIds;
    return m_fileTransfer.StartBatchTransfer(filePaths, targetPeerId, outIds);
}

void NetMuxFramework::ProcessOutgoingPackets() {
    Packet outPkt;
    while (m_input.GetPendingPacket(outPkt)) {
        outPkt.senderId = m_localId;
        outPkt.groupId = m_settings.groupId;
        outPkt.sequenceNumber = m_sequenceCounter++;
        outPkt.localTimestamp = m_loopTimer.ElapsedMilliseconds();

        // Session recording: capture the outgoing interaction stream while active so a
        // session can be replayed deterministically (debugging + demo videos). Recorded
        // at the Packet level (the wire format); timestamps are relative to Record start.
        if (m_sessionRecorder.IsRecording()) {
            SessionRecorder::Event ev{};
            ev.timeOffsetSec = 0.0; // SessionRecorder timestamps relative to Start()
            ev.senderId = outPkt.senderId;
            ev.groupId = outPkt.groupId;
            ev.sequenceNumber = outPkt.sequenceNumber;
            ev.type = (int)outPkt.type;
            ev.x = outPkt.x;
            ev.y = outPkt.y;
            ev.button = outPkt.button;
            ev.down = outPkt.down;
            ev.isSelecting = outPkt.isSelecting;
            ev.selectionStartX = outPkt.selectionStartX;
            ev.selectionStartY = outPkt.selectionStartY;
            ev.wheelDelta = outPkt.wheelDelta;
            ev.isHorizontalWheel = outPkt.isHorizontalWheel;
            ev.dpiScale = outPkt.dpiScale;
            m_sessionRecorder.Record(ev);
        }
        
        // Always sync local state for rendering on our own overlay/minimap
        if (outPkt.type == NetMuxPacketType::AbsoluteMovement || outPkt.type == NetMuxPacketType::SelectionUpdate) {
            m_sync.UpdateLocalState(m_localId, m_settings.groupId, outPkt.x, outPkt.y, outPkt.isSelecting, outPkt.selectionStartX, outPkt.selectionStartY);
        }

        // Always broadcast to peers so they can see us globally
        m_network.SendPacket(outPkt);
    }
}

bool NetMuxFramework::IsPeerTrusted(unsigned long long peerId, NetMuxPacketType type) {
    if (m_settings.securityKey.empty()) return true;

    PeerState peer;
    if (m_sync.GetPeerState(peerId, peer)) {
        if (peer.isAuthenticated) return true;
    }

    // Auto-Challenge
    static std::map<unsigned long long, double> lastChallengeTime;
    double now = m_loopTimer.ElapsedMilliseconds();

    if (now - lastChallengeTime[peerId] > 2000.0) {
        Packet challenge = { m_localId, m_settings.groupId, m_sequenceCounter++, 0.0, NetMuxPacketType::AuthChallenge, 0, 0, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
        challenge.x = m_authService.CreateChallenge(peerId);
        m_network.SendPacket(challenge);
        lastChallengeTime[peerId] = now;
    }

    return false;
}

void NetMuxFramework::ProcessIncomingPackets() {
    Packet inPkt;
    while (m_network.ReceivePacket(inPkt)) {
        unsigned long long peerId = inPkt.senderId;

        if (!m_settings.isServer && inPkt.groupId != m_settings.groupId) {
            continue;
        }

        // Replay Protection
        bool isUdpPacket = (inPkt.type == NetMuxPacketType::Movement || inPkt.type == NetMuxPacketType::AbsoluteMovement ||
                            inPkt.type == NetMuxPacketType::Heartbeat || inPkt.type == NetMuxPacketType::SyncCheck ||
                            inPkt.type == NetMuxPacketType::DeltaMovement);

        if (isUdpPacket) {
            if (m_lastSequence.count(peerId)) {
                unsigned int lastSeq = m_lastSequence[peerId];
                // Sequence wrap-around handling
                // If sequence difference is negative and large, it's likely a wrap-around
                int diff = (int)(inPkt.sequenceNumber - lastSeq);

                // Allow sequence if it's strictly greater, OR if it wrapped around (e.g., diff < -0x7FFFFFFF)
                if (diff <= 0 && diff > -100000) {
                    continue; // Drop replayed or out-of-order old packet
                }
            }
            m_lastSequence[peerId] = inPkt.sequenceNumber;
        } else {
            // TCP Replay Cache for strict exactly-once semantics
            // Clean up old entries periodically, not every packet
            double now = m_loopTimer.ElapsedMilliseconds();
            static double lastCleanupTime = 0;
            if (now - lastCleanupTime > 10000.0) { // Cleanup every 10 seconds
                lastCleanupTime = now;
                for (auto& [id, peerCache] : m_tcpReplayCache) {
                    for (auto it = peerCache.begin(); it != peerCache.end();) {
                        if (now - it->second > 60000.0) { // 60 seconds retention
                            it = peerCache.erase(it);
                        } else {
                            ++it;
                        }
                    }
                }
            }
            auto& cache = m_tcpReplayCache[peerId];
            if (cache.count(inPkt.sequenceNumber)) {
                std::cerr << "[Security] TCP Replay attack detected from peer " << peerId << " seq " << inPkt.sequenceNumber << std::endl;
                continue; // Drop packet
            }
            cache[inPkt.sequenceNumber] = now;
        }

        if (inPkt.type == NetMuxPacketType::Movement) {
            if (IsPeerTrusted(peerId, inPkt.type)) {
                m_driver.SendMouseMovement(inPkt.x, inPkt.y);
                if (m_settings.isServer) m_network.SendPacketToGroup(inPkt, inPkt.groupId);
            }
        } else if (inPkt.type == NetMuxPacketType::DeltaMovement) {
            if (!IsPeerTrusted(peerId, inPkt.type)) continue;

            PeerState oldPeer;
            if (m_sync.GetPeerState(peerId, oldPeer)) {
                m_sync.UpdatePeer(peerId, inPkt.groupId, oldPeer.normalizedX + inPkt.x, oldPeer.normalizedY + inPkt.y, inPkt.localTimestamp);
                m_overlayDirty = true;
                if (m_settings.isServer) m_network.SendPacketToGroup(inPkt, inPkt.groupId);
            }
        } else if (inPkt.type == NetMuxPacketType::AbsoluteMovement) {
            if (!IsPeerTrusted(peerId, inPkt.type)) continue;

            PeerState oldPeer;
            m_sync.GetPeerState(peerId, oldPeer);

            int sw = 1920, sh = 1080;
            int sl = 0, st = 0;
#ifdef _WIN32
            sl = GetSystemMetrics(SM_XVIRTUALSCREEN);
            st = GetSystemMetrics(SM_YVIRTUALSCREEN);
            sw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
            sh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
#endif
            float nx = (float)(sl + SyncModule::Denormalize(inPkt.x, sw));
            float ny = (float)(st + SyncModule::Denormalize(inPkt.y, sh));

            long dx = (long)(nx - oldPeer.targetX);
            long dy = (long)(ny - oldPeer.targetY);

            m_sync.UpdatePeer(peerId, inPkt.groupId, inPkt.x, inPkt.y, inPkt.localTimestamp);
            if (inPkt.isSelecting) {
                m_sync.UpdatePeerSelection(peerId, true, inPkt.selectionStartX, inPkt.selectionStartY);
            }
            m_overlayDirty = true;
            
            if (peerId == m_sync.GetActivePeer()) {
                m_driver.SendMouseMovement(dx, dy);
            }

            if (m_settings.isServer) m_network.SendPacketToGroup(inPkt, inPkt.groupId);

        } else if (inPkt.type == NetMuxPacketType::Click) {
            if (IsPeerTrusted(peerId, inPkt.type)) {
                m_sync.UpdatePeerButtons(peerId, inPkt.button, inPkt.down);
                std::lock_guard<std::mutex> lock(m_interactionMutex);
                m_interactionQueue.push({peerId, inPkt.button, inPkt.down, inPkt.localTimestamp, inPkt.groupId});
                if (m_settings.isServer) m_network.SendPacketToGroup(inPkt, inPkt.groupId);
            }
        } else if (inPkt.type == NetMuxPacketType::Sync) {
            m_sync.RefreshPeer(peerId, inPkt.groupId); // Keep alive
            if (m_settings.isServer) {
                m_network.SendPacket(inPkt);
            } else {
                double rtt = m_syncTimer.ElapsedMilliseconds();
                m_sync.UpdateLatency(peerId, rtt);
            }
        } else if (inPkt.type == NetMuxPacketType::Heartbeat) {
            if (!IsPeerTrusted(peerId, inPkt.type)) continue;
            m_sync.RefreshPeer(peerId, inPkt.groupId); // Keep alive

            if (m_settings.isServer) {
                m_network.SendPacket(inPkt);
            } else {
                unsigned int remoteLow = (unsigned int)inPkt.x;
                unsigned int remoteHigh = (unsigned int)inPkt.y;
                double remoteTime = (double)(remoteLow | (remoteHigh << 16));
                m_sync.UpdateClockOffset(peerId, remoteTime, m_loopTimer.ElapsedMilliseconds());
            }
        } else if (inPkt.type == NetMuxPacketType::ClipboardSync) {
            if (IsPeerTrusted(peerId, inPkt.type)) {
                double remoteTimestamp = m_sync.GetAdjustedTimestamp(peerId, inPkt.localTimestamp);
                if (remoteTimestamp > m_lastClipboardTimestamp) {
                    int pSize = std::min(inPkt.payloadSize, (int)sizeof(inPkt.payload));
                    m_clipboardReassembly.Feed(peerId, inPkt.chunkIndex, inPkt.totalChunks,
                        reinterpret_cast<const uint8_t*>(inPkt.payload), pSize,
                        [&](const std::vector<uint8_t>& full) {
                            std::string fullText(full.begin(), full.end());
                            m_clipboard.SetText(fullText);
                            // Record the synced snippet into the shared history so users can
                            // retrieve earlier copies (ClipboardHistory dedups + bounds the ring).
                            m_clipboardHistory.Push(fullText);
                            m_lastClipboardTimestamp = remoteTimestamp;
                        });
                    if (m_settings.isServer) m_network.SendPacketToGroup(inPkt, inPkt.groupId);
                }
            }
        } else if (inPkt.type == NetMuxPacketType::WhiteboardStroke) {
            // Reassemble a chunked stroke payload, decode it, and merge it into the shared
            // canvas via ApplyRemoteStroke. Mirrors the ClipboardSync chunk-reassembly path.
            if (IsPeerTrusted(peerId, inPkt.type)) {
                int pSize = std::min(inPkt.payloadSize, (int)sizeof(inPkt.payload));
                m_whiteboardReassembly.Feed(peerId, inPkt.chunkIndex, inPkt.totalChunks,
                    reinterpret_cast<const uint8_t*>(inPkt.payload), pSize,
                    [&](const std::vector<uint8_t>& full) {
                        Whiteboard::Stroke stroke;
                        if (NetMux::DecodeStroke(full.data(), full.size(), stroke)) {
                            stroke.authorPeerId = peerId;  // never trust a payload's claimed author
                            m_whiteboard.ApplyRemoteStroke(stroke);
                            std::cout << "[Whiteboard] remote stroke from peer " << peerId
                                      << " (" << stroke.points.size() << " pts)" << std::endl;
                        }
                    });
                if (m_settings.isServer) m_network.SendPacketToGroup(inPkt, inPkt.groupId);
            }
        } else if (inPkt.type == NetMuxPacketType::Handshake) {
            int size = std::min(inPkt.payloadSize, (int)sizeof(inPkt.payload));
            std::string meta(inPkt.payload, size);
            size_t sep1 = meta.find('|');
            size_t sep2 = meta.find('|', sep1 + 1);

            std::string remoteName = (sep1 != std::string::npos) ? meta.substr(0, sep1) : meta;
            std::string remoteGroupName = (sep1 != std::string::npos && sep2 != std::string::npos) ? meta.substr(sep1 + 1, sep2 - sep1 - 1) :
                                         (sep1 != std::string::npos ? meta.substr(sep1 + 1) : "");
            std::string remoteDisplayName = (sep2 != std::string::npos) ? meta.substr(sep2 + 1) : "";

            std::cout << "[Network] Handshake from peer: " << remoteName << " (" << remoteDisplayName << ") ID: " << peerId << " Group: " << remoteGroupName << std::endl;
            m_sync.UpdatePeer(peerId, inPkt.groupId, 0, 0, 0, remoteName.c_str(), remoteGroupName.c_str(), remoteDisplayName.c_str());
            m_lastSequence[peerId] = inPkt.sequenceNumber;
            Packet challenge = { m_localId, m_settings.groupId, m_sequenceCounter++, 0.0, NetMuxPacketType::AuthChallenge, 0, 0, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
            challenge.x = m_authService.CreateChallenge(peerId);
            m_network.SendPacket(challenge);
            if (m_settings.isServer) {
                Packet reply = { m_localId, m_settings.groupId, m_sequenceCounter++, 0.0, NetMuxPacketType::Handshake, 0, 0, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
                std::string sMeta = m_settings.sessionName + "|" + m_settings.groupName + "|" + m_settings.displayName;
                strncpy(reply.payload, sMeta.c_str(), sizeof(reply.payload) - 1);
                reply.payloadSize = (int)sMeta.size();
                m_network.SendPacket(reply);
            }
        } else if (inPkt.type == NetMuxPacketType::AuthChallenge) {
            int nonce = inPkt.x;
            unsigned char hash[32];
            AuthModule::GenerateResponse(nonce, m_settings.securityKey, hash);
            Packet authPkt = { m_localId, m_settings.groupId, m_sequenceCounter++, 0.0, NetMuxPacketType::AuthResponse, 0, 0, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
            memcpy(authPkt.payload, hash, 32);
            authPkt.payloadSize = 32;
            m_network.SendPacket(authPkt);
        } else if (inPkt.type == NetMuxPacketType::AuthResponse) {
            bool authenticated = m_settings.securityKey.empty();
            if (!authenticated && inPkt.payloadSize == 32) {
                authenticated = m_authService.VerifyResponse(peerId, m_settings.securityKey, (const unsigned char*)inPkt.payload);
            }
            if (authenticated) {
                m_sync.SetAuthenticated(peerId, true);
                std::cout << "[Security] Peer " << peerId << " authenticated." << std::endl;
            }
        } else if (inPkt.type == NetMuxPacketType::FocusUpdate) {
            m_sync.SetActivePeer((unsigned long long)inPkt.button);
            if (m_settings.isServer) m_network.SendPacketToGroup(inPkt, inPkt.groupId);
        } else if (inPkt.type == NetMuxPacketType::SessionUpdate) {
            if (!IsPeerTrusted(peerId, inPkt.type)) continue;
            m_sync.RefreshPeer(peerId, inPkt.groupId); // Refresh
            if (m_settings.isServer) m_network.SendPacketToGroup(inPkt, inPkt.groupId);
        } else if (inPkt.type == NetMuxPacketType::ResolutionUpdate) {
            if (!IsPeerTrusted(peerId, inPkt.type)) continue;
            m_sync.UpdatePeerResolution(peerId, inPkt.x, inPkt.y, inPkt.dpiScale);
            if (m_settings.isServer) m_network.SendPacketToGroup(inPkt, inPkt.groupId);
        } else if (inPkt.type == NetMuxPacketType::SelectionUpdate) {
            if (!IsPeerTrusted(peerId, inPkt.type)) continue;
            m_sync.UpdatePeerSelection(peerId, inPkt.isSelecting, inPkt.selectionStartX, inPkt.selectionStartY);
            if (m_settings.isServer) m_network.SendPacketToGroup(inPkt, inPkt.groupId);
        } else if (inPkt.type == NetMuxPacketType::Ping) {
            m_sync.RefreshPeer(peerId, inPkt.groupId);
            Packet pong = { m_localId, m_settings.groupId, m_sequenceCounter++, 0.0, NetMuxPacketType::Heartbeat, 0, 0, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
            unsigned int now = (unsigned int)m_loopTimer.ElapsedMilliseconds();
            pong.x = (int)(now & 0xFFFF);
            pong.y = (int)((now >> 16) & 0xFFFF);
            m_network.SendPacket(pong);
        } else if (inPkt.type == NetMuxPacketType::Disconnect) {
            m_sync.RemovePeer(peerId);
            if (m_settings.isServer) m_network.SendPacketToGroup(inPkt, inPkt.groupId);
        } else if (inPkt.type == NetMuxPacketType::Wheel) {
            if (IsPeerTrusted(peerId, inPkt.type)) {
                m_driver.SendMouseWheel(inPkt.wheelDelta, inPkt.isHorizontalWheel);
                if (m_settings.isServer) m_network.SendPacketToGroup(inPkt, inPkt.groupId);
            }
        } else if (inPkt.type == NetMuxPacketType::SyncCheck) {
            if (m_settings.isServer) {
                m_sync.RefreshPeer(peerId, inPkt.groupId);
                PeerState serverPeer;
                if (m_sync.GetPeerState(peerId, serverPeer)) {
                    // Check coordinate drift between client perception and authoritative server state
                    int dx = inPkt.x - serverPeer.normalizedX;
                    int dy = inPkt.y - serverPeer.normalizedY;
                    float driftDist = std::sqrt((float)(dx * dx + dy * dy));
                    m_sync.UpdateDrift(peerId, driftDist);

                    // If client coordinate has drifted beyond threshold (> 1500 units, ~2.3%),
                    // authoritatively correct the client with MasterStateSync using EMA filtered drift
                    const float DRIFT_CORRECTION_THRESHOLD = 1500.0f;
                    float smoothed = m_sync.GetSmoothedDrift(peerId);
                    if (driftDist > DRIFT_CORRECTION_THRESHOLD || smoothed > DRIFT_CORRECTION_THRESHOLD) {
                        Packet corrPkt = { peerId, serverPeer.groupId, m_sequenceCounter++, m_loopTimer.ElapsedMilliseconds(),
                                           NetMuxPacketType::MasterStateSync, serverPeer.normalizedX, serverPeer.normalizedY,
                                           0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
                        corrPkt.button = (int)driftDist;
                        m_network.SendPacket(corrPkt);
                        m_sync.RecordAuthoritativeCorrection(peerId);
                        std::cout << "[SyncAuthority] Correcting peer " << peerId << " drift: " << driftDist << " units (smoothed: " << smoothed << ")." << std::endl;
                    }
                }
            }
        } else if (inPkt.type == NetMuxPacketType::MasterStateSync) {
            // Server Authority: Apply authoritative coordinate correction to remote peer
            if (!m_settings.isServer) {
                PeerState localPeer;
                if (m_sync.GetPeerState(peerId, localPeer)) {
                    int dx = inPkt.x - localPeer.normalizedX;
                    int dy = inPkt.y - localPeer.normalizedY;
                    float appliedDrift = std::sqrt((float)(dx * dx + dy * dy));
                    m_sync.UpdateDrift(peerId, appliedDrift);
                }
                m_sync.UpdatePeer(peerId, inPkt.groupId, inPkt.x, inPkt.y, inPkt.localTimestamp);
                m_sync.RecordAuthoritativeCorrection(peerId);
                m_overlayDirty = true;
            }
        } else if (inPkt.type == NetMuxPacketType::FileHeader) {
            if (IsPeerTrusted(peerId, inPkt.type)) {
                m_fileTransfer.HandleFileHeader(inPkt, peerId);
                if (m_settings.isServer) m_network.SendPacketToGroup(inPkt, inPkt.groupId);
            }
        } else if (inPkt.type == NetMuxPacketType::FileData) {
            if (IsPeerTrusted(peerId, inPkt.type)) {
                m_fileTransfer.HandleFileData(inPkt);
                if (m_settings.isServer) m_network.SendPacketToGroup(inPkt, inPkt.groupId);
            }
        } else if (inPkt.type == NetMuxPacketType::KeyboardEvent) {
            if (IsPeerTrusted(peerId, inPkt.type)) {
                m_driver.SendKeyboardKey(inPkt.button, inPkt.down);
                if (m_settings.isServer) m_network.SendPacketToGroup(inPkt, inPkt.groupId);
            }
        }
    }
}

void NetMuxFramework::PerformSyncCheck() {
    if (m_settings.isServer) return;
    static double lastSyncCheck = 0;
    if (m_loopTimer.ElapsedMilliseconds() - lastSyncCheck > 500.0) {
        auto peers = m_sync.GetAllPeers();
        for (auto const& [id, peer] : peers) {
            if (id == m_localId) continue;
            Packet checkPkt = { m_localId, m_settings.groupId, m_sequenceCounter++, 0.0, NetMuxPacketType::SyncCheck, peer.normalizedX, peer.normalizedY, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
            checkPkt.button = (int)id;
            m_network.SendPacket(checkPkt);
        }
        lastSyncCheck = m_loopTimer.ElapsedMilliseconds();
    }
}

void NetMuxFramework::PerformMasterStateSync() {
    if (!m_settings.isServer) return;
    static double lastMasterSync = 0;
    if (m_loopTimer.ElapsedMilliseconds() - lastMasterSync > 100.0) {
        auto peers = m_sync.GetAllPeers();
        for (auto const& [id, peer] : peers) {
            if (id == m_localId) continue; // Skip self
            // Optimization: Only broadcast master state if position has changed
            if (m_lastMasterSyncPos.count(id) == 0 ||
                m_lastMasterSyncPos[id].first != peer.normalizedX ||
                m_lastMasterSyncPos[id].second != peer.normalizedY) {

                Packet masterPkt = { id, peer.groupId, m_sequenceCounter++, m_loopTimer.ElapsedMilliseconds(), NetMuxPacketType::MasterStateSync, peer.normalizedX, peer.normalizedY, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
                m_network.SendPacketToGroup(masterPkt, peer.groupId);
                m_lastMasterSyncPos[id] = {peer.normalizedX, peer.normalizedY};
            }
        }
        lastMasterSync = m_loopTimer.ElapsedMilliseconds();
    }
}

void NetMuxFramework::PerformLatencySync() {
    if (m_loopTimer.ElapsedMilliseconds() - m_lastSyncTime > 1000.0) {
        Packet syncPkt = { m_localId, m_settings.groupId, m_sequenceCounter++, 0.0, NetMuxPacketType::Sync, 0, 0, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
        m_network.SendPacket(syncPkt);
        m_syncTimer.Reset();
        m_lastSyncTime = m_loopTimer.ElapsedMilliseconds();
    }
    static double lastPing = 0;
    if (m_loopTimer.ElapsedMilliseconds() - lastPing > 2000.0) {
        Packet pingPkt = { m_localId, m_settings.groupId, m_sequenceCounter++, 0.0, NetMuxPacketType::Ping, 0, 0, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
        m_network.SendPacket(pingPkt);
        lastPing = m_loopTimer.ElapsedMilliseconds();
    }
    static double lastHeartbeat = 0;
    if (m_loopTimer.ElapsedMilliseconds() - lastHeartbeat > 100.0) {
        Packet hbPkt = { m_localId, m_settings.groupId, m_sequenceCounter++, 0.0, NetMuxPacketType::Heartbeat, 0, 0, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
        unsigned int now = (unsigned int)m_loopTimer.ElapsedMilliseconds();
        hbPkt.x = (int)(now & 0xFFFF);
        hbPkt.y = (int)((now >> 16) & 0xFFFF);
        m_network.SendPacket(hbPkt);
        lastHeartbeat = m_loopTimer.ElapsedMilliseconds();
    }
}

void NetMuxFramework::PerformDiscoveryBroadcast() {
    static double lastBroadcast = 0;
    if (m_settings.isServer && m_loopTimer.ElapsedMilliseconds() - lastBroadcast > 3000.0) {
        m_network.BroadcastDiscovery(5556);
        lastBroadcast = m_loopTimer.ElapsedMilliseconds();
    }
}

void NetMuxFramework::PerformPeerCleanup() {
    static double lastCleanup = 0;
    if (m_loopTimer.ElapsedMilliseconds() - lastCleanup > 5000.0) {
        std::vector<unsigned long long> pruned = m_sync.PruneInactivePeers(10000.0);
        for (auto id : pruned) {
            m_authService.ClearPeer(id);
            m_fileTransfer.CleanupPeerTransfers(id);
            m_clipboard.CleanupPeer(id);
            m_clipboardReassembly.Clear(id);
            m_whiteboardReassembly.Clear(id);   // drop any half-received stroke on peer loss
        }
        lastCleanup = m_loopTimer.ElapsedMilliseconds();
    }
}

#ifdef __linux__
void NetMuxFramework::ProcessX11Events() {
    if (!m_xDisplay) return;
    XEvent ev;
    while (XPending((Display*)m_xDisplay)) {
        XNextEvent((Display*)m_xDisplay, &ev);
        m_clipboard.HandleX11Event(&ev);
    }
}
#endif

void NetMuxFramework::PerformFileTransfer() {
    auto transfers = m_fileTransfer.GetActiveTransfers();
    for (auto const& [id, status] : transfers) {
        if (status.isOutgoing && !status.isComplete) {
            Packet pkt = { m_localId, m_settings.groupId, m_sequenceCounter++, m_loopTimer.ElapsedMilliseconds(), NetMuxPacketType::FileData, 0, 0, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
            unsigned long long targetPeer = m_fileTransfer.GetTransferPeerId(id);

            // Check if we need to send header first
            if (!m_fileTransfer.IsHeaderSent(id)) {
                if (m_fileTransfer.GetHeaderPacket(id, pkt)) {
                    if (targetPeer != 0) {
                        m_network.SendPacketToPeer(pkt, targetPeer);
                    } else {
                        m_network.SendPacket(pkt);
                    }
                    m_fileTransfer.SetHeaderSent(id, true);
                }
            } else {
                if (m_fileTransfer.GetNextChunk(id, pkt)) {
                    if (targetPeer != 0) {
                        m_network.SendPacketToPeer(pkt, targetPeer);
                    } else {
                        m_network.SendPacket(pkt);
                    }
                }
            }
        }
    }
}

void NetMuxFramework::ProcessStdinCommands() {
    // Non-blocking check for input from stdin (IPC pipe from Electron process)
#ifdef _WIN32
    HANDLE hStdin = GetStdHandle(STD_INPUT_HANDLE);
    DWORD bytesAvail = 0;
    if (hStdin == INVALID_HANDLE_VALUE || !PeekNamedPipe(hStdin, NULL, 0, NULL, &bytesAvail, NULL) || bytesAvail == 0) {
        return;
    }
#else
    fd_set readFds;
    FD_ZERO(&readFds);
    FD_SET(STDIN_FILENO, &readFds);
    timeval tv = {0, 0};
    if (select(STDIN_FILENO + 1, &readFds, NULL, NULL, &tv) <= 0) {
        return;
    }
#endif

    std::string line;
    if (std::getline(std::cin, line)) {
        if (line.empty()) return;

        std::stringstream ss(line);
        std::string cmd;
        ss >> cmd;

        // Graceful shutdown command (Section 3.B - clean stop/quit). The controlling UI (Electron
        // tray / Stop Engine) sends QUIT over stdin so we leave the run loop and let main() call
        // Shutdown() for full teardown (driver handles, sockets, overlay). This matters on Windows:
        // the parent's child.kill('SIGINT') force-terminates us via TerminateProcess and would skip
        // Shutdown(), leaking driver/network/overlay state. Setting m_running=false is idempotent
        // with the native tray-exit path and safe if Shutdown() is then called again (guarded).
        if (cmd == "QUIT" || cmd == "EXIT" || cmd == "STOP") {
            std::cout << "[Command] graceful shutdown requested; stopping run loop." << std::endl;
            m_running = false;
            return;
        }

        if (cmd == "TRANSFER") {
            std::string filePath;
            unsigned long long targetPeer = 0;
            ss >> filePath;
            if (ss >> targetPeer) {
                // targetPeer specified
            }
            if (!filePath.empty()) {
                QueueFileTransfer(filePath, targetPeer);
            }
        } else if (cmd == "RECORD") {
            // Session recording control: "RECORD start" begins capturing the outgoing
            // interaction stream; "RECORD stop" ends it. Replays are handled by
            // SessionRecorder::Load for offline debugging/demo playback.
            std::string action;
            ss >> action;
            if (action == "start") {
                m_sessionRecorder.Start();
                std::cout << "[SessionRecorder] recording started" << std::endl;
            } else if (action == "stop") {
                m_sessionRecorder.Stop();
                std::cout << "[SessionRecorder] recording stopped" << std::endl;
            } else {
                std::cout << "[SessionRecorder] usage: RECORD start|stop" << std::endl;
            }
        } else if (cmd == "DRAGSTART") {
            // Begin a file drag: DRAGSTART <file> <sizeBytes>. The UI streams this as the
            // user drags a file; DROP later resolves it to a transfer.
            std::string file;
            unsigned long long sizeBytes = 0;
            ss >> file >> sizeBytes;
            DragDropSession::FileItem item;
            item.sourcePath = file;
            item.sizeBytes = sizeBytes;
            if (!m_dragSession.BeginDrag({ item })) {
                std::cout << "[DragDrop] rejected DRAGSTART (empty/blank file or drag already active)" << std::endl;
            }
        } else if (cmd == "DRAGMOVE") {
            // Move the drag cursor: DRAGMOVE <normX> <normY> <targetPeerId> (0 = empty space).
            int nx = 0, ny = 0;
            unsigned long long targetPeer = 0;
            ss >> nx >> ny >> targetPeer;
            m_dragSession.Move(nx, ny, targetPeer);
        } else if (cmd == "DROP") {
            // Resolve the drag as a drop onto the hovered peer -> queue the real transfer.
            if (!m_dragSession.Drop()) {
                std::cout << "[DragDrop] drop rejected (must be hovering a peer with a file)" << std::endl;
            } else {
                std::vector<unsigned long long> ids;
                if (DragDropTransfer::Execute(m_fileTransfer, m_dragSession, ids)) {
                    std::cout << "[DragDrop] dropped on peer " << m_dragSession.TargetPeerId()
                              << ", queued " << ids.size() << " transfer(s)" << std::endl;
                } else {
                    std::cout << "[DragDrop] transfer failed to queue" << std::endl;
                }
                m_dragSession.Reset();
            }
        } else if (cmd == "DRAGCANCEL") {
            if (m_dragSession.Cancel()) {
                std::cout << "[DragDrop] drag cancelled" << std::endl;
            }
            m_dragSession.Reset();
        } else if (cmd == "WBPOINT") {
            // Add a point to the local peer's in-progress whiteboard stroke (WBPOINT <x> <y>).
            // The first point opens a stroke; WBEND finalizes + broadcasts it to peers.
            float x = 0, y = 0;
            ss >> x >> y;
            if (!m_whiteboard.HasOpenStroke(m_localId)) {
                Whiteboard::StrokeStyle style;  // default ink; UI can extend with color/width
                m_whiteboard.BeginStroke(m_localId, style);
            }
            m_whiteboard.AddPoint(m_localId, x, y);
        } else if (cmd == "WBEND") {
            // Finalize the local stroke and broadcast it so peers render the same ink.
            uint64_t id = m_whiteboard.EndStroke(m_localId);
            if (id == 0) {
                std::cout << "[Whiteboard] no open stroke to end" << std::endl;
            } else {
                const Whiteboard::Stroke* stroke = m_whiteboard.GetStroke(id);
                if (stroke) {
                    // Encode once, then chunk across packets (a long stroke can exceed one
                    // payload). chunkIndex/totalChunks drive reassembly on the far side.
                    auto bytes = NetMux::EncodeStroke(*stroke);
                    const size_t CHUNK = 4000;
                    int total = (int)((bytes.size() + CHUNK - 1) / CHUNK);
                    if (total == 0) total = 1;
                    for (int i = 0; i < total; ++i) {
                        size_t off = i * CHUNK;
                        size_t n = std::min(CHUNK, bytes.size() - off);
                        double now = m_loopTimer.ElapsedMilliseconds();
                        Packet pkt = { m_localId, m_settings.groupId, m_sequenceCounter++, now, NetMuxPacketType::WhiteboardStroke, 0, 0, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
                        pkt.chunkIndex = i;
                        pkt.totalChunks = total;
                        if (n > 0) memcpy(pkt.payload, bytes.data() + off, n);
                        pkt.payloadSize = (int)n;
                        m_network.SendPacket(pkt);
                    }
                    std::cout << "[Whiteboard] stroke " << id << " (" << stroke->points.size()
                              << " pts) broadcast to peers" << std::endl;
                }
            }
        } else if (cmd == "WBCLEAR") {
            // Clear the shared canvas locally (peers clear their own via the same command).
            m_whiteboard.Clear();
            std::cout << "[Whiteboard] canvas cleared (" << m_whiteboard.StrokeCount() << " strokes)" << std::endl;
        } else {
            // Fallback: route no-arg commands through the palette (HELP, CLEARHISTORY).
            // Unknown ids simply return false (no crash, no silent misroute).
            if (!m_commandPalette.Dispatch(cmd)) {
                std::cout << "[CommandPalette] unknown command: " << cmd << " (try HELP)" << std::endl;
            }
        }
    }
}

void NetMuxFramework::PerformClipboardSync() {
    static double lastCheck = 0;
    if (m_loopTimer.ElapsedMilliseconds() - lastCheck < 500.0) return;
    lastCheck = m_loopTimer.ElapsedMilliseconds();
    if (m_clipboard.HasChanged()) {
        std::string text = m_clipboard.GetText();
        double now = m_loopTimer.ElapsedMilliseconds();
        const size_t CHUNK_SIZE = 4000;
        int totalChunks = (int)((text.size() + CHUNK_SIZE - 1) / CHUNK_SIZE);
        if (totalChunks == 0) totalChunks = 1;
        for (int i = 0; i < totalChunks; ++i) {
            size_t offset = i * CHUNK_SIZE;
            size_t remaining = text.size() - offset;
            size_t currentChunkSize = std::min(CHUNK_SIZE, remaining);
            Packet pkt = { m_localId, m_settings.groupId, m_sequenceCounter++, now, NetMuxPacketType::ClipboardSync, 0, 0, 0, false, false, 0, 0, 0, false, 0, 0, 1.0f, "", 0 };
            pkt.chunkIndex = i;
            pkt.totalChunks = totalChunks;
            if (currentChunkSize > 0) memcpy(pkt.payload, text.c_str() + offset, currentChunkSize);
            pkt.payloadSize = (int)currentChunkSize;
            m_network.SendPacket(pkt);
        }
    }
}
