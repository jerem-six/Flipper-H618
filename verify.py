"""Verify the v0.1.0 files and replay the five benchmark traces offline."""
import hashlib
import json
import math
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parent


def check(condition, reason):
    if not condition:
        raise ValueError(reason)


def manifest(name):
    for line in (ROOT / name).read_text().splitlines():
        digest, relative = line.split(maxsplit=1)
        path = (ROOT / relative).resolve()
        check(ROOT in path.parents, relative)
        check(hashlib.sha256(path.read_bytes()).hexdigest() == digest, relative)


def replay(name):
    path = ROOT / "evidence" / name
    meta = json.loads((path / "result.json").read_text())
    log = (path / "activation.txt").read_text()
    check("four enabled" in log and "objects=1" in log, name)
    expected = 2 if name == "delayed" else 0
    run = subprocess.run([sys.executable, str(ROOT / "score.py"), str(path)],
                         capture_output=True, text=True)
    check(run.returncode == expected, run.stderr or run.stdout)
    floors = []
    for counter in ("render", "vblank"):
        key = counter + "_times"
        values = list(map(float, (path / (key + ".txt")).read_text().split()))
        check(len(values) == meta[key][0] and len(values) >= 600, key)
        check(all(math.isfinite(v) and v > 0 for v in values), key)
        check(abs(len(values) / meta["seconds"] - meta[key][1]) < .001, key)
        floors.append(min(100000 / sum(values[i:i+50]) for i in range(551)))
    if name.startswith("run-"):
        check(min(floors) >= 60, name)
    print(f"{name:12} rolling minimum   render {floors[0]:.3f}%   "
          f"guest {floors[1]:.3f}%   gate {'miss (expected)' if expected else 'pass'}")


if __name__ == "__main__":
    manifest("SOURCE.sha256")
    manifest("EVIDENCE.sha256")
    for trial in ("run-1", "run-2", "run-3", "earlier-jit", "delayed"):
        replay(trial)
