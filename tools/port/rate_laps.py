"""D0007 check 6: lap times and places from `stratos run --watch` logs, at 30 against 60.

Run each mode with the watch list this script prints (`py -I tools/port/rate_laps.py --watch`), the same input script
and `--autodrive`, at 30 and with `--tick 60`; then `py -I tools/port/rate_laps.py DIR30 DIR60` (or one DIR).

From DIR/watch.tsv (field, address, value): a race starts when the player car's state +10 (0x060B000A) goes to 1 (under
way, "GO"); each car's lap word +202 (player 0x060B00CA, the race objects 0x060B06CA.. 0x400 apart) counts its line
crossings. Lap n of a car ends at the field its lap word reaches n; lap 1 starts at GO. Times are in fields (59.94 a
second, the same clock at both rates). A race ends when +10 leaves 1 (2: finished). The place is the order of the
cars' last lap ends.
"""
import sys
from pathlib import Path

FIELD_HZ = 60000 / 1001
COURSE = 0x060AA87E
LAPS = 0x060AA006
STATE = 0x060B000A
PLAYER_LAP = 0x060B00CA
PLAYER_WALL = 0x060B0100  # the player car's deepest wall depth +256: the fields with it set are wall contact
CPU_LAPS = [0x060B06CA + 0x400 * k for k in range(8)]
NAMES = {0: "Desert", 1: "Forest", 2: "Mountain", 3: "Lakeside"}


def watch_list():
    sizes = [(COURSE, 2), (LAPS, 2), (STATE, 2), (PLAYER_LAP, 2), (PLAYER_WALL, 4)] + [(a, 2) for a in CPU_LAPS]
    return ",".join(f"{a:08X}:{s}" for a, s in sizes)


def s16(v):
    return v - 0x10000 if v >= 0x8000 else v


def races(path):
    rows = []
    for line in Path(path, "watch.tsv").read_text().splitlines()[1:]:
        f, a, v = line.split("\t")
        rows.append((int(f), int(a, 16), int(v, 16)))
    out, value, race = [], {}, None
    wall_from = None  # the field the player's wall contact began at
    for field, addr, v in rows:
        value[addr] = v
        if addr == STATE:
            if v == 1 and race is None:
                race = {"course": value.get(COURSE, 0), "laps": value.get(LAPS, 0), "go": field, "cars": {}, "walls": []}
                wall_from = field if value.get(PLAYER_WALL, 0) else None
            elif v != 1 and race is not None:
                race["end"], race["state"] = field, v
                out.append(race)
                race = None
            continue
        if race is None:
            continue
        if addr == PLAYER_WALL:
            if v and wall_from is None:
                wall_from = field
            elif not v and wall_from is not None:
                race["walls"].append((wall_from, field))
                wall_from = None
            continue
        if addr == PLAYER_LAP or addr in CPU_LAPS:
            car = "P" if addr == PLAYER_LAP else f"C{CPU_LAPS.index(addr)}"
            lap = s16(v)
            ends = race["cars"].setdefault(car, {})
            if lap >= 1 and lap not in ends:
                ends[lap] = field
    if race is not None:
        race["end"], race["state"] = None, None
        out.append(race)
    return out


def lap_times(race, car):
    ends = race["cars"].get(car, {})
    times, last = [], race["go"]
    for n in range(1, max(ends, default=0) + 1):
        if n not in ends:
            break
        times.append(ends[n] - last)
        last = ends[n]
    return times


def wall_fields(race):
    """The player's wall-contact fields in each lap (laps timed from GO)."""
    ends = race["cars"].get("P", {})
    bounds, last = [], race["go"]
    for n in range(1, max(ends, default=0) + 1):
        if n not in ends:
            break
        bounds.append((last, ends[n]))
        last = ends[n]
    return [sum(max(0, min(b, e) - max(a, s)) for s, e in race["walls"]) for a, b in bounds]


def places(race):
    laps = race["laps"]
    done = [(race["cars"][c][laps], c) for c in race["cars"] if laps in race["cars"][c]]
    return [c for _, c in sorted(done)]


def secs(fields):
    return f"{fields / FIELD_HZ:7.2f}"


def show(race, tag):
    name = NAMES.get(race["course"], str(race["course"]))
    end = {2: "finished", None: "cut"}.get(race["state"], f"state {race['state']}")
    print(f"{tag}: {name}, {race['laps']} laps, GO at field {race['go']}, {end}; order {' '.join(places(race))}")
    for car in sorted(race["cars"], key=lambda c: (c != "P", c)):
        t = lap_times(race, car)
        if t:
            print(f"  {car:3} laps " + " ".join(secs(x) for x in t) + f"  total {secs(sum(t))}")
    if race["cars"].get("P"):
        print("  P   wall-contact fields per lap: " + " ".join(str(n) for n in wall_fields(race)))


def compare(ra, rb):
    name = NAMES.get(ra["course"], str(ra["course"]))
    print(f"{name}: 30 against 60 (seconds; difference in %)")
    pa, pb = places(ra), places(rb)
    print(f"  order 30: {' '.join(pa)}")
    print(f"  order 60: {' '.join(pb)}")
    worst = 0.0
    for car in sorted(set(ra["cars"]) | set(rb["cars"]), key=lambda c: (c != "P", c)):
        ta, tb = lap_times(ra, car), lap_times(rb, car)
        cells = []
        for n in range(max(len(ta), len(tb))):
            if n < len(ta) and n < len(tb):
                d = 100.0 * (tb[n] - ta[n]) / ta[n]
                worst = max(worst, abs(d))
                cells.append(f"{secs(ta[n])} {secs(tb[n])} {d:+6.2f}%")
            else:
                cells.append(f"{secs(ta[n]) if n < len(ta) else '      -'} {secs(tb[n]) if n < len(tb) else '      -'}")
        if cells:
            print(f"  {car:3} " + " | ".join(cells))
    print(f"  P   wall-contact fields per lap: 30 {wall_fields(ra)}, 60 {wall_fields(rb)}")
    print(f"  largest lap difference {worst:.2f}%")


def main(argv):
    if argv[1:] == ["--watch"]:
        print(watch_list())
        return 0
    if len(argv) == 2:
        for i, r in enumerate(races(argv[1])):
            show(r, f"race {i}")
        return 0
    if len(argv) == 3:
        a, b = races(argv[1]), races(argv[2])
        for ra, rb in zip(a, b):
            if ra["course"] != rb["course"]:
                print(f"races differ in course: {ra['course']} against {rb['course']}")
                break
            compare(ra, rb)
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
