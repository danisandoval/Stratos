"""Compare Battle contact trajectories for four steering timings, in video fields."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import math
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import rate_audit


def capture(job):
    args, shift, hz = job
    dest = args.out / str(shift) / str(hz)
    dest.mkdir(parents=True, exist_ok=True)
    source = Path("tools/oracle/inputs/rate_battle_contact.inp").read_text()
    script = dest / "contact.inp"
    script.write_text(source.replace("6060-6089", f"{6060+shift}-{6089+shift}"))
    with (dest / "run.log").open("w") as log:
        subprocess.run([args.exe, "run", "--fields", "6300", "--tick", str(hz), "--input", script,
                        "--watch", rate_audit.WATCH + ",060B0064:4,060B006C:4", "--out", dest],
                       stdout=log, stderr=subprocess.STDOUT, check=True)


def trajectory(folder, car):
    frames = rate_audit.trace(folder, car)
    state = None
    for field in range(1, 6301):
        state = frames.get(field, state)
        if field >= 6050:
            yield state


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe")
    parser.add_argument("out", type=Path)
    parser.add_argument("--report-only", action="store_true")
    args = parser.parse_args()
    shifts = (-12, 0, 12, 24)
    if not args.report_only:
        with ThreadPoolExecutor(4) as pool:
            list(pool.map(capture, [(args, s, h) for s in shifts for h in (30, 60)]))
    for shift in shifts:
        paths = [args.out / str(shift) / str(hz) for hz in (30, 60)]
        for path in paths:
            if "stopped at field 6300" not in (path / "run.log").read_text():
                raise ValueError(f"Incomplete run {path}")
        def onset(path):
            rows = (path / "watch.tsv").read_text().splitlines()[1:]
            return min(int(f) for f, a, v in (r.split() for r in rows)
                       if int(f) >= 6050 and int(a, 16) in (0x060b0064, 0x060b006c) and int(v, 16))
        start, other = map(onset, paths)
        print(f"shift {shift}, first push {start} / {other}")
        for i, car in enumerate(rate_audit.CARS, 1):
            pairs = zip(*(trajectory(p, car) for p in paths))
            gaps = [rate_audit.distance(a, b) for a, b in pairs]
            def rms(v):
                return math.sqrt(sum(x*x for x in v) / len(v))
            t = start - 6050
            print(f"P{i} RMS XZ first 52 fields {rms(gaps[t:t+52]):.5f}, to 6300 {rms(gaps[t:]):.5f}")


if __name__ == "__main__":
    main()
