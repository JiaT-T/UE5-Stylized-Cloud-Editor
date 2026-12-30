"""Check fixed G1 probes. Original PNGs and motion still need visual review."""
from pathlib import Path
from statistics import mean, median
from math import tan, radians
import sys

from PIL import Image, ImageChops, ImageStat

task, folder = sys.argv[1:]
root = Path(folder)


def check(test, label):
    if not test:
        raise ValueError(label)


def read(name):
    with Image.open(root / (name + ".png")) as file:
        if task == "stills":
            check(file.size == (1920, 1080), name)
        return file.convert("RGB")


def change(left, right, box=None):
    a, b = read(left), read(right)
    diff = ImageChops.difference(a, b)
    if box:
        diff = diff.crop(box)
    mae = mean(ImageStat.Stat(diff).mean)
    print(left, right, "RGB MAE", round(mae, 4))
    return mae


def editor():
    check(change("Default", "Thin") > 1, "thickness property")
    check(change("Thin", "NoCloud") > 1, "density property")
    check(change("Default", "Restored") < 2, "reset property")


def stills():
    # Confirm the complete matrix, including the independent old shader controls.
    for sun in "ACD":
        for view in (1, 5, 6):
            read(f"Cumulus_{view}_{sun}")
    for view in (1, 2):
        for sun in "BC":
            read(f"Cumulus_{view}_{sun}")
    for case in ("Arc", "MatchedArc", "Legacy", "Cumulus"):
        for view in (1, 2, 3):
            read(f"{case}_{view}_A")
    for case in ("Legacy_5_C", "Legacy_6_C", "Legacy_5_D"):
        read(case)
    check(change("Cumulus_1_A", "Thin_1_A") > 2, "layer height inactive")
    check(change("Cumulus_1_A", "Low_1_A") > 1, "extinction inactive")
    check(change("CircleG1_3_A", "Cumulus_3_A") > 1, "mask inactive")
    for sample in ("Coarse", "Smooth", "Seed"):
        check(change("Cumulus_5_C", sample + "_5_C") > 1, sample)
    check(change("Cumulus_5_C", "Repeat_5_C") < 2, "seed did not repeat")
    for view in (1, 3):
        # Switching off the native layer also changes the sky capture/composition path.
        # Compare like for like, and separately disclose the cost of that path in the image.
        check(change(f"None_{view}_A", f"Zero_{view}_A") < 1, "disabled zero residual")
        check(change(f"Outside_{view}_A", f"ZeroVisible_{view}_A") < 1, "visible zero residual")
        change(f"None_{view}_A", f"ZeroVisible_{view}_A")
    # Avoid the horizon. This demonstrates differential responses, not physical luminance.
    for sun in ("C", "D"):
        check(change("Cumulus_5_A", f"Cumulus_5_{sun}", (420,350,1500,880)) > 4, sun)
    # Look straight down. Sky and cloud shadow cannot count as bright cloud.
    focal = 960 / tan(radians(34))
    for mode, height, y0 in [("Cumulus", 2.58, -.35), ("MatchedArc", 1.9, 2.18)]:
        photo = read(mode + "_4_A")
        def brightness(x, y):
            u = round(960 + y*focal/(27-height))
            v = round(540 - x*focal/(27-height))
            return round(median(mean(photo.getpixel((u+i, v+j)))
                                for i in range(-6,7) for j in range(-6,7)), 1)
        vals = [brightness(x, y+y0) for x,y in [(0,0),(8,0),(-8,0),(0,8),(0,-8)]]
        print(mode, "centre and 8 km shifts", vals)
        check(vals[0] > 140 and max(vals[1:]) < 140, "check adjacent tiles")
        if mode == "MatchedArc":
            print("arc centre", brightness(0,0))
            check(brightness(0,0) < 140, "arc opening filled")


{"editor": editor, "stills": stills}[task]()
print("G1", task, "probes PASS")
