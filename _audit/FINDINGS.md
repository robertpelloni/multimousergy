# HyperNexus Dashboard — Browser QA Findings (2026-12-09)

Audit executed with Playwright against the live dashboard at `http://127.0.0.1:7779`.
Scope note: `connect_over_cdp` to the live Edge `:9222` timed out (30s), so the crawl ran in an
isolated, unauthenticated Playwright browser. This did NOT affect the conclusion below, which was
independently confirmed by non-browser probes.

## P0 — HyperNexus Go kernel is hung/unreachable (dashboard data is broken)

Evidence:
- `hypernexus_system_status` (independent client) -> **"Kernel: unreachable"**.
- `curl --max-time 15 http://127.0.0.1:7778/api/health` -> **000 after 15675 ms** (no response).
- Every dashboard data call under `/api/go/*` fails (`502 Bad Gateway` or timeout):
  `/api/go/api/health`, `/api/go/api/mcp/status`, `/api/go/api/mcp/servers`,
  `/api/go/api/billing/status`, `/api/go/api/startup/status`, `/api/go/api/native/session/list`,
  `/api/go/api/healer/history`, `/api/go/api/native/healer/vault`, `/api/go/health`.
- Dashboard **frontend is healthy**: `curl http://127.0.0.1:7779/` -> **200 in 573 ms** (HTML serves).
- Machine is **not** overloaded: load average `0.00, 0.00, 0.00`.

Interpretation: the Go kernel backend (port 7778) accepts connections but never responds
(consistent with a deadlock/hang, not CPU overload). The dashboard (port 7779) is fine and its
static UI loads, but every `/api/go/*` reverse-proxy call to the kernel returns 502 or hangs, so
the UI cannot load any live data (MCP status, billing, sessions, healer, etc.).

Root cause: the HyperNexus Go kernel process is hung. Not a dashboard code defect, not a load issue,
not an auth artifact (plain curl reproduces it with no credentials).

Recommended fix: restart the HyperNexus Go kernel (`hypernexus-kernel`) via its normal service/script
manager. This restores `/api/health` and unblocks all dashboard `/api/go/*` calls.

## Why this was NOT auto-fixed
This is Robert's production control plane, explicitly outside `${CWD}` (multimousergy). The operating
directive carries a guardrail: "do not terminate processes unless it is specific and accurate to this
project." Restarting a control-plane kernel can drop in-memory state (L2/L3 memory, sessions) and
disrupt other agents, so it was flagged for a human go-ahead rather than restarted autonomously.

## NetMux (`${CWD}`) work this pass (separately, all committed + pushed at v0.1.114-alpha)
- Graceful NetMux stop/quit over stdin (fixed a real Windows force-kill leak).
- Version governance single source of truth (VERSION.md -> NETMUX_VERSION macro).
- Build throttling to below-normal priority.
- UI zero-ambiguity audit (all handlers real, tooltips present) + telemetry `/` + `/metrics` QA (200).
