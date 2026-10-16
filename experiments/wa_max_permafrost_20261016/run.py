from pathlib import Path
import argparse
import concurrent.futures
import hashlib
import json
import os
import subprocess
import time

OUT = Path(__file__).resolve().parent
parser = argparse.ArgumentParser()
parser.add_argument("label", choices=["observer_current"])
args = parser.parse_args()
m = json.loads((OUT / "manifest.json").read_text())
label = args.label
build = OUT / "builds" / label
binary = build / "bin/lpjml"
assert hashlib.sha256(binary.read_bytes()).hexdigest() == m["experiments"][label]["binary_sha256"]


def run(pixel):
    folder = OUT / "runs" / label / f"pixel{pixel}"
    assert not (folder / "run.log").exists(), "Preserve existing run log"
    config = json.loads((folder / "config.json").read_text())
    assert config["fail_on_balance"] is True
    env = dict(os.environ, LPJROOT=str(build), I_MPI_FABRICS="shm", I_MPI_PIN="0", OMP_NUM_THREADS="1")
    start = time.monotonic()
    print(f"Running {label}, pixel {pixel}", flush=True)
    with (folder / "run.log").open("w") as handle:
        try:
            result = subprocess.run([str(binary), "-nopp", str(folder / "config.json")],
                                    cwd=build, env=env, stdout=handle, stderr=subprocess.STDOUT, timeout=1800)
            code = result.returncode
        except subprocess.TimeoutExpired:
            code = "timeout"
    text = (folder / "run.log").read_text()
    messages = [line for line in text.splitlines() if "Invalid " in line and "balance" in line.lower()]
    info = {"experiment": label, "pixel": pixel, "exit_code": code,
            "elapsed_seconds": time.monotonic()-start, "balance_messages": messages,
            "completed_successfully": code == 0 and "lpjml successfully terminated" in text,
            "check_balance": True, "fail_on_balance": True,
            "binary_sha256": hashlib.sha256(binary.read_bytes()).hexdigest(),
            "config_sha256": hashlib.sha256((folder / "config.json").read_bytes()).hexdigest()}
    assert info["config_sha256"] == m["experiments"][label]["configs"][str(pixel)]
    (folder / "status.json").write_text(json.dumps(info, indent=2)+"\n")
    print(json.dumps(info), flush=True)
    return info


jobs = [p for p in m["pixels"] if not (OUT / "runs" / label / f"pixel{p}/status.json").exists()]
with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
    list(pool.map(run, jobs))
statuses = [json.loads(p.read_text()) for p in sorted((OUT / "runs").glob("*/*/status.json"))]
(OUT / "status.json").write_text(json.dumps(statuses, indent=2)+"\n")
# Unmodified failures are evidence to preserve, not permission to relax checks.
if label == "wa_check_only":
    assert all(s["completed_successfully"] and not s["balance_messages"] for s in statuses if s["experiment"] == label)
