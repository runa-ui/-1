#!/usr/bin/env python3
"""Compare class09 thread-per-connection and class10 Boost.Asio servers.
Start the server separately. This script only launches class09 auto-clients.
"""
import argparse
import csv
from datetime import datetime
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parent

def main():
    ap = argparse.ArgumentParser(description="Compare thread vs Asio server")
    ap.add_argument("server", choices=("threads", "asio"))
    ap.add_argument("clients", type=int)
    ap.add_argument("says", type=int)
    ap.add_argument("--hold", type=int, default=5)
    a = ap.parse_args()
    if not 1 <= a.clients <= 20 or not 1 <= a.says <= 20:
        ap.error("clients=1..20, says=1..20")
    if a.clients * a.says > 400 or not 0 <= a.hold <= 10:
        ap.error("max 400 SAYs, hold=0..10 seconds")
    binary = ROOT / "chat-client10"
    if not binary.is_file():
        ap.error("Run 'sh build.sh' first to create chat-client10")
    # Class09 client supports A/B log labels, but does not switch the server.
    mode = "A" if a.server == "threads" else "B"
    name = datetime.now().strftime("%Y%m%d_%H%M%S_%f") + f"_{a.server}_n{a.clients}_r{a.says}"
    results = ROOT / "results10"
    target = results / name
    target.mkdir(parents=True)
    print("Run:", target, flush=True)
    print("Expected server", a.server, "; observe top. Hold =", a.hold, "seconds", flush=True)
    processes = []
    outs = []
    for i in range(a.clients):
        log = (target / f"console-load{i}.txt").open("w", encoding="utf8")
        outs.append(log)
        processes.append(subprocess.Popen(
            [str(binary), "--auto", f"load{i}", str(a.says), mode, str(a.hold)],
            cwd=target, stdout=log, stderr=subprocess.STDOUT))
    exit_codes = []
    for p in processes:
        try:
            exit_codes.append(p.wait(timeout=120))
        except subprocess.TimeoutExpired:
            p.kill()
            p.wait()
            exit_codes.append(124)
    for out in outs: out.close()
    rtts, starts, ends = [], [], []
    for path in target.glob("client-log-load*.csv"):
        with path.open(newline="", encoding="utf8") as f:
            for row in csv.DictReader(f):
                starts.append(int(row["send_steady_ns"]))
                ends.append(int(row["finish_steady_ns"]))
                if row["success"] == "1": rtts.append(float(row["rtt_ms"]))
    rtts.sort()
    ok = len(rtts)
    total = a.clients * a.says
    window = (max(ends) - min(starts)) / 1e6 if starts else 0.
    result = dict(run=name, server=a.server, clients=a.clients,
                  says_per_client=a.says, attempted=total,
                  success=ok, failed=total-ok,
                  avg_rtt_ms=f"{sum(rtts)/ok:.3f}" if ok else "",
                  p95_rtt_ms=f"{rtts[(95*ok+99)//100-1]:.3f}" if ok else "",
                  elapsed_ms=f"{window:.3f}",
                  throughput_req_s=f"{ok*1000/window:.2f}" if window else "0")
    for path in (target / "summary.csv", results / "all-summary.csv"):
        first = not path.exists()
        with path.open("a", newline="", encoding="utf8") as f:
            writer = csv.DictWriter(f, fieldnames=list(result))
            if first: writer.writeheader()
            writer.writerow(result)
    print(f'{a.server}: {ok}/{total} SAYs; avg={result["avg_rtt_ms"]}ms, '
          f'p95={result["p95_rtt_ms"]}ms')
    print("Summary:", results / "all-summary.csv")
    if any(c != 0 for c in exit_codes):
        print("Client errors: see console-load*.txt", file=sys.stderr)
        return 2
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
