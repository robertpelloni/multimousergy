from collections import Counter
from playwright.sync_api import sync_playwright

BASE = "http://127.0.0.1:7779"
failed = []          # (url, failure, status)
console_err = []     # console error texts
resp_codes = Counter()

def on_reqfail(r):
    failed.append((r.url, str(r.failure), "failed"))
def on_resp(r):
    if r.status >= 400:
        resp_codes[(r.status, r.url.split("?")[0])] += 1
def on_console(m):
    if m.type == "error":
        console_err.append(m.text)

with sync_playwright() as p:
    b = p.chromium.launch()
    page = b.new_page()
    page.on("requestfailed", on_reqfail)
    page.on("response", on_resp)
    page.on("console", on_console)
    try:
        page.goto(BASE + "/dashboard", wait_until="networkidle", timeout=20000)
    except Exception as e:
        print("# nav note:", e)
    page.wait_for_timeout(1500)
    b.close()

print("=== HTTP >=400 RESPONSES (status :: path, count) ===")
for (status, path), n in resp_codes.most_common(30):
    print(f"  {status}  x{n:<3} {path}")
if not resp_codes:
    print("  (none)")

print("\n=== FAILED REQUESTS (url :: failure) ===")
cu = Counter(u for u,_,_ in failed)
for url, n in cu.most_common(30):
    f = [f for u,_,f in [(u,f,f) for u,f,_ in failed] if u==url]
    print(f"  x{n:<3} {url[:110]}")
if not failed:
    print("  (none)")

print("\n=== UNIQUE CONSOLE ERROR BODIES ===")
for t, n in Counter(console_err).most_common(10):
    print(f"  x{n:<3} {t[:140]}")
if not console_err:
    print("  (none)")
