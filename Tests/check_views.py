"""Read-only image checks for the fixed A0 views. Supplement visual review."""
from pathlib import Path
from statistics import median
import math
import sys

from PIL import Image

root = Path(sys.argv[1])
focal = 960 / math.tan(math.radians(34))


def patch(image, col, row):
    # Average of encoded channels, then spatial median. This is not photometry.
    return round(median(sum(image.getpixel((x, y))) / 3
                        for y in range(round(row) - 7, round(row) + 8)
                        for x in range(round(col) - 7, round(col) + 8)), 1)


def load(name):
    with Image.open(root / (name + ".png")) as source:
        if source.size != (1920, 1080):
            raise ValueError(name)
        return source.convert("RGB")


def check(condition, note):
    if not condition:
        raise ValueError(note)


# Sample centres away from the tower. View 3 faces -Z with screen up = +X.
# These broad tests are specific to A0's fixed exposure and ground color.
for shape, hits in [("Circle", "11100"), ("Square", "10010"), ("Arc", "01110")]:
    top = load(shape + "_3_A")
    scale = focal / (11.2 - 1.9)
    points = [(0.45, 0), (0, 2.18), (2.18, 0), (1.72, 1.72), (-3.35, 0)]
    values = [patch(top, 960 + y * scale, 540 - x * scale) for x, y in points]
    actual = "".join("1" if v >= 142 else "0" for v in values)
    print(shape, "V3", points, values, "bright", actual, "expected", hits)
    check(actual == hits, f"{shape}: check shape and projection")

    # If the mask tiled, the same bright point would occur one footprint away.
    wide = load(shape + "_4_A")
    scale = focal / (27 - 1.9)
    y0 = 2.18 if shape == "Arc" else .45
    shifts = [(0, 0), (8, 0), (-8, 0), (0, 8), (0, -8)]
    values = [patch(wide, 960 + (y + y0) * scale, 540 - x * scale) for x, y in shifts]
    print(shape, "V4", "base", (0, y0), "shifts", shifts, values)
    check(values[0] >= 142 and max(values[1:]) < 142, "suspected repeat")

# Same ground sample with/without Arc and with both directional light rotations.
# Both points lie outside the foreground cloud in the overhead projection.
for sun, x, y in [("A", 3.65, 2.0), ("B", -3.65, 2.0)]:
    col, row = 960 + y * focal / 11.2, 540 - x * focal / 11.2
    clear, shaded = [patch(load(f"{mode}_3_{sun}"), col, row) for mode in ("None", "Arc")]
    print("sun", sun, "ground km", (x, y), "clear", clear, "arc", shaded)
    check(clear - shaded > 15, "check ground shadow")
print("A0 image probes PASS")
