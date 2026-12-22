#include "TelemetryServer.hpp"

#ifdef _WIN32
#include <iostream>
#include <sstream>
#include <cstring>

#pragma comment(lib, "ws2_32.lib")

// Persistent status HTML page. Uses fetch() polling every 500ms to update the
// dashboard without page reload. Kept as a single inlined string so the server
// has zero external asset dependencies (no file reads at request time).
static const char* DASHBOARD_HTML = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<title>MultiMousergy Telemetry</title>
<style>
  body { font-family: 'Segoe UI', Arial, sans-serif; background: #1a1a2e; color: #e0e0e0; margin: 20px; }
  h1 { color: #00d4ff; font-size: 1.4em; }
  .grid { display: grid; grid-template-columns: 1fr 1fr; gap: 16px; margin-top: 16px; }
  .card { background: #16213e; border-radius: 8px; padding: 16px; border: 1px solid #0f3460; }
  .card h2 { color: #00d4ff; font-size: 1em; margin: 0 0 8px 0; }
  table { width: 100%; border-collapse: collapse; font-size: 0.85em; }
  th { text-align: left; color: #888; padding: 4px 8px; border-bottom: 1px solid #0f3460; }
  td { padding: 4px 8px; border-bottom: 1px solid #1a1a3e; }
  .ok { color: #4caf50; } .warn { color: #ff9800; } .err { color: #f44336; }
  .badge { display: inline-block; padding: 2px 8px; border-radius: 10px; font-size: 0.8em; }
  .badge.connected { background: #1b5e20; color: #4caf50; }
  .badge.blocked { background: #b71c1c; color: #f44336; }
  .badge.selecting { background: #e65100; color: #ff9800; }
  #status { margin-top: 8px; font-size: 0.85em; color: #888; }
  .empty { color: #666; font-style: italic; }
</style>
</head>
<body>
<h1>MultiMousergy Live Telemetry</h1>
<div id="status">Connecting...</div>
<div class="grid">
  <div class="card">
    <h2>Peers (<span id="peerCount">0</span>)</h2>
    <table>
      <thead><tr><th>ID</th><th>Position</th><th>Latency</th><th>Drift</th><th>State</th></tr></thead>
      <tbody id="peerBody"><tr><td colspan="5" class="empty">No peers connected</td></tr></tbody>
    </table>
  </div>
  <div class="card">
    <h2>File Transfers (<span id="transferCount">0</span>)</h2>
    <table>
      <thead><tr><th>File</th><th>Progress</th><th>Direction</th><th>Status</th></tr></thead>
      <tbody id="transferBody"><tr><td colspan="4" class="empty">No active transfers</td></tr></tbody>
    </table>
  </div>
</div>
<script>
async function poll() {
  try {
    const r = await fetch('/api/status');
    const d = await r.json();
    document.getElementById('status').textContent = 'Updated: ' + new Date().toLocaleTimeString();
    // Peers
    const pb = document.getElementById('peerBody');
    document.getElementById('peerCount').textContent = d.peers.length;
    if (d.peers.length === 0) {
      pb.innerHTML = '<tr><td colspan="5" class="empty">No peers connected</td></tr>';
    } else {
      pb.innerHTML = d.peers.map(p => {
        let state = '<span class="badge connected">OK</span>';
        if (p.isConflictBlocked) state = '<span class="badge blocked">BLOCKED</span>';
        else if (p.isSelecting) state = '<span class="badge selecting">SELECTING</span>';
        return '<tr><td>' + p.id + '</td><td>' + p.x + ', ' + p.y + '</td><td>' + p.latency + 'ms</td><td>' + p.drift + '</td><td>' + state + '</td></tr>';
      }).join('');
    }
    // Transfers
    const tb = document.getElementById('transferBody');
    document.getElementById('transferCount').textContent = d.transfers.length;
    if (d.transfers.length === 0) {
      tb.innerHTML = '<tr><td colspan="4" class="empty">No active transfers</td></tr>';
    } else {
      tb.innerHTML = d.transfers.map(t => {
        const dir = t.isOutgoing ? 'OUT' : 'IN';
        const st = t.isComplete ? '<span class="ok">Complete</span>' : (t.error ? '<span class="err">Error ' + t.error + '</span>' : '<span class="warn">Active</span>');
        return '<tr><td>' + t.filename + '</td><td>' + Math.round(t.progress * 100) + '%</td><td>' + dir + '</td><td>' + st + '</td></tr>';
      }).join('');
    }
  } catch(e) {
    document.getElementById('status').textContent = 'Disconnected: ' + e.message;
  }
}
poll();
setInterval(poll, 500);
</script>
</body>
</html>)HTML";

TelemetryServer::TelemetryServer()
    : m_listenSocket(INVALID_SOCKET), m_running(false) {}

TelemetryServer::~TelemetryServer() {
    Stop();
}

bool TelemetryServer::Start(int port, std::function<std::string()> telemetryProvider) {
    m_provider = telemetryProvider;

    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        std::cerr << "[TelemetryServer] WSAStartup failed." << std::endl;
        return false;
    }

    m_listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (m_listenSocket == INVALID_SOCKET) return false;

    // Allow quick restart after crash — avoids "address already in use" on next run.
    int opt = 1;
    setsockopt(m_listenSocket, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK); // localhost only — no external exposure
    addr.sin_port = htons((u_short)port);

    if (bind(m_listenSocket, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "[TelemetryServer] Bind failed on port " << port << std::endl;
        closesocket(m_listenSocket);
        m_listenSocket = INVALID_SOCKET;
        return false;
    }

    // Backlog sized for a real browser: document + favicon + 500ms fetch
    // polls can hold several concurrent connections per host.
    if (listen(m_listenSocket, 16) == SOCKET_ERROR) {
        closesocket(m_listenSocket);
        m_listenSocket = INVALID_SOCKET;
        return false;
    }

    m_running = true;
    m_acceptThread = std::thread(&TelemetryServer::AcceptLoop, this);
    std::cout << "[TelemetryServer] Dashboard at http://localhost:" << port << "/" << std::endl;
    return true;
}

void TelemetryServer::SetMetricsProvider(std::function<std::string()> metricsProvider) {
    // Guarded by the same mutex as m_provider since HandleClient reads both
    // under one lock. Set after Start() so a single lock covers lifecycle.
    std::lock_guard<std::mutex> lock(m_providerMutex);
    m_metricsProvider = std::move(metricsProvider);
}

void TelemetryServer::Stop() {
    if (!m_running) return;
    m_running = false;
    // Wake the accept loop deterministically: shutdown() unblocks a thread
    // parked in accept() on Windows; closesocket alone is not guaranteed to.
    // Then close every in-flight client socket so a handler stuck in recv()
    // (browsers hold dashboard poll connections open) returns at once instead
    // of riding out the 5s receive timeout during teardown.
    {
        std::lock_guard<std::mutex> lock(m_clientMutex);
        if (m_listenSocket != INVALID_SOCKET) {
            ::shutdown(m_listenSocket, SD_BOTH);
            closesocket(m_listenSocket);
            m_listenSocket = INVALID_SOCKET;
        }
        for (SOCKET s : m_clients) {
            ::shutdown(s, SD_BOTH);
            closesocket(s);
        }
        m_clients.clear();
    }
    if (m_acceptThread.joinable()) m_acceptThread.join();
    WSACleanup();
    std::cout << "[TelemetryServer] Stopped." << std::endl;
}

void TelemetryServer::AcceptLoop() {
    while (m_running) {
        SOCKET client = accept(m_listenSocket, nullptr, nullptr);
        if (client == INVALID_SOCKET) {
            if (!m_running) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }
        // Handle inline — requests are trivial (single GET, immediate response).
        // Spawning threads per request would be overhead for this read-only endpoint.
        HandleClient(client);
    }
}

void TelemetryServer::HandleClient(SOCKET client) {
    // Bound every client interaction: browsers open speculative/preconnect
    // sockets that may sit idle, and a blocking recv() on one would wedge the
    // single-threaded accept loop for all later requests. 5s is generous for
    // loopback; anything slower is closed, never waited on.
    // Registered so Stop() can force it home during teardown (see Stop()).
    {
        std::lock_guard<std::mutex> lock(m_clientMutex);
        m_clients.insert(client);
    }
    DWORD recvTimeoutMs = 5000;
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, (const char*)&recvTimeoutMs,
               sizeof(recvTimeoutMs));
    // Drain the full HTTP request headers BEFORE responding. Closing a socket
    // with unread received bytes makes Windows send RST instead of FIN, which
    // browsers surface as net::ERR_CONNECTION_RESET on the reused keep-alive
    // connection (curl's tiny requests fit in one recv, which is why only real
    // browsers saw the dashboard poll fail). Cap the read so hostile input
    // cannot grow the buffer without bound.
    std::string request;
    request.reserve(2048);
    char buf[2048];
    bool headersComplete = false;
    while (request.size() < 65536) {
        int received = recv(client, buf, sizeof(buf), 0);
        if (received <= 0) break;
        request.append(buf, (size_t)received);
        if (request.find("\r\n\r\n") != std::string::npos) {
            headersComplete = true;
            break;
        }
    }
    if (!headersComplete) {
        std::lock_guard<std::mutex> lock(m_clientMutex);
        m_clients.erase(client);
        closesocket(client);
        return;
    }

    // Parse the request line ("METHOD SP PATH SP VERSION"). Substring matching
    // is not enough here: a hostile path can embed "GET /api/status" verbatim.
    std::string method, path;
    size_t eol = request.find("\r\n");
    {
        std::istringstream requestLine(request.substr(0, eol));
        requestLine >> method >> path;
    }

    std::string response;
    std::string contentType = "text/plain";
    std::string status = "200 OK";

    if (method == "GET" && path == "/metrics") {
        // Prometheus text exposition format (version 0.0.4). Scraped by
        // Prometheus / OpenTelemetry collectors. Kept in the same single-request
        // pattern as /api/status: generate on demand so gauges reflect live state.
        contentType = "text/plain; version=0.0.4; charset=utf-8";
        std::lock_guard<std::mutex> lock(m_providerMutex);
        response = m_metricsProvider ? m_metricsProvider() : "# metrics provider not configured\n";
    } else if (method == "GET" && path == "/api/status") {
        contentType = "application/json";
        std::lock_guard<std::mutex> lock(m_providerMutex);
        response = m_provider ? m_provider() : "{}";
    } else if (method == "GET" && (path == "/" || path == "/index.html")) {
        contentType = "text/html; charset=utf-8";
        response = DASHBOARD_HTML;
    } else if (method == "GET" && path == "/favicon.ico") {
        // Browsers fetch /favicon.ico unprompted on every dashboard load; a
        // 404 body for it surfaces as a console error in DevTools while
        // proving nothing. Answer 204 so the console stays clean.
        status = "204 No Content";
        response = "";
    } else {
        status = "404 Not Found";
        response = "Not Found";
    }

    std::ostringstream oss;
    oss << "HTTP/1.1 " << status << "\r\n"
        << "Content-Type: " << contentType << "\r\n"
        << "Content-Length: " << response.size() << "\r\n"
        << "Access-Control-Allow-Origin: *\r\n"
        << "Connection: close\r\n"
        << "\r\n"
        << response;

    // Loop the send: a single send() may write partial bytes.
    std::string httpResponse = oss.str();
    size_t sentTotal = 0;
    while (sentTotal < httpResponse.size()) {
        int sent = send(client, httpResponse.c_str() + sentTotal,
                        (int)(httpResponse.size() - sentTotal), 0);
        if (sent <= 0) break;
        sentTotal += (size_t)sent;
    }
    {
        std::lock_guard<std::mutex> lock(m_clientMutex);
        m_clients.erase(client);
    }
    closesocket(client);
}

#endif // _WIN32
