"""Win64 G0 fixture runner. All new results go under Saved/G0, never Evidence."""
from __future__ import annotations

import argparse
import datetime as dt
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess as sp
import sys
import time
import winreg

from metrics import MODES, reduce_captures

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / "CloudTools.uproject"
MAP = "/Game/Examples/A0"
COMMON = ["-d3d12", "-nosplash", "-nop4", "-NoLiveCoding", "-NoMessaging", "-NoUdpMessaging"]
BATCH = ["-unattended", "-NoCrashDialog", "-RenderOffscreen", "-NoSound", "-culture=en",
         "-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False"]
WINDOW = ["-windowed", "-ResX=1920", "-ResY=1080", "-ForceRes"]
FIXED = ["-deterministic", "-fps=30"]
TESTS = ["editor", "stills", "perf", "movie"]


def find_engine(root):
    if not root:
        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"SOFTWARE\Epic Games\Unreal Engine\Builds") as key:
                root = winreg.QueryValueEx(key, "5.9")[0]
        except OSError:
            with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\EpicGames\Unreal Engine\5.9") as key:
                root = winreg.QueryValueEx(key, "InstalledDirectory")[0]
    engine = Path(root).resolve() / "Engine"
    version = json.loads((engine / "Build/Build.version").read_text(encoding="utf-8-sig"))
    if (version["MajorVersion"], version["MinorVersion"]) != (5, 9):
        raise ValueError("G0 requires UE 5.9. Pass --ue <directory containing Engine>.")
    return engine


def git(*args):
    return sp.check_output(["git", *args], cwd=ROOT, encoding="utf-8").strip()


def log(message):
    print(dt.datetime.now().isoformat(timespec="seconds"), message, flush=True)


def run(cmd, output, timeout=1800):
    log(sp.list2cmdline(list(map(str, cmd))))
    start = time.monotonic()
    with output.open("wb") as stream:
        sp.run(cmd, cwd=ROOT, stdout=stream, stderr=sp.STDOUT,
               check=True, timeout=timeout, creationflags=sp.CREATE_NO_WINDOW)
    seconds = time.monotonic() - start
    log(f"exit=0 elapsed={seconds:.3f}s")
    return seconds


def build(ue, dest, clean):
    args = [ue / "Build/BatchFiles/Build.bat", "CloudToolsEditor", "Win64", "Development",
            f"-Project={PROJECT}", "-WaitMutex", "-NoHotReloadFromIDE", "-NoUBA"]
    if clean:
        run([*args, "-clean"], dest / "clean.txt")
    run(args, dest / "build.txt")


def execute(ue, dest, name, flags, expected, map_name=MAP):
    logfile = dest / f"{name}.log"
    command = [ue / "Binaries/Win64/UnrealEditor-Cmd.exe", PROJECT, map_name,
               *COMMON, *BATCH, *flags, f"-A0Run={dest.name}", f"-abslog={logfile}",
               "-stdout", "-FullStdOutLogOutput"]
    elapsed = run(command, dest / (name + ".out"))
    raw = logfile.read_text(encoding="utf-8-sig", errors="replace")
    for token in ["[G0] Runtime loaded", "LogExit: Exiting.", "D3D12", "SM6", *expected]:
        if token not in raw:
            raise RuntimeError(f"{logfile} lacks {token}")
    errors = [s for s in raw.splitlines()
              if re.search(r": Error:|Fatal error:|Ensure condition failed|Failed to compile Material", s)]
    if errors:
        raise RuntimeError(f"{logfile}: {errors[:3]}")
    return elapsed


def png(path):
    with path.open("rb") as file:
        data = file.read(24)
    if data[:8] != b"\x89PNG\r\n\x1a\n" or struct.unpack(">II", data[16:]) != (1920, 1080):
        raise RuntimeError(f"invalid capture size {path}")


def capture(ue, dest, task, mode="Arc", map_name=MAP):
    flags = ["-game", *WINDOW, *FIXED, "-A0Task=" + task, "-A0Mode=" + mode]
    return execute(ue, dest, task + mode, flags,
                   ["[A0] viewport=1920x1080", "[A0] r.ScreenPercentage=100",
                    "[A0] sg.EffectsQuality=1", "[A0] r.DynamicRes.OperationMode=0",
                    "[A0] r.VolumetricRenderTarget.Mode=1", "[A0] tracingMaxKm=14.00",
                    "[A0] r.HZBOcclusion=1", "[A0] r.AllowOcclusionQueries=true",
                    f"[A0] complete task={task} mode={mode}"], map_name)


def editor(ue, dest):
    labels = ("None", "Native", "Circle", "Square", "Arc")
    for index in (1, 2):
        name = f"Editor{index}"
        execute(ue, dest, name, ["-A0EditorCheck", "-NoRestoreOpenAssetTabs", "-LogCmds=LogAutomationTest Log"],
                ["[G0] Editor loaded.", "[T01] EditorCheck PASS", "Map check complete: 0 Error(s), 0 Warning(s)",
                 *[f"Editor preview {label} OK" for label in labels]])
        captures = dest / "Editor"
        if any(not (captures / f"{label}.png").is_file() for label in labels):
            raise RuntimeError("Missing editor viewport capture")
        captures.rename(dest / name)


def stills(ue, dest):
    capture(ue, dest, "Stills")
    names = [f"{mode}_{view}_A" for mode in (*MODES, "Square", "Circle")
             for view in range(1, 5) if mode != "Native" or view < 4]
    for name in [*names, "Arc_1_B", "Arc_2_B", "Arc_3_B", "None_3_B"]:
        png(dest / "Stills" / (name + ".png"))
    run([sys.executable, ROOT / "Tests/check_views.py", dest / "Stills"], dest / "probes.txt")


def perf(ue, dest, modes=MODES, map_name=MAP):
    folder = dest / "Perf"
    folder.mkdir(exist_ok=True)
    smi = shutil.which("nvidia-smi")
    for mode in modes:
        monitor = None
        with (folder / (mode + "_device.csv")).open("wb") as stream:
            if smi:
                monitor = sp.Popen([smi, "--query-gpu=timestamp,name,driver_version,pstate,power.draw,power.limit,"
                                    "temperature.gpu,utilization.gpu,memory.used,memory.total,clocks.gr",
                                    "--format=csv,nounits", "-lms", "250"],
                                   stdout=stream, creationflags=sp.CREATE_NO_WINDOW)
            try:
                capture(ue, dest, "Perf", mode, map_name)
            finally:
                if monitor is not None:
                    monitor.terminate()
                    monitor.wait()
    reduce_captures(folder, modes)


def movie(ue, dest, mode="Arc", map_name=MAP):
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        import imageio_ffmpeg
        ffmpeg = imageio_ffmpeg.get_ffmpeg_exe()
    capture(ue, dest, "Movie", mode, map_name)
    for frame in range(360):
        png(dest / "Movie" / f"{frame:04}.png")
    run([sys.executable, ROOT / "Tests/check_motion.py", dest / "Movie"], dest / "motion.txt")
    video = dest / f"{map_name.split('/')[-1]}_{mode}.mp4"
    run([ffmpeg, "-framerate", "30", "-start_number", "0", "-i", dest / "Movie/%04d.png",
         "-frames:v", "360", "-an", "-c:v", "libx264", "-preset", "medium", "-crf", "16",
         "-pix_fmt", "yuv420p", "-movflags", "+faststart", video], dest / "encode.txt")
    run([ffmpeg, "-v", "error", "-xerror", "-i", video, "-f", "null", "-"], dest / "decode.txt")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("action", choices=["build", "open", "view", "tour", *TESTS, "all"])
    cli.add_argument("--ue", default=os.getenv("UE_ROOT"), help="UE 5.9 install root containing Engine")
    cli.add_argument("--clean", action="store_true", help="Clean editor target before build/all")
    cli.add_argument("--mode", default="Arc", choices=[*MODES, "Circle", "Square"])
    cli.add_argument("--view", type=int, default=1, choices=range(1, 5))
    cli.add_argument("--sun", choices=["A", "B"], default="A")
    args = cli.parse_args()
    ue = find_engine(args.ue)
    if args.action in ("open", "view", "tour"):
        opts = []
        if args.action != "open":
            opts = ["-game", *WINDOW, "-A0Mode=" + args.mode, f"-A0View={args.view}",
                    "-A0Task=" + args.action.title()]
            if args.sun == "B":
                opts.append("-A0SunB")
        sp.Popen([ue / "Binaries/Win64/UnrealEditor.exe", PROJECT, MAP, *COMMON, *opts], cwd=ROOT)
        return

    sha = git("rev-parse", "HEAD")
    run_id = dt.datetime.now().strftime("%Y%m%d-%H%M%S-") + sha[:8]
    dest = ROOT / "Saved/G0" / run_id
    dest.mkdir(parents=True)
    log(f"Run {dest}")
    meta = {
        "sha": sha, "run": run_id, "action": args.action, "clean": args.clean,
        "source_changes": git("status", "--porcelain", "--", "CloudTools.uproject",
                              "Config", "Source", "Plugins", "Content", "Tests"),
        "ue": json.loads((ue / "Build/Build.version").read_text(encoding="utf-8-sig")),
        "python": sys.version.split()[0],
    }
    (dest / "run.json").write_text(json.dumps(meta, indent=2), encoding="utf-8")
    if args.action in ("build", "all"):
        build(ue, dest, args.clean)
    for command in (editor, stills, perf, movie):
        if args.action in ("all", command.__name__):
            command(ue, dest)
    log(f"Done {dest}")


if __name__ == "__main__":
    main()
