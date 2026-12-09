import sys
from urllib.parse import urlparse
try:
    from playwright.sync_api import sync_playwright
except Exception as e:
    print("PLAYWRIGHT_IMPORT_ERROR:", e); sys.exit(2)

BASE = "http://127.0.0.1:7779"
results = {}   # label -> {route, status, console[], errors[], failed[]}
console_all = []
page_errors = []
failed_reqs = []

def attach_or_launch(p):
    try:
        b = p.chromium.connect_over_cdp("http://127.0.0.1:9222")
        ctx = b.contexts[0] if b.contexts else b.new_context()
        page = ctx.new_page()
        return b, page, "cdp"
    except Exception as e:
        print("CDP_ATTACH_FAILED:", e, "-> launching isolated browser")
        b = p.chromium.launch()
        page = b.new_page()
        return b, page, "isolated"

def wire(page, bucket):
    page.on("console", lambda m: (console_all.append((bucket, m.type, m.text)),
                                  results[bucket]["console"].append(f"{m.type}: {m.text}") if m.type in ("error","warning","assert") else None))
    page.on("pageerror", lambda e: (page_errors.append((bucket, str(e))),
                                    results[bucket]["errors"].append(str(e))))
    def on_reqfail(r):
        failed_reqs.append((bucket, r.url, r.failure))
        results[bucket]["failed"].append(f"{r.url} :: {r.failure}")
    page.on("requestfailed", on_reqfail)

def audit(page, route, label):
    entry = {"route": route, "status": "?", "console": [], "errors": [], "failed": []}
    results[label] = entry
    try:
        resp = page.goto(route, wait_until="networkidle", timeout=15000)
        entry["status"] = str(resp.status) if resp else "no-response"
        page.wait_for_timeout(400)
    except Exception as e:
        entry["status"] = "NAV-ERROR"
        entry["errors"].append(f"nav: {e}")
    return entry

with sync_playwright() as p:
    b, page, mode = attach_or_launch(p)
    print(f"# audit-mode: {mode}")
    wire(page, "/dashboard")

    # 1) audit the dashboard root and discover its nav/tab routes
    audit(page, BASE + "/dashboard", "/dashboard")
    links = set()
    try:
        hrefs = page.eval_on_selector_all("a[href]", "els => els.map(e => e.getAttribute('href'))")
        for h in hrefs:
            if not h: continue
            if h.startswith("/"):
                links.add(BASE + h.split("#")[0])
            elif h.startswith(BASE):
                links.add(h.split("#")[0])
        # tab buttons / query-param routes present in the SPA
        qs = page.eval_on_selector_all("[data-tab],[href^='?tab='],[href*='tab=']",
            "els => els.map(e => e.getAttribute('href')||e.getAttribute('data-tab'))")
        for q in qs:
            if q and "tab=" in q:
                links.add(BASE + "/dashboard" + (q if q.startswith("?") else "?tab=" + q))
    except Exception as e:
        print("# link-discovery-error:", e)

    # 2) crawl discovered internal routes (dedup, cap for sanity)
    ordered = sorted(links)
    print(f"# discovered internal routes: {len(ordered)}")
    for i, url in enumerate(ordered[:12]):
        label = urlparse(url).path + (("?" + urlparse(url).query) if urlparse(url).query else "")
        if label == "/dashboard":
            continue
        wire(page, label)
        audit(page, url, label)

    # 3) report
    print("\n# ==== COVERAGE MATRIX (Local Edge CDP) ====")
    for label, e in results.items():
        nerr = len(e["console"]) + len(e["errors"]) + len(e["failed"])
        verdict = "PASS" if (e["status"] in ("200","204") and nerr == 0) else ("WARN" if e["status"] in ("200","204","304") else "FAIL")
        print(f"  [{verdict}] {e['status']:>4}  {label}  (console={len(e['console'])} pageerr={len(e['errors'])} reqfail={len(e['failed'])})")

    print("\n# ==== CONSOLE ERRORS/WARNINGS ====")
    any_c = False
    for label, e in results.items():
        for c in e["console"]:
            any_c = True; print(f"  {label} :: {c[:180]}")
    if not any_c: print("  (none)")

    print("\n# ==== UNCAUGHT PAGE EXCEPTIONS ====")
    any_e = False
    for label, e in results.items():
        for x in e["errors"]:
            any_e = True; print(f"  {label} :: {x[:220]}")
    if not any_e: print("  (none)")

    print("\n# ==== FAILED REQUESTS (network) ====")
    any_f = False
    for label, e in results.items():
        for f in e["failed"]:
            any_f = True; print(f"  {label} :: {f[:180]}")
    if not any_f: print("  (none)")

    # close only the page we opened (never the user's tabs); don't kill shared CDP browser
    try:
        if mode == "cdp":
            page.close()
        else:
            b.close()
    except Exception:
        pass
