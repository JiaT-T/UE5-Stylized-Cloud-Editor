"""G3 mountain scene. Batches use separate D3D12 editor processes and fresh output paths."""
import argparse
import datetime as dt
import json
import os
import re
import subprocess as sp

import g0
import g2

MAPS = ("G3_C", "G3_Line", "G3_Arc", "G3_Ring", "G3_Cross")
EXAMPLES = {name.split("_")[1].lower(): name for name in MAPS[1:]}
TASKS = ["shapes", "mixed", "restart", "views", *EXAMPLES, "perf", "movie"]
MARKS = {10: "Blank", 205: "Arc", 279: "Moved", 373: "Wide", 414: "Loop",
         475: "Ground", 550: "Rear", 635: "High", 800: "Opposite", 1094: "Paint",
         1160: "Delete", 1204: "Restored", 1259: "Final"}


def encode(folder):
    import imageio_ffmpeg
    ff = imageio_ffmpeg.get_ffmpeg_exe()
    raw = folder / "window.bgra"
    frame_bytes = 1920 * 1080 * 4
    if raw.stat().st_size != frame_bytes * 1272:
        raise RuntimeError("incomplete UI recording")
    read = [ff, "-v", "error", "-n", "-f", "rawvideo", "-pixel_format", "bgra",
            "-video_size", "1920x1080", "-framerate", "24", "-i"]
    movie = folder / "G3_Summit.mp4"
    sp.run([*read, raw, "-an", "-c:v", "libx264", "-crf", "15", "-preset", "veryfast",
            "-pix_fmt", "yuv420p", "-movflags", "+faststart", movie], check=True)
    if imageio_ffmpeg.count_frames_and_secs(str(movie))[0] != 1272:
        raise RuntimeError("frame count")
    with raw.open("rb") as stream:
        for frame, name in MARKS.items():
            stream.seek(frame_bytes * frame)
            target = folder / f"{name}.png"
            sp.run([*read, "pipe:0", "-frames:v", "1", "-pix_fmt", "rgb24", target],
                   check=True, input=stream.read(frame_bytes))
            g0.png(target)


def run(ue, action, level=None, build=False):
    if action == "restart":
        saved = run(ue, "save")
        map_name = "/Game/Developers/G3_" + saved.name.replace("-", "_")
        loaded = run(ue, "load", map_name)

        def state(folder, name):
            log = (folder / (name+".log")).read_text(encoding="utf-8-sig", errors="replace")
            return re.search(r"-state source=([0-9a-f]+) mask=([0-9a-f]+)", log).groups()

        if state(saved, "save") != state(loaded, "load"):
            raise RuntimeError("drawing or mask changed on restart")
        return loaded

    if not level:
        example = EXAMPLES.get(action, "G3_Ring" if action in ("views", "perf") else "G3_C")
        level = "/Game/Examples/" + example
    sha = g0.git("rev-parse", "HEAD")
    name = dt.datetime.now().strftime("%Y%m%d-%H%M%S-") + sha[:8] + "-" + action
    dest = g0.ROOT / "Saved/G3" / name
    dest.mkdir(parents=True)
    mode = "-G3Example" if action in EXAMPLES else "-G3" + action.capitalize()
    meta = dict(sha=sha, run=name, action=action, map=level, mode=mode,
                source_changes=g0.git("status", "--porcelain", "--", "CloudTools.uproject",
                                      "Config", "Source", "Plugins", "Content", "Tests"),
                ue=json.loads((ue / "Build/Build.version").read_text(encoding="utf-8-sig")))
    (dest / "run.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    if build:
        g0.build(ue, dest, False)
    g0.execute(ue, dest, action, ["-G3Check", "-NoRestoreOpenAssetTabs", "-G3Run=" + name, mode],
               ["[G3] CHECK PASS", "Map check complete: 0 Error(s), 0 Warning(s)"], level)
    ui = dest / "UI"
    if action == "perf":
        g2.summarize(ui)
    elif action == "movie":
        encode(ui)
    elif action == "shapes":
        import check_g3
        check_g3.verify(ui, ui)
    else:
        for shot in ui.glob("*.png"):
            g0.png(shot)
    g0.log(f"PASS {dest}")
    return dest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["open", "all", *TASKS])
    parser.add_argument("--ue", default=os.getenv("UE_ROOT"))
    parser.add_argument("--map", choices=MAPS, default="G3_Ring", help="map for open")
    args = parser.parse_args()
    ue = g0.find_engine(args.ue)
    if args.action == "open":
        sp.Popen([ue / "Binaries/Win64/UnrealEditor.exe", g0.PROJECT, "/Game/Examples/" + args.map,
                  *g0.COMMON, "-CloudPainter"], cwd=g0.ROOT)
    elif args.action == "all":
        for task in TASKS:
            run(ue, task, build=(task == "shapes"))
    else:
        run(ue, args.action)


if __name__ == "__main__":
    main()
