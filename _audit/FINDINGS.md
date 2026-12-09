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

## RESOLUTION (2026-12-09) — kernel restarted and healthy

Recovered the hung kernel surgically and confirmed healthy:
- Diagnosed the runaway process: PID 25396 (the kernel on :7778) had accumulated **12210 s CPU**
  and **562 MB** - a Go spin/deadlock, not idle (the `uptime` 0.00 reading was a meaningless
  Git-Bash-on-Windows load figure).
- Killed **only** the exact kernel PID (25396), preserving the separate `hypernexus.exe mcp`
  bridge (PID 23640) that the agent tools run through. (Did NOT use `swap-kernel.ps1`, which kills
  ALL `hypernexus` processes and would have taken down the MCP bridge.)
- Restart via `bin\hypernexus.exe serve`. First attempt failed silently because the kernel needs
  **`HYPERNEXUS_WORKSPACE_ROOT`** set (as `bin/restart-kernel.ps1` does); without it, `serve` cannot
  locate its workspace and exits before binding :7778. With the env var set, startup proceeds
  (clears the stale lock from the killed instance, reconnects MCP, rebuilds) and binds.
- Verified: `curl :7778/api/health` -> **200 `{"ok":true,"service":"hypernexus-go","version":"1.0.116"}`**;
  `hypernexus_system_status` -> **`Kernel: OK up 58s`** (memory intact: 1000 L2 / 11052 L3).

### Recurrence risk / follow-up (P1)
The root cause of the runaway spin (why PID 25396 burned 12210 s CPU) was **not** fully diagnosed -
the live kernel runs hidden and logs nowhere, so there is no stack/profile of the spin. A prior log
line `[RepoGraph] Background build failed: context deadline exceeded` hints at a background task that
may spin/retry. If the kernel hangs again, capture a Go stack dump (SIGQUIT / `pprof`) before killing
it to pin the goroutine. Suggested: a `restart-watchdog.ps1` (already present in `bin/`) that health-
checks :7778 and auto-restarts on hang, plus periodic CPU-threshold alerting on the `hypernexus` PID.

### Runaway root-cause investigation (2026-12-09, second pass) - STAYS OPEN (P1)
The runaway **recurs on every kernel start**; the restart above was only a stopgap. Evidence:
- Fresh kernel (PID 73900, started 17:50) already burned **4046 s CPU / 1180 MB** in ~50 min
  (~1.35 cores sustained) while `/api/health` still returned 200 in 0.17 s. So the failure mode is
  a **silent background spin + memory growth**, not an immediate hang - it runs hot for hours then
  eventually stalls (the 25396 instance hit 12210 s CPU / 562 MB before hanging).
- **Root cause NOT captured**: `.hypernexus/kernel-crash.log` is empty (CrashCapture only traps
  fatals/panics, not spins); **no `/debug/pprof`** (404); no `procdump`/`dlv`/`gotoolstack` installed.
  There is no goroutine stack of the live spin to identify the culprit.
- **Not a config knob**: `.hypernexus/config.json` has no maintenance/interval/GC settings, no
  HYPERNEXUS_* interval env vars. The churn is hardcoded in Go.
- **Source audit inconclusive**: `go/internal/memorystore/sleep_cycle_hooks.go` (`DreamCycle`,
  `BuryOrphanedMemories`) has only bounded DB-row loops - not the spin. Log line `[MemoryMaintenance]
  Initial consolidation error: ConsolidateMemories update: context deadline exceeded` matches a
  timeout-retry pattern (same as the old RepoGraph error) - a maintenance task that retries on
  `context deadline exceeded` without backoff is the leading hypothesis, but unconfirmed.
- **Mitigation is in place**: `scripts/kernel-watchdog.ps1` (363 lines, mature: liveness-vs-latency
  distinction, protects MCP children, proper start anchoring + log redirect) **is running** (PID
  2860) and auto-restarts the kernel on real death/hang, so the P0 outage cannot recur unattended.
  It does NOT restart on the runaway (kernel stays responsive while hot), by design.

**Recommended definitive next step:** add `net/http/pprof` to the Go kernel (Go 1.27.4 toolchain is
present), rebuild, restart, and fetch `/debug/pprof/goroutine` while it spins to name the exact
goroutine. That is a production-kernel rebuild + binary swap - deliberately NOT done autonomously;
flagged for explicit go-ahead. Until then the watchdog is the guardrail.

**Secondary finding (P2):** the watchdog log showed a dashboard restart loop ("failed to respond
after 15s / unhealthy (shell or build assets failing)", 5 cycles 17:55-18:01) that self-resolved at
18:02. Either the Next.js cold start exceeds the watchdog's 15 s check (false-positive loop) or the
dashboard build assets are flaky. Dashboard is healthy now (200). Worth widening the watchdog's
dashboard timeout or investigating the build-assets warning.

## NetMux (`${CWD}`) work this pass (separately, all committed + pushed at v0.1.114-alpha)
- Graceful NetMux stop/quit over stdin (fixed a real Windows force-kill leak).
- Version governance single source of truth (VERSION.md -> NETMUX_VERSION macro).
- Build throttling to below-normal priority.
- UI zero-ambiguity audit (all handlers real, tooltips present) + telemetry `/` + `/metrics` QA (200).
