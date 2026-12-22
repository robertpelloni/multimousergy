#pragma once
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#include <string>
#include <thread>
#include <atomic>
#include <functional>
#include <mutex>
#include <set>

/**
 * TelemetryServer - Lightweight HTTP server exposing live telemetry JSON.
 *
 * Runs on a dedicated thread, serving:
 *   GET /         -> HTML dashboard page
 *   GET /api/status -> JSON telemetry (same format as stdout)
 *
 * Why: The ui/index.html Electron webview requires Electron to run. This server
 * provides a zero-dependency browser-accessible dashboard at http://localhost:PORT.
 * The HTML page auto-refreshes via fetch() polling, giving live peer/transfer status.
 *
 * Design: Single-threaded accept loop with short-lived handler threads. Each request
 * is trivial (read line, write response, close), so no keep-alive or pipelining needed.
 * This keeps the server simple and avoids introducing a full HTTP library dependency.
 */
class TelemetryServer {
public:
    TelemetryServer();
    ~TelemetryServer();

    // Start listening on the given port. telemetryProvider is called per-request
    // to get the current JSON status string (avoids stale cached data).
    bool Start(int port, std::function<std::string()> telemetryProvider);
    void Stop();

    bool IsRunning() const { return m_running; }

    // Optional Prometheus/OpenTelemetry metrics provider for GET /metrics.
    // Rendered in Prometheus text exposition format (version 0.0.4). Set after
    // Start(); if unset, /metrics returns a 503-style empty body rather than
    // failing the route. Keeps metrics generation in the framework (single source
    // of truth alongside GetTelemetryJSON) instead of re-parsing JSON here.
    void SetMetricsProvider(std::function<std::string()> metricsProvider);

private:
    void AcceptLoop();
    void HandleClient(SOCKET client);

    // Builds the HTML dashboard page (inlined single-file, no external assets).
    std::string BuildDashboardHTML();

    SOCKET m_listenSocket;
    std::thread m_acceptThread;
    std::atomic<bool> m_running;
    // Sockets currently inside HandleClient. Stop() shuts them down so no
    // in-flight handler can block teardown past its current recv(); the set
    // is only ever touched briefly under m_clientMutex (never during I/O),
    // so Stop() may hold the lock while closing without deadlocking handlers.
    std::mutex m_clientMutex;
    std::set<SOCKET> m_clients;
    std::function<std::string()> m_provider;
    std::function<std::string()> m_metricsProvider;
    std::mutex m_providerMutex;
};
