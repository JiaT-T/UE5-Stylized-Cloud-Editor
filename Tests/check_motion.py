"""Regression for alternate-frame ground loss during the final A0 climb."""
from pathlib import Path
from statistics import median
import sys

from PIL import Image

# Both patches remain outside the cloud and shadow in the final 60 route frames.
root = Path(sys.argv[1])
history = []
for step in range(300, 360):
    with Image.open(root / f"{step:04}.png") as frame:
        history.append([median(frame.getpixel((x + offset, 567))[1] for offset in range(-5, 6))
                        for x in (202, 1717)])
for col in (0, 1):
    values = [row[col] for row in history]
    jumps = [abs(b - a) for a, b in zip(values, values[1:])]
    print("x", (202, 1717)[col], "y 567 frames 300..359 G", min(values), max(values),
          "max step", max(jumps), "dark frames", [300+i for i,v in enumerate(values) if v < 90])
if any(v < 90 for row in history for v in row):
    raise SystemExit("A0 ground disappeared or exposure changed")
print("Ground continuity PASS")
