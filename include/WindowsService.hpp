#pragma once
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <string>
#include <functional>

// WindowsService - run NetMux as a background Windows service (SCM integration).
//
// Why: the tray app is interactive, but a cross-network input-sync host is fundamentally a
// long-running background daemon that should survive logoff and start on boot. Windows
// Service Mode is that daemon: it registers with the Service Control Manager (SCM), reports
// its lifecycle (RUNNING/STOP_PENDING/STOPPED), and hosts the framework loop. Split from the
// interactive tray so the service can run headless (Session 0) while the tray remains a
// separate user-facing controller.
//
// Shape: the service *identity* and the argv->action mapping are pure and unit-testable
// without a live SCM; the SCM calls (OpenSCManager/CreateService/StartServiceCtrlDispatcher)
// are a thin adapter that genuinely needs admin + a real service database, so they are not
// unit-tested (same separation as SystemTray, whose Shell_NotifyIcon calls are also adapter
// code). The framework loop is injected as a callback so this class stays ignorant of
// NetMux's internals.

// Single source of truth for the service identity (used for install + status + event logs).
namespace NetMuxService {
    constexpr const char* kServiceName        = "NetMux";
    constexpr const char* kServiceDisplayName = "NetMux Cross-Network Input Sync";
    constexpr const char* kServiceDescription =
        "Shares mouse, keyboard, clipboard and whiteboard input across network peers as a "
        "background service with tray management and auto-start.";
}

// The action a command line maps to. `Run` = host as a service (started by SCM);
// `Console` = run interactively in a console window (dev / foreground use).
enum class ServiceAction {
    None, Help, Install, Uninstall, Start, Stop, Status, Run, Console
};

// Pure: map a command line to a service action. Recognizes both `--service-<verb>` and the
// bare `<verb>` forms (install/uninstall/start/stop/status/run/console/help). Unknown or
// empty args map to None (caller decides the default). Testable without a live SCM.
ServiceAction ParseServiceArgs(int argc, const char* const* argv);

// Pure: human-readable one-line name for an action (for logs / help output).
const char* ServiceActionName(ServiceAction action);

class WindowsService {
public:
    // --- SCM adapters (need admin + a real service database; not unit-tested) ---
    // Install the current executable as an auto-start service. Returns false + sets
    // LastError() on failure (e.g. not elevated, already installed).
    static bool Install();
    static bool Uninstall();     // Stop (if running) + delete the service registration.
    static bool Start();         // Ask the SCM to start the installed service.
    static bool Stop();          // Ask the SCM to stop the running service.
    static std::string Status(); // "not-installed" | "stopped" | "start-pending" | "running" | "stop-pending" | "unknown" | "error".

    // Host the current process as a service. `hostLoop` runs once the service reaches
    // RUNNING and is expected to return (or check IsStopRequested()) when it should end.
    // Blocks in the SCM dispatcher until the service stops. Returns false if the process
    // was not started by the SCM (caller should fall back to console mode).
    static bool RunAsService(const std::function<void()>& hostLoop);

    // True while the SCM has requested a stop; a hosted loop should poll this to exit cleanly.
    static bool IsStopRequested();

    // Most recent SCM error code (GetLastError after a failed adapter call), for reporting.
    static unsigned long LastError();
};

#endif // _WIN32
