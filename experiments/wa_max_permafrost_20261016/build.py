from pathlib import Path
import argparse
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
log = OUT / f"{label}_build.log"
assert not log.exists(), "Preserve previous build log"
command = ["make", "-j4", f"LPJROOT={build}", f"GIT_HASH={m['source_commit']}",
           f"LPJFLAGS={m['compile_flags']}"]
start = time.monotonic()
with log.open("w") as handle:
    result = subprocess.run(command, cwd=build, stdout=handle, stderr=subprocess.STDOUT)
info = {"experiment": label, "exit_code": result.returncode, "command": command,
        "elapsed_seconds": time.monotonic()-start}
(OUT / f"{label}_build_status.json").write_text(json.dumps(info, indent=2)+"\n")
assert result.returncode == 0, str(log)
compiled = [line for line in log.read_text().splitlines() if line.startswith("mpiicx ") and " -c " in line]
assert len(compiled) == 850 and all("-DCHECK_BALANCE" in line for line in compiled)
info["checked_compilations"] = len(compiled)
binary = build / "bin/lpjml"
info["binary_sha256"] = hashlib.sha256(binary.read_bytes()).hexdigest()
env = dict(os.environ, I_MPI_FABRICS="shm", I_MPI_PIN="0", OMP_NUM_THREADS="1")
version = subprocess.run([str(binary), "-v"], cwd=build, env=env,
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
(OUT / f"{label}_version.txt").write_text(version.stdout)
assert version.returncode == 0 and "CHECK_BALANCE" in version.stdout
m["experiments"][label]["binary_sha256"] = info["binary_sha256"]
(OUT / "manifest.json").write_text(json.dumps(m, indent=2)+"\n")
(OUT / f"{label}_build_status.json").write_text(json.dumps(info, indent=2)+"\n")
print(json.dumps(info), flush=True)
