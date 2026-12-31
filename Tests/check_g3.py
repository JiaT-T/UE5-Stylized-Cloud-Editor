"""Independent world-space check. Run on a G3Shapes UI folder or archived geometry/."""
import argparse
import csv
import gzip
import json
from pathlib import Path

import numpy as np

SIDE = 1024
CELL = 8000 / SIDE
AXIS = (np.arange(SIDE) + .5) * CELL - 4000
CASES = "Line Coincident Arc Ring Wider Dim Hard Detail Cross Self Edge".split()


def bezier_discs(data, steps):
    # Convert the specified end derivatives to Bezier handles (double precision).
    # No UE tessellation, chord distances, noise, alpha or preview used here.
    p = np.column_stack((data["x_m"], data["y_m"]))
    radius = data["radius_m"]
    closed = bool(data["closed"][0])
    delta = np.roll(p, -1, axis=0) - p
    length = np.linalg.norm(delta, axis=1, keepdims=True)
    unit = delta / np.where(length == 0, 1., length)
    handles = (unit + np.roll(unit, 1, axis=0)) * np.minimum(length, np.roll(length, 1, axis=0)) / 6.
    if not closed:
        handles[0], handles[-1] = delta[0] / 3, delta[-2] / 3
    t = np.linspace(0., 1., steps + 1)
    basis = np.stack(((1-t)**3, 3*t*(1-t)**2, 3*t*t*(1-t), t**3), axis=1)
    for i in range(len(p) - (not closed)):
        j = (i + 1) % len(p)
        xy = basis @ [p[i], p[i]+handles[i], p[j]-handles[j], p[j]]
        r = basis @ [radius[i], radius[i], radius[j], radius[j]]
        yield xy[:, 0], xy[:, 1], r


def reference(name, data, steps):
    # Analytic references have fixed world coordinates independent of the CSV.
    if name == "Line":
        return (AXIS+1700)**2 + np.maximum(np.abs(AXIS[:, None])-2100, 0)**2 <= 720**2
    if name == "Coincident":
        return (AXIS+1710)**2 + AXIS[:, None]**2 <= 720**2
    counts = np.zeros((SIDE, SIDE+1), np.int32)
    for group in np.unique(data["group"]):
        for x, y, r in bezier_discs(data[data["group"] == group], steps):
            d2 = r[:, None]**2 - (AXIS - y[:, None])**2
            rows, line = np.nonzero(d2 >= 0)
            dx = np.sqrt(d2[rows, line])
            lo = np.searchsorted(AXIS, x[rows]-dx)
            hi = np.searchsorted(AXIS, x[rows]+dx, side="right")
            np.add.at(counts, (line, lo), 1)
            np.add.at(counts, (line, hi), -1)
    return np.cumsum(counts[:, :SIDE], axis=1) > 0


def save_csv(file, table):
    with file.open("w", encoding="utf-8", newline="") as f:
        csv.writer(f, lineterminator="\n").writerows(table)


def verify(folder, output):
    output.mkdir(parents=True, exist_ok=True)
    iou = [["case", "reference", "actual", "intersection", "union", "missing", "extra",
            "IoU", "reference_xor_256_512"]]
    samples = [["case", "label", "x_m", "y_m", "u", "v", "texel_center_x_m", "texel_center_y_m",
                "expected", "reference", "g8", "actual"]]
    checks = {}
    masks = {}
    for case in CASES:
        path = folder / (case+".g8")
        raw = path.read_bytes() if path.exists() else gzip.decompress(path.with_suffix(".g8.gz").read_bytes())
        mask = masks[case] = np.frombuffer(raw, dtype=np.uint8).reshape(SIDE, SIDE)
        knots = np.genfromtxt(folder / (case+".csv"), names=True, delimiter=",")
        ref = reference(case, knots, 512)
        convergence = np.count_nonzero(reference(case, knots, 256) ^ ref)
        inside = mask > 0
        both, either = (ref & inside).sum(), (ref | inside).sum()
        score = both / either
        iou.append([case, ref.sum(), inside.sum(), both, either, (ref & ~inside).sum(),
                    (~ref & inside).sum(), f"{score:.7f}", convergence])
        print(f"{case:12} IoU {score:.6f}  reference delta {convergence}")
        checks[case+"_IoU"] = score >= .95
        probes = [("outside", 3400, 3200, 0)]
        probes.extend((f"control-{int(k['group'])}-{int(k['point'])}", k["x_m"], k["y_m"], 1)
                      for k in knots if max(abs(k["x_m"]), abs(k["y_m"])) < 3880)
        if case == "Line":
            probes.extend([("center", -1700, 0, 1), ("cap", -1700, 2600, 1), ("beyond", -1700, 2900, 0),
                           ("inside-edge", -1070, 0, 1), ("outside-edge", -920, 0, 0)])
        if case in ("Ring", "Wider", "Dim", "Arc"):
            probes.extend([("mountain", 0, 0, 0), ("closing-span", -1860, 0, int(case != "Arc")),
                           ("near-start", -1680, -1410, 1), ("outgoing", -1590, -1510, 1),
                           ("local-flank", 1960, -2380, int(case in ("Wider", "Dim")))])
            if case != "Arc":
                probes.append(("incoming", -1740, -1290, 1))
        if case == "Cross":
            probes.append(("intersection", -1570, 0, 1))
        if case == "Self":
            probes.append(("intersection", 0, 0, 1))
        if case == "Edge":
            probes.extend([("near-rim", -3840, -3710, 1), ("opposite", 0, 3700, 0)])
            checks["zero_border"] = not (mask[[0, -1]].any() or mask[:, [0, -1]].any())
        for label, x, y, expected in probes:
            u, v = np.floor((np.array([x, y])+4000)/CELL).astype(int)
            samples.append([case, label, x, y, u, v, AXIS[u], AXIS[v], expected, int(ref[v, u]),
                            mask[v, u], int(inside[v, u])])
            checks[case+"_"+label] = ref[v, u] == inside[v, u] == expected

    def at(name, x, y):
        u, v = np.floor((np.array([x, y])+4000)/CELL).astype(int)
        return int(masks[name][v, u])

    near = (AXIS-1330)**2 + (AXIS[:, None]+1730)**2 < 1200**2
    far = (AXIS-0)**2 + (AXIS[:, None]-2160)**2 < 900**2
    local = {"point3_g8": {k: at(k, 1330, -1730) for k in ("Ring", "Wider", "Dim")},
             "point3_area_px": {k: int(np.count_nonzero(masks[k][near])) for k in ("Ring", "Wider")},
             "point6_patch_changed": int(np.count_nonzero((masks["Ring"] != masks["Dim"]) & far)),
             "hardness_delta_px": int(np.count_nonzero(masks["Dim"] != masks["Hard"])),
             "seed_delta_px": int(np.count_nonzero(masks["Hard"] != masks["Detail"]))}
    a = local["point3_area_px"]
    g = local["point3_g8"]
    checks["width"] = a["Wider"] > a["Ring"] and abs(g["Ring"]-g["Wider"]) <= 2
    checks["gain"] = abs(g["Dim"]/g["Wider"] - .55/.88) < .03
    checks["local"] = local["point6_patch_changed"] == 0
    checks["detail"] = local["hardness_delta_px"] > 0 and local["seed_delta_px"] > 0
    failed = [name for name, ok in checks.items() if not ok]
    local.update(checks=len(checks), failed=failed)
    print(local)
    save_csv(output / "iou.csv", iou)
    save_csv(output / "points.csv", samples)
    (output / "local.json").write_text(json.dumps(local, indent=2)+"\n", encoding="utf-8")
    if failed:
        raise RuntimeError(failed)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--out", type=Path, default=Path("Saved/G3/verification"))
    args = parser.parse_args()
    verify(args.folder, args.out)
