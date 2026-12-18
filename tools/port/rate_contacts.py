"""Compare two pairtest.tsv files from the same 30 Hz input and field range."""
import argparse
import csv
from statistics import mean


def read(path):
    with open(path, newline="") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def compare(before, after, cpu=False):
    keys = ("field", "car", "start", "full") if cpu else (
        "field", "counter", "x_full", "z_full", "v_full", "depth_full", "depth_start")
    if not before or len(before) != len(after):
        raise ValueError("Missing or unequal sample counts")
    for a, b in zip(before, after):
        if any(a[k] != b[k] for k in keys):
            raise ValueError(f"Different 30 Hz reference at field {a['field']}")
    # Fix group membership to the baseline. A corrected early hit can disappear at 60.
    key = "full" if cpu else "wall"
    metrics = [("XYZ", (24, 28, 32)), ("Y", (28,)), ("Vy", (40,)),
               ("wheel compression", (60, 64, 68, 72)), ("pitch/roll rates", (112, 120))]
    if not cpu:
        metrics.extend([("speed %", ()), ("RPM (16.16)", (140,)), ("slip", (152,)), ("steering", (168,))])
    for mode in sorted({r[key] for r in before}):
        pairs = [(a, b) for a, b in zip(before, after) if a[key] == mode]
        if not pairs:
            continue
        print(f"baseline {key}={mode}, n={len(pairs)}. Mean / peak absolute error before -> after")
        for label, offsets in metrics:
            stats = []
            for group in zip(*pairs):
                if offsets:
                    values = [max(abs(int(row[f"+{k}"])) for k in offsets) for row in group]
                else:
                    values = [100 * abs(float(r["v_half"]) / float(r["v_full"]) - 1)
                              for r in group if float(r["v_full"]) > 4096]
                stats.append(f"{mean(values):.4f} / {max(values):.4f}" if values else "no samples")
            print(f"{label:20} {stats[0]} -> {stats[1]}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before")
    parser.add_argument("after")
    parser.add_argument("--cpu", action="store_true", help="compare paircpu.tsv by reference driving state")
    args = parser.parse_args()
    compare(read(args.before), read(args.after), args.cpu)
