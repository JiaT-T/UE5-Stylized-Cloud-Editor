"""Reduce native UE CSV captures. Uses only Python's standard library."""
from __future__ import annotations

import argparse
import csv
import gzip
import math
import statistics
from pathlib import Path

MODES = ("None", "Native", "Arc")
PASSES = {
    "trace": "GPU/VolumetricCloud",
    "shadow": "GPU/VolumetricCloudShadow",
    "compose": "GPU/VolCloudComposeOverScene",
}
SAMPLES = 360
LEAD = 64


def read_frames(folder: Path, mode: str):
    path = folder / (mode + ".csv")
    if path.exists():
        stream = path.open(encoding="utf-8-sig", newline="")
    else:
        stream = gzip.open(path.with_suffix(".csv.gz"), "rt", encoding="utf-8-sig", newline="")
    with stream:
        reader = csv.DictReader(stream)
        fields = set(reader.fieldnames or ())
        required = {"GPUTime", "FrameTime", "A0/Frame", "GPUMem/LocalUsedMB"}
        if mode != "None":
            required.update(PASSES.values())
        if required - fields:
            raise ValueError(f"{mode} missing {required - fields}")
        if "GPU/VolCloudReconstruction" in fields:
            raise ValueError("Unexpected reconstruction pass in VRT mode 1. Check capture settings.")
        frames = {}
        for row in reader:
            if row["A0/Frame"] == "A0/Frame":  # UE repeats the header before metadata
                break
            frame = int(row["A0/Frame"])
            if frame in frames:
                raise ValueError(f"{mode}: duplicate A0 frame {frame}")
            values = {key: float(row.get(column, "0")) for key, column in PASSES.items()}
            values["cloud_sum"] = sum(values.values())
            values.update(gpu=float(row["GPUTime"]), wall=float(row["FrameTime"]),
                          local_MiB=float(row["GPUMem/LocalUsedMB"]),
                          sky_capture=float(row.get("GPU/CaptureConvolveSkyEnvMap", "0")))
            if not all(math.isfinite(v) and v >= 0 for v in values.values()) or values["gpu"] == 0:
                raise ValueError(f"invalid sample {mode} {frame}")
            if mode == "None" and values["cloud_sum"] != 0:
                raise ValueError("no-cloud control executed a cloud pass")
            frames[frame] = values
    if not set(range(LEAD, LEAD + 6 * SAMPLES)).issubset(frames):
        raise ValueError(f"{mode} capture is incomplete")
    return frames


def reduce_captures(folder: Path, modes=MODES):
    data = {mode: read_frames(folder, mode) for mode in modes}
    rows = []
    for mode in modes:
        runs = []
        for run in range(3):
            first = LEAD + (2 * run + 1) * SAMPLES
            samples = []
            for i in range(first, first + SAMPLES):
                sample = data[mode][i].copy()
                # Same route index across launches, not the sum of GPU events.
                sample["delta_gpu"] = sample["gpu"] - data["None"][i]["gpu"]
                samples.append(sample)
            runs.append(samples)
        for label, samples in [*enumerate(runs, 1), ("all", sum(runs, []))]:
            for metric in samples[0]:
                # DXGI usage may not be updated every frame. Never drop timing spikes.
                vals = sorted(row[metric] for row in samples
                              if metric != "local_MiB" or row[metric] > 0)
                if not vals or (mode != "None" and metric in PASSES and vals[-1] <= 0):
                    raise ValueError(f"{mode} missing samples for {metric}")
                rows.append([mode, label, metric, len(vals),
                             round(statistics.median(vals), 6),
                             vals[math.ceil(.95 * len(vals)) - 1], max(vals)])
    with (folder / "summary.csv").open("w", encoding="utf-8", newline="") as out:
        writer = csv.writer(out, lineterminator="\n")
        writer.writerow(["mode", "run", "metric", "n", "median", "p95", "max"])
        writer.writerows(rows)
    for row in rows:
        if row[1] == "all":
            print(*row)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    reduce_captures(parser.parse_args().folder)
