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

args = parser.parse_args()
m = json.loads((OUT / "manifest.json").read_text())


def run(job):
    label,pixel=job
    build=OUT/"builds"/label
    binary=build/"bin/lpjml"
    build_info=json.loads((OUT/f"{label}_build_status.json").read_text())
    assert hashlib.sha256(binary.read_bytes()).hexdigest()==build_info["binary_sha256"]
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


jobs=[(label,pixel) for pixel in [17726,2016,57311] for label in m['labels']]
assert not any((OUT/'runs'/label/f'pixel{pixel}/status.json').exists() for label,pixel in jobs)
with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
    statuses=list(pool.map(run,jobs))
(OUT/'status.json').write_text(json.dumps(statuses,indent=2)+'\n')
assert all(s['completed_successfully'] and not s['balance_messages'] for s in statuses)
