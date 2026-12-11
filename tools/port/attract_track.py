"""The attract demo's tracking error at tick 60 (D0007 decision 5), from the closed loop's development log.

Usage: py -I tools/port/attract_track.py <log.tsv> [<log.tsv> ...]
The log comes from `STRATOS_ATTRACT_LOG=<log.tsv> stratos run --fields 10400 --tick 60` (src/game/attract_drive.cpp:
a line a car a step). A race is a run of lines with the same course; its first 10 steps (5 frames) and the snapped
steps (cuts) are left out, as in D0007 "Built: the attract demo". Per race and car: the position error against the
record (course units) as median, p90 and largest; the steps in wall contact (+256 not 0). Then the whole loop:
median, p99 and the share of steps above 5 units, and the largest heading error (radians).
"""
import sys


def pct(v, p):
    s = sorted(v)
    return s[min(len(s) - 1, int(p * (len(s) - 1)))] if s else 0.0


def brief(path, every, walls, yaw_max, mountain0):
    print("%-40s mean %.3f median %.2f p90 %.2f p99 %.1f >5 %.1f%% walls %d yaw %.2f | Mountain car 0 p90 %.2f max %.1f" %
          (path, sum(every) / max(1, len(every)), pct(every, 0.5), pct(every, 0.9), pct(every, 0.99),
           100 * sum(1 for v in every if v > 5) / max(1, len(every)), walls, yaw_max, pct(mountain0, 0.9),
           max(mountain0) if mountain0 else 0))


def main():
    short = "--brief" in sys.argv
    for path in [p for p in sys.argv[1:] if p != "--brief"]:
        rows = []
        for line in open(path):
            if line.startswith("field") or line.startswith("#"):
                continue
            f = line.rstrip("\n").split("\t")
            rows.append(f)
        races, last, idx = [], None, -1
        for f in rows:
            course = int(f[1])
            if course != last:
                races.append({"course": course, "steps": {0: [], 1: []}})
                last = course
            races[-1]["steps"][int(f[2])].append(f)
        names = {0: "Desert", 1: "Forest", 2: "Mountain", 3: "Lakeside"}
        every, yaw_max, walls, mountain0, lines = [], 0.0, 0, [], []
        for r in races:
            for car in (0, 1):
                steps = r["steps"][car][10:]
                d = [float(f[7]) for f in steps if f[6] == "0"]
                wall = sum(1 for f in steps if f[6] == "0" and int(f[16]) != 0)
                walls += wall
                yaw_max = max([yaw_max] + [abs(float(f[11])) for f in steps if f[6] == "0"])
                every += d
                if r["course"] == 2 and car == 0:
                    mountain0 += d
                lines.append("%-9s %d  %6.2f  %6.2f  %6.2f  %5d  %6d" % (names.get(r["course"], r["course"]), car,
                                                                      pct(d, 0.5), pct(d, 0.9), max(d) if d else 0,
                                                                      wall, len(d)))
        if short:
            brief(path, every, walls, yaw_max, mountain0)
            continue
        print(path)
        print("race      car  median    p90     max   wall steps  steps")
        print("\n".join(lines))
        over = sum(1 for v in every if v > 5) / max(1, len(every))
        print("all: median %.2f, p99 %.1f, above 5 units %.1f%%, mean %.2f; largest heading error %.2f rad" %
              (pct(every, 0.5), pct(every, 0.99), 100 * over, sum(every) / max(1, len(every)), yaw_max))


if __name__ == "__main__":
    main()
