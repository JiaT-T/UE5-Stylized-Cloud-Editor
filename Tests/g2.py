"""G2 painting lab. All batch actions use the real D3D12 editor, without saving the test level."""
import argparse
import csv
import datetime as dt
import json
import math
import os
import statistics
import subprocess as sp

import g0

MAP = "/Game/Examples/G2"
FLAGS = {"check": [], "ui": ["-G2UI"], "movie": ["-G2Movie"], "perf": ["-G2Perf"]}
MARKS = {10: "Blank", 53: "Stroke", 172: "First", 286: "Pair", 330: "Profile",
         442: "Erase", 543: "Move", 616: "Scale", 650: "Undo", 682: "Redo",
         770: "Delete", 848: "Restored"}


def summarize(folder):
    with (folder / "preview.csv").open(encoding="utf-8-sig") as stream:
        rows = list(csv.DictReader(stream))
    summary = {"updates": len(rows)}
    for field in ("cpu_raster_bind_ms", "input_gpu_observed_ms"):
        values = sorted(float(r[field]) for r in rows)
        if not values or values[0] <= 0 or not all(map(math.isfinite, values)):
            raise ValueError("missing samples")
        summary[field] = dict(median=statistics.median(values),
                              p95=values[math.ceil(.95 * len(values))-1], maximum=max(values))
    summary["p95_pass"] = summary["input_gpu_observed_ms"]["p95"] <= 100
    (folder / "summary.json").write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    print(summary)
    if not summary["p95_pass"]:
        raise RuntimeError("G2-05 budget exceeded")


def encode(folder):
    import imageio_ffmpeg
    ff = imageio_ffmpeg.get_ffmpeg_exe()
    raw = folder / "window.bgra"
    frame_bytes = 1920 * 1080 * 4
    if raw.stat().st_size != frame_bytes * 864:
        raise RuntimeError("incomplete UI recording")
    read = [ff, "-v", "error", "-n", "-f", "rawvideo", "-pixel_format", "bgra",
            "-video_size", "1920x1080", "-framerate", "24", "-i"]
    movie = folder / "G2_Painter.mp4"
    sp.run([*read, raw, "-an", "-c:v", "libx264", "-crf", "15", "-preset", "veryfast",
            "-pix_fmt", "yuv420p", "-movflags", "+faststart", movie], check=True)
    if imageio_ffmpeg.count_frames_and_secs(str(movie))[0] != 864:
        raise RuntimeError("frame count")
    with raw.open("rb") as stream:
        for frame, name in MARKS.items():
            stream.seek(frame_bytes * frame)
            target = folder / f"{name}.png"
            sp.run([*read, "pipe:0", "-frames:v", "1", "-pix_fmt", "rgb24", target],
                   check=True, input=stream.read(frame_bytes))
            g0.png(target)


def run(ue, action, build=False):
    sha = g0.git("rev-parse", "HEAD")
    name = dt.datetime.now().strftime("%Y%m%d-%H%M%S-") + sha[:8] + "-" + action
    dest = g0.ROOT / "Saved/G2" / name
    dest.mkdir(parents=True)
    meta = dict(sha=sha, run=name, action=action, map=MAP,
                source_changes=g0.git("status", "--porcelain", "--", "CloudTools.uproject",
                                      "Config", "Source", "Plugins", "Content", "Tests"),
                ue=json.loads((ue / "Build/Build.version").read_text(encoding="utf-8-sig")))
    (dest / "run.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    if build:
        g0.build(ue, dest, False)
    g0.execute(ue, dest, action, ["-G2Check", "-NoRestoreOpenAssetTabs", "-G2Run=" + name, *FLAGS[action]],
               ["[G2] CHECK PASS", "Map check complete: 0 Error(s), 0 Warning(s)"], MAP)
    if action == "perf":
        summarize(dest / "UI")
    elif action == "movie":
        encode(dest / "UI")
    elif action == "ui":
        for frame, mark in MARKS.items():
            if mark != "Stroke":
                g0.png(dest / "UI" / f"{mark}.png")
    elif action == "check":
        g0.png(dest / "UI/Deleted.png")
    g0.log(f"PASS {dest}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["open", "all", *FLAGS])
    parser.add_argument("--ue", default=os.getenv("UE_ROOT"))
    args = parser.parse_args()
    ue = g0.find_engine(args.ue)
    if args.action == "open":
        sp.Popen([ue / "Binaries/Win64/UnrealEditor.exe", g0.PROJECT, MAP,
                  *g0.COMMON, "-CloudPainter"], cwd=g0.ROOT)
    elif args.action == "all":
        for task in ("check", "perf", "movie"):
            run(ue, task, build=(task == "check"))
    else:
        run(ue, args.action)


if __name__ == "__main__":
    main()
