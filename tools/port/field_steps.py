"""Per-field checks from `stratos run --field-log` (DIR/fields.tsv; D0007).

Usage: py -I tools/port/field_steps.py <run dir> [--roll | --replay]
1. For each scene span (a run of fields with the same scene pointer 0x060A001C): its fields, the rate (tick and the
   one-field loop) at its start, and the share of fields on which VDP1 RAM changed (a new list) and on which the
   player car moved. A screen that steps every field changes VDP1 RAM on (nearly) every field; one stepping every
   second field on about half.
2. With --roll: the staff roll's replay (scene 0x0601F0A0) against the race it replays (the last race scene
   0x06011170 before it), field for field from the field the car gets under way (+0x0A becomes 1) in each: position,
   yaw and pad word +276 equal or not, the first field that differs and the largest position difference.
   With --replay: the same for the run's second race scene (a REPLAY YES) against its first (the race it replays).
"""
import math
import sys


def load(path):
    rows = []
    for line in open(path):
        if line.startswith("field"):
            continue
        f = line.rstrip("\n").split("\t")
        rows.append({"field": int(f[0]), "scene": f[1], "mode": f[2], "tick": int(f[3]), "one": int(f[4]),
                     "sub": int(f[5]), "counter": int(f[6], 16), "x": int(f[7]), "y": int(f[8]), "z": int(f[9]),
                     "yaw": int(f[10]), "pad": f[11], "moving": int(f[12]), "state": int(f[13]), "vdp1": f[14]})
    return rows


def spans(rows):
    out, start = [], 0
    for i in range(1, len(rows) + 1):
        if i == len(rows) or rows[i]["scene"] != rows[start]["scene"]:
            out.append((start, i))
            start = i
    return out


NAMES = {"06011170": "race", "0601e4e8": "ending set-up", "0601e664": "ending", "0601ef34": "staff roll set-up",
         "0601f0a0": "staff roll", "0602ff84": "race exit", "0602ffd0": "result after ending",
         "06031bc4": "best times / name entry", "06032378": "closing picture", "0600d710": "logo, title, attract",
         "06015408": "course intro", "06015510": "course intro", "06010f0c": "race set-up"}


def onset(rows, a, b):
    for i in range(a, b):
        if rows[i]["moving"] == 1:
            return i
    return None


def main():
    run = sys.argv[1]
    rows = load(run + "/fields.tsv")
    sp = spans(rows)
    print("from     to       fields  tick one  vdp1 new  car moved  scene")
    for a, b in sp:
        n = b - a
        new = sum(1 for i in range(a + 1, b) if rows[i]["vdp1"] != rows[i - 1]["vdp1"])
        moved = sum(1 for i in range(a + 1, b) if (rows[i]["x"], rows[i]["z"]) != (rows[i - 1]["x"], rows[i - 1]["z"]))
        if n < 20:
            continue
        r = rows[a + n // 2]
        print("%-8d %-8d %6d  %4d %3d  %6.1f%%  %8.1f%%  %s %s" % (rows[a]["field"], rows[b - 1]["field"], n, r["tick"],
                                                             r["one"], 100.0 * new / max(1, n - 1),
                                                             100.0 * moved / max(1, n - 1), rows[a]["scene"],
                                                             NAMES.get(rows[a]["scene"], "")))
    if "--replay" in sys.argv:
        races = [s for s in sp if rows[s[0]]["scene"] == "06011170"]
        if len(races) < 2:
            print("replay: fewer than two race scenes in this run")
            return
        (ca, cb), (ra, rb) = races[0], races[1]
    elif "--roll" in sys.argv:
        roll = [s for s in sp if rows[s[0]]["scene"] == "0601f0a0"]
        if not roll:
            print("roll: no staff roll in this run")
            return
        ra, rb = roll[0]
        races = [s for s in sp if rows[s[0]]["scene"] == "06011170" and s[0] < ra]
        if not races:
            print("roll: no race before the roll")
            return
        ca, cb = races[-1]
    else:
        return
    i0, j0 = onset(rows, ca, cb), onset(rows, ra, rb)
    if i0 is None or j0 is None:
        print("roll: the car never gets under way (race %s, roll %s)" % (i0, j0))
        return
    n = min(cb - i0, rb - j0)
    equal, first, worst, dists, past = 0, None, 0.0, [], {}
    for k in range(n):
        p, q = rows[i0 + k], rows[j0 + k]
        same = all(p[key] == q[key] for key in ("x", "y", "z", "yaw", "pad"))
        if same:
            equal += 1
        elif first is None:
            first = k
        d = math.sqrt(sum(((p[key] - q[key]) / 65536.0) ** 2 for key in ("x", "y", "z")))
        worst = max(worst, d)
        dists.append(d)
        for limit in (1, 10, 100):
            if d > limit and limit not in past:
                past[limit] = k
    print("roll: race fields %d..%d under way from %d; roll fields %d..%d under way from %d" %
          (rows[ca]["field"], rows[cb - 1]["field"], rows[i0]["field"], rows[ra]["field"], rows[rb - 1]["field"],
           rows[j0]["field"]))
    print("roll: countdown fields: race %d, roll %d" % (i0 - ca, j0 - ra))
    print("roll: %d fields compared (the shorter of the two moving parts), %d equal in position, yaw and pad word; "
          "first difference %s; largest position difference %.3f units" %
          (n, equal, "none" if first is None else "at step %d (race field %d)" % (first, rows[i0 + first]["field"]),
           worst))
    print("roll: rates: race tick %d one-field %d, roll tick %d one-field %d" %
          (rows[i0]["tick"], rows[i0]["one"], rows[j0]["tick"], rows[j0]["one"]))
    print("roll: position difference median %.3f units; first field past 1 / 10 / 100 units: %s" %
          (sorted(dists)[len(dists) // 2] if dists else 0,
           " / ".join(str(past.get(limit, "never")) for limit in (1, 10, 100))))


if __name__ == "__main__":
    main()
