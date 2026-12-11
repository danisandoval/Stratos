"""D0007 check 6 as an ensemble: mean lap times at 30 against 60 over every run of tools/port/rate_ensemble.ps1.

Usage: py -I tools/port/rate_ensemble.py DIR30 DIR60 [DIR30b DIR60b ...]. Runs are paired by folder name; for each
course, the player's and the CPU cars' laps (the laps both rates finished) are summed: the mean lap at each rate, the
difference of the means and the median of the per-lap differences, and the player's wall-contact fields a lap.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import rate_laps as rl  # noqa: E402


def main(argv):
    if len(argv) < 3 or len(argv) % 2 == 0:
        print(__doc__)
        return 2
    pairs = []
    for a, b in zip(argv[1::2], argv[2::2]):
        for d in sorted(Path(a).iterdir()):
            if d.is_dir() and (d / "watch.tsv").exists() and (Path(b) / d.name / "watch.tsv").exists():
                pairs.append((d, Path(b) / d.name))
    stats = {}  # (course, kind) -> [fields 30, fields 60, laps, per-lap differences, walls 30, walls 60]
    for da, db in pairs:
        # (races with no lap crossed are left out: at tick 60 the state word +10 reads 1 at boot field 54, before
        # any race, which would pair the 60 run's races one off)
        def counted(path):
            return [r for r in rl.races(path) if r["cars"]]

        for ra, rb in zip(counted(da), counted(db)):
            if ra["course"] != rb["course"]:
                continue
            name = rl.NAMES.get(ra["course"], str(ra["course"]))
            for car in set(ra["cars"]) & set(rb["cars"]):
                ta, tb = rl.lap_times(ra, car), rl.lap_times(rb, car)
                n = min(len(ta), len(tb))
                if n == 0:
                    continue
                kind = "P" if car == "P" else "CPU"
                st = stats.setdefault((name, kind), [0, 0, 0, [], 0, 0])
                st[0] += sum(ta[:n])
                st[1] += sum(tb[:n])
                st[2] += n
                st[3] += [100.0 * (tb[i] - ta[i]) / ta[i] for i in range(n)]
                if car == "P":
                    st[4] += sum(rl.wall_fields(ra)[:n])
                    st[5] += sum(rl.wall_fields(rb)[:n])
    for (name, kind), (a, b, n, d, wa, wb) in sorted(stats.items()):
        d.sort()
        extra = f"  wall fields a lap 30 {wa / n:.0f}, 60 {wb / n:.0f}" if kind == "P" else ""
        print(f"{name:9} {kind:4} laps {n:3}  mean 30 {a / n / rl.FIELD_HZ:7.2f}  60 {b / n / rl.FIELD_HZ:7.2f}  "
              f"{100.0 * (b - a) / a:+6.2f}%  median lap {d[len(d) // 2]:+6.2f}%{extra}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
