"""Run from repo root. Compare at common video fields, independent of the race counter."""
import argparse
import csv
import math
import re
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import rate_laps as laps

CASES = dict(brake=6500, battle_brake=6600, battle_contact=7000,
             pr_desert=26000, pr_forest=26000, pr_mountain=26000)
CARS = (0x060B0000, 0x060B0600)
WATCH = laps.watch_list() + "".join(
    f",{car + off:08X}:4" for car in CARS for off in (24, 32, 148, 164))


def capture(job):
    case, hz, args = job
    dest = args.out / case / str(hz)
    dest.mkdir(parents=True, exist_ok=True)
    cmd = [args.exe, "run", "--fields", str(CASES[case]), "--tick", str(hz),
           "--out", dest, "--input", f"tools/oracle/inputs/rate_{case}.inp", "--watch", WATCH]
    if case.startswith("pr_"):
        cmd.extend(["--autodrive", dest / "auto.inp", "--autodrive-tuning", "hairpin=1", "--hold", "060AA006:2=3,060B0534:4=0x3C1D"])
    if case == "brake" and hz == 30:
        cmd.extend(["--pairtest", "5753"])
    with (dest / "run.log").open("w") as log:
        subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, check=True)
    print(case, hz, "done", flush=True)


def inventory(root):
    """List explicit rate controls and candidates for manual review, including unguarded code."""
    root.mkdir(parents=True, exist_ok=True)
    control = re.compile(r"\b(?:rate::|enter_select_scene\(|select_step_end\(|\w+\.rate\.|play_tick\(|\w+\.tick\b)")
    candidate = re.compile(r"\b(?:frame|tick|timer|countdown|vblank|elapsed|cooldown|lifetime)\w*"
                           r"|\bG<[^>]+>\([^;]+?\)\s*(?:\+\+|--|[+-]=|=\s*G<)", re.I)
    with (root / "inventory.tsv").open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream, delimiter="\t")
        writer.writerow(["source", "line", "kind", "text"])
        for path in sorted(Path("src").rglob("*")):
            if path.suffix not in (".cpp", ".h"):
                continue
            for n, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                code = line.partition("//")[0].strip()
                if control.search(code):
                    kind = "control"
                elif path.parent.name == "game" and candidate.search(code):
                    kind = "review"
                else:
                    continue
                writer.writerow([path.as_posix(), n, kind, code])


def forest_shifts(args):
    """Replay the same 30 Hz recording in both halves of each local comparison."""
    dest = args.out / "forest_shifts"
    if not args.report_only:
        dest.mkdir(parents=True, exist_ok=True)
        with (dest / "run.log").open("w") as log:
            subprocess.run([args.exe, "run", "--fields", "11600", "--pairtest", "5642",
                            "--hold", "060AA006:2=3,060B0534:4=0x3C1D",
                            "--input", args.out / "pr_forest/30/auto.inp", "--out", dest],
                           stdout=log, stderr=subprocess.STDOUT, check=True)
    if "stopped at field 11600" not in (dest / "run.log").read_text():
        raise ValueError(f"Incomplete run: {dest}")
    with (dest / "pairtest.tsv").open() as stream:
        rows = list(csv.DictReader(stream, delimiter="\t"))
    if len(rows) != 2978 or len({r["field"] for r in rows}) != len(rows):
        raise ValueError("Unexpected Forest comparison range")
    worst = max(rows, key=lambda r: abs(int(r["+140"])))
    peak = abs(int(worst["+140"])) / 65536
    print(f"Forest: peak RPM difference {peak:.2f} at field {worst['field']}")
    # One original in-gear RPM step is capped at 0x01900000 (400 RPM).
    return peak > 400


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", default="local/build/msvc-release/src/app/stratos.exe")
    parser.add_argument("--out", type=Path, default=Path("local/rate_baseline"))
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--report-only", action="store_true")
    parser.add_argument("--inventory-only", action="store_true")
    parser.add_argument("--forest-shifts", action="store_true",
                        help="also check Forest for RPM errors exceeding one full in-gear step")
    args = parser.parse_args()
    if args.inventory_only:
        inventory(args.out)
        return 0
    if not args.report_only:
        inventory(args.out)
        with ThreadPoolExecutor(args.jobs) as pool:
            list(pool.map(capture, [(c, h, args) for c in CASES for h in (30, 60)]))
    shift_failure = args.forest_shifts and forest_shifts(args)
    return int(bool(report(args.out) or shift_failure))


def trace(folder, car):
    state = {}
    frames = {}
    for line in (folder / "watch.tsv").read_text().splitlines()[1:]:
        field, addr, value = line.split()
        offset = int(addr, 16) - car
        if offset in (24, 32, 148, 164):
            raw = int(value, 16)
            state[offset] = raw - (1 << 32) if raw >= 1 << 31 else raw
            frames[int(field)] = state.copy()
    return frames


def distance(a, b):
    return math.hypot(*(a[k] - b[k] for k in (24, 32))) / 65536


def braking(frames, after):
    start = next(f for f, s in frames.items() if f >= after and s[164] and s[148] > 50000)
    stop = next(f for f, s in frames.items() if f > start and s[148] < 1000)
    return distance(frames[start], frames[stop])


def report(root):
    failed = []

    def compare(name, a, b):
        delta = 100 * (b / a - 1)
        print(f"{name}: {a:.4f} | {b:.4f} ({delta:+.3f}%)")
        if abs(delta) > 0.5:
            failed.append(name)

    for case in CASES:
        dirs = [root / case / h for h in ("30", "60")]
        for d in dirs:
            if f"stopped at field {CASES[case]}" not in (d / "run.log").read_text():
                raise ValueError(f"Incomplete run: {d}")
        if case.startswith("pr_"):
            course = list(laps.NAMES.values()).index(case[3:].title())
            times = []
            for d in dirs:
                race = next(r for r in laps.races(d) if r["go"] > 5000)
                t = laps.lap_times(race, "P")
                if race["course"] != course or len(t) != 3:
                    raise ValueError(f"Wrong course or incomplete laps: {d}")
                times.append([v / laps.FIELD_HZ for v in t])
            for i, pair in enumerate(zip(*times), 1):
                compare(f"{case} lap {i} (s)", *pair)
            compare(f"{case} total (s)", *map(sum, times))
            continue
        for i, car in enumerate(CARS[:1] if case == "brake" else CARS, 1):
            runs = [trace(d, car) for d in dirs]
            if case == "battle_contact":
                for field in (6059, 6090, 6299):
                    points = [r[max(f for f in r if f <= field)] for r in runs]
                    print(f"{case} P{i} field {field} XZ gap: {distance(*points):.4f}")
            else:
                compare(f"{case} P{i} XZ", *(braking(r, 6031 if case == "brake" else 6230) for r in runs))

    with (root / "brake/30/pairtest.tsv").open() as stream:
        rows = list(csv.DictReader(stream, delimiter="\t"))
    for wall in ("0", "1"):
        group = [r for r in rows if r["wall"] == wall]
        errors = [max(abs(int(r[k])) for k in ("+24", "+28", "+32")) for r in group]
        speeds = [abs(float(r["v_half"]) / float(r["v_full"]) - 1)
                  for r in group if float(r["v_full"]) > 4096]
        print(f"wall={wall}: position >256 {sum(e > 256 for e in errors)}/{len(group)}, "
              f"max {max(errors)}, end velocity magnitude >0.1% {sum(e > .001 for e in speeds)}/{len(speeds)}, "
              f"max {max(speeds):.4%}")
        if max(errors) > 256 or max(speeds) > .001:
            failed.append(f"pairtest wall={wall}")
    print("Outside tolerance:", failed)
    return int(bool(failed))


if __name__ == "__main__":
    sys.exit(main())
