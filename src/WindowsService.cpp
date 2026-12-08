#include "WindowsService.hpp"
#ifdef _WIN32

#include <cctype>   // ::tolower for argv normalization

// ---------------------------------------------------------------------------
// Pure core (unit-testable without a live SCM)
// ---------------------------------------------------------------------------

ServiceAction ParseServiceArgs(int argc, const char* const* argv) {
    // argv[0] is the program name; scan the rest. Accept both `--service-<verb>` and the
    // bare `<verb>`, case-insensitively, so `NetMux.exe install` and `NetMux.exe --service-install`
    // both work. First recognized verb wins (an operator never passes two).
    for (int i = 1; i < argc; ++i) {
        if (argv[i] == nullptr) continue;
        std::string a = argv[i];
        // Normalize: strip a leading "--service-" or "--" and lowercase.
        if (a.rfind("--service-", 0) == 0) a = a.substr(10);
        else if (a.rfind("--", 0) == 0) a = a.substr(2);
        for (auto& c : a) c = (char)::tolower((unsigned char)c);

        if (a == "install")   return ServiceAction::Install;
        if (a == "uninstall" || a == "remove") return ServiceAction::Uninstall;
        if (a == "start")     return ServiceAction::Start;
        if (a == "stop")      return ServiceAction::Stop;
        if (a == "status")    return ServiceAction::Status;
        if (a == "run" || a == "service") return ServiceAction::Run;
        if (a == "console" || a == "foreground") return ServiceAction::Console;
        if (a == "help" || a == "-h" || a == "?") return ServiceAction::Help;
    }
    return ServiceAction::None;
}

const char* ServiceActionName(ServiceAction action) {
    switch (action) {
        case ServiceAction::None:     return "none";
        case ServiceAction::Help:     return "help";
        case ServiceAction::Install:  return "install";
        case ServiceAction::Uninstall:return "uninstall";
        case ServiceAction::Start:    return "start";
        case ServiceAction::Stop:     return "stop";
        case ServiceAction::Status:   return "status";
        case ServiceAction::Run:      return "run";
        case ServiceAction::Console:  return "console";
    }
    return "unknown";
}

// ---------------------------------------------------------------------------
// SCM adapter (needs admin + a real service database)
// ---------------------------------------------------------------------------

// Globals the service control handler uses to signal lifecycle to the hosted loop. A manual-
// reset event lets the hosted loop poll IsStopRequested() and shut down cleanly on STOP.
static SERVICE_STATUS_HANDLE g_statusHandle = nullptr;
static SERVICE_STATUS        g_status = {};
static HANDLE                g_stopEvent = nullptr;
static std::function<void()> g_hostLoop;
static unsigned long         g_lastError = 0;

unsigned long WindowsService::LastError() { return g_lastError; }

bool WindowsService::IsStopRequested() {
    return g_stopEvent != nullptr && WaitForSingleObject(g_stopEvent, 0) == WAIT_OBJECT_0;
}

// Report the current service state to the SCM (with a checkpoint/WaitHint while pending so
// the SCM doesn't kill us during slow start/stop).
static void ReportStatus(DWORD state, DWORD win32Exit = NO_ERROR, DWORD waitHintMs = 0) {
    static DWORD checkpoint = 1;
    g_status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    g_status.dwCurrentState = state;
    g_status.dwWin32ExitCode = win32Exit;
    g_status.dwServiceSpecificExitCode = 0;
    if (state == SERVICE_START_PENDING || state == SERVICE_STOP_PENDING) {
        g_status.dwCheckPoint = checkpoint++;
        g_status.dwWaitHint = waitHintMs;
    } else {
        g_status.dwCheckPoint = 0;
        g_status.dwWaitHint = 0;
    }
    if (g_statusHandle) SetServiceStatus(g_statusHandle, &g_status);
}

// Service control handler: only STOP (and SHUTDOWN) matter for a headless input host.
static void WINAPI ServiceCtrlHandler(DWORD control) {
    switch (control) {
        case SERVICE_CONTROL_STOP:
        case SERVICE_CONTROL_SHUTDOWN:
            ReportStatus(SERVICE_STOP_PENDING, NO_ERROR, 5000);
            if (g_stopEvent) SetEvent(g_stopEvent);
            break;
        default:
            break;
    }
}

// ServiceMain: the SCM calls this on a fresh thread once StartServiceCtrlDispatcher runs.
static void WINAPI ServiceMain(DWORD /*argc*/, LPSTR* /*argv*/) {
    g_statusHandle = RegisterServiceCtrlHandlerA(NetMuxService::kServiceName, ServiceCtrlHandler);
    if (!g_statusHandle) return;

    g_stopEvent = CreateEventA(nullptr, TRUE /*manual-reset*/, FALSE /*initial*/, nullptr);
    ReportStatus(SERVICE_START_PENDING, NO_ERROR, 5000);
    ReportStatus(SERVICE_RUNNING);

    // Run the injected host loop on the service thread; it should return when done or when
    // IsStopRequested() turns true after a STOP control arrives.
    if (g_hostLoop) g_hostLoop();

    if (g_stopEvent) { CloseHandle(g_stopEvent); g_stopEvent = nullptr; }
    ReportStatus(SERVICE_STOPPED);
}

// Resolve the current executable's absolute path (needed so Install points at us).
static std::string CurrentExePath() {
    char buf[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, buf, MAX_PATH);
    return std::string(buf);
}

bool WindowsService::Install() {
    std::string exe = CurrentExePath();
    SC_HANDLE scm = OpenSCManagerA(nullptr, nullptr, SC_MANAGER_CREATE_SERVICE);
    if (!scm) { g_lastError = GetLastError(); return false; }

    // Auto-start so the host comes up on boot; own-process so it gets its own ServiceMain.
    SC_HANDLE svc = CreateServiceA(
        scm, NetMuxService::kServiceName, NetMuxService::kServiceDisplayName,
        SERVICE_ALL_ACCESS, SERVICE_WIN32_OWN_PROCESS, SERVICE_AUTO_START,
        SERVICE_ERROR_NORMAL, exe.c_str(), nullptr, nullptr, nullptr, nullptr, nullptr);
    if (!svc) { g_lastError = GetLastError(); CloseServiceHandle(scm); return false; }

    // Best-effort description (not fatal if it fails).
    SERVICE_DESCRIPTIONA desc;
    desc.lpDescription = (LPSTR)NetMuxService::kServiceDescription;
    ChangeServiceConfig2A(svc, SERVICE_CONFIG_DESCRIPTION, &desc);

    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    return true;
}

bool WindowsService::Uninstall() {
    SC_HANDLE scm = OpenSCManagerA(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) { g_lastError = GetLastError(); return false; }
    SC_HANDLE svc = OpenServiceA(scm, NetMuxService::kServiceName, SERVICE_ALL_ACCESS);
    if (!svc) { g_lastError = GetLastError(); CloseServiceHandle(scm); return false; }

    // Try to stop it first (ignore failure - it may already be stopped); deletion is what matters.
    SERVICE_STATUS st;
    ControlService(svc, SERVICE_CONTROL_STOP, &st);
    BOOL ok = DeleteService(svc);
    if (!ok) g_lastError = GetLastError();

    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    return ok == TRUE;
}

bool WindowsService::Start() {
    SC_HANDLE scm = OpenSCManagerA(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) { g_lastError = GetLastError(); return false; }
    SC_HANDLE svc = OpenServiceA(scm, NetMuxService::kServiceName, SERVICE_START);
    if (!svc) { g_lastError = GetLastError(); CloseServiceHandle(scm); return false; }
    BOOL ok = StartServiceA(svc, 0, nullptr);
    if (!ok) g_lastError = GetLastError();
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    return ok == TRUE;
}

bool WindowsService::Stop() {
    SC_HANDLE scm = OpenSCManagerA(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) { g_lastError = GetLastError(); return false; }
    SC_HANDLE svc = OpenServiceA(scm, NetMuxService::kServiceName, SERVICE_STOP);
    if (!svc) { g_lastError = GetLastError(); CloseServiceHandle(scm); return false; }
    SERVICE_STATUS st;
    BOOL ok = ControlService(svc, SERVICE_CONTROL_STOP, &st);
    if (!ok) g_lastError = GetLastError();
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    return ok == TRUE;
}

std::string WindowsService::Status() {
    SC_HANDLE scm = OpenSCManagerA(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) { g_lastError = GetLastError(); return "error"; }
    SC_HANDLE svc = OpenServiceA(scm, NetMuxService::kServiceName, SERVICE_QUERY_STATUS);
    if (!svc) {
        g_lastError = GetLastError();
        CloseServiceHandle(scm);
        // Not-found is a normal "not installed", not an error.
        return (GetLastError() == ERROR_SERVICE_DOES_NOT_EXIST) ? "not-installed" : "error";
    }
    SERVICE_STATUS_PROCESS ssp = {};
    DWORD bytesNeeded = 0;
    std::string result = "unknown";
    if (QueryServiceStatusEx(svc, SC_STATUS_PROCESS_INFO, (LPBYTE)&ssp, sizeof(ssp), &bytesNeeded)) {
        switch (ssp.dwCurrentState) {
            case SERVICE_STOPPED:       result = "stopped"; break;
            case SERVICE_START_PENDING: result = "start-pending"; break;
            case SERVICE_STOP_PENDING:  result = "stop-pending"; break;
            case SERVICE_RUNNING:       result = "running"; break;
            default:                    result = "unknown"; break;
        }
    } else {
        g_lastError = GetLastError();
        result = "error";
    }
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    return result;
}

bool WindowsService::RunAsService(const std::function<void()>& hostLoop) {
    g_hostLoop = hostLoop;
    // Table maps the service name to its ServiceMain. StartServiceCtrlDispatcher blocks
    // until the service stops; it returns FALSE (with ERROR_FAILED_SERVICE_CONTROLLER_CONNECT)
    // when the process was launched interactively rather than by the SCM - the caller then
    // falls back to console mode.
    SERVICE_TABLE_ENTRYA table[] = {
        { (LPSTR)NetMuxService::kServiceName, ServiceMain },
        { nullptr, nullptr }
    };
    BOOL ok = StartServiceCtrlDispatcherA(table);
    if (!ok) g_lastError = GetLastError();
    return ok == TRUE;
}

#endif // _WIN32
