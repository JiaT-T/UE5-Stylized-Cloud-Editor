"""Independent G1 fixture sharing A0 camera motion, render checks and CSV timings."""
from __future__ import annotations

import argparse
import datetime as dt
import json
import os
from pathlib import Path
import subprocess as sp
import sys

import g0
import metrics

MAP = "/Game/Examples/G1"
MODES = ("None", "Arc", "MatchedArc", "Legacy", "Cumulus")
VIEWS = ("Cumulus", "Legacy", "MatchedArc", "Arc", "None", "Thin", "Low",
         "Seed", "Repeat", "Smooth", "Coarse", "CircleG1", "Zero", "ZeroVisible", "Outside")


def editor(ue, dest):
    g0.execute(ue, dest, "Editor", ["-G1EditorCheck", "-NoRestoreOpenAssetTabs"],
               ["[G0] Editor loaded.", "[T01] EditorCheck PASS",
                "Map check complete: 0 Error(s), 0 Warning(s)",
                *[f"[G1Editor] {s} " for s in ("Default", "Thin", "NoCloud", "Restored")]], MAP)
    g0.run([sys.executable, g0.ROOT / "Tests/check_g1.py", "editor", dest / "Editor"],
           dest / "editor_probes.txt")


def stills(ue, dest):
    g0.capture(ue, dest, "Stills", "Cumulus", MAP)
    g0.run([sys.executable, g0.ROOT / "Tests/check_g1.py", "stills", dest / "Stills"],
           dest / "probes.txt")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["open", "view", "tour", "editor", "stills",
                                           "movie", "perf", "all", "summary"])
    parser.add_argument("--ue", default=os.getenv("UE_ROOT"))
    parser.add_argument("--mode", choices=VIEWS, default="Cumulus")
    parser.add_argument("--view", type=int, choices=range(1, 7), default=5)
    parser.add_argument("--sun", choices=list("ABCD"))
    parser.add_argument("--clean", action="store_true", help="Clean before all")
    parser.add_argument("--folder", type=Path, help="Raw performance directory for summary")
    args = parser.parse_args()
    if args.action == "summary":
        if not args.folder:
            parser.error("summary requires --folder")
        metrics.reduce_captures(args.folder, MODES)
        return

    ue = g0.find_engine(args.ue)
    if args.action in ("open", "view", "tour"):
        flags = []
        if args.action != "open":
            sun = args.sun or ("A" if args.action == "tour" else "C")
            # Tour moves the camera but keeps its initial FOV. Start from the A0 lens.
            view = 1 if args.action == "tour" else args.view
            flags = ["-game", *g0.WINDOW, "-A0Mode=" + args.mode, f"-A0View={view}",
                     "-A0Task=" + args.action.title(), "-G1Sun=" + sun]
        sp.Popen([ue / "Binaries/Win64/UnrealEditor.exe", g0.PROJECT, MAP, *g0.COMMON, *flags],
                 cwd=g0.ROOT)
        return

    sha = g0.git("rev-parse", "HEAD")
    run_id = dt.datetime.now().strftime("%Y%m%d-%H%M%S-") + sha[:8]
    dest = g0.ROOT / "Saved/G1" / run_id
    dest.mkdir(parents=True)
    g0.log(f"Run {dest}")
    meta = dict(sha=sha, run=run_id, action=args.action, clean=args.clean,
                source_changes=g0.git("status", "--porcelain", "--", "CloudTools.uproject",
                                      "Config", "Source", "Plugins", "Content", "Tests"),
                ue=json.loads((ue / "Build/Build.version").read_text(encoding="utf-8-sig")),
                python=sys.version.split()[0])
    (dest / "run.json").write_text(json.dumps(meta, indent=2), encoding="utf-8")
    if args.action == "all":
        g0.build(ue, dest, args.clean)
    if args.action in ("editor", "all"):
        editor(ue, dest)
    if args.action in ("stills", "all"):
        stills(ue, dest)
    if args.action in ("movie", "all"):
        g0.movie(ue, dest, "Cumulus", MAP)
        g0.run([sys.executable, g0.ROOT / "Tests/check_g1_motion.py", dest / "Movie"],
               dest / "sequence.txt")
    if args.action in ("perf", "all"):
        g0.perf(ue, dest, MODES, MAP)
    g0.log(f"Done {dest}")


if __name__ == "__main__":
    main()
