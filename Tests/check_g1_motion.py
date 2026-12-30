"""Read all uncompressed flight frames. Review coarse temporal outliers and surface noise separately."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import sys
from PIL import Image, ImageChops, ImageStat

root = Path(sys.argv[1])


def reduce_frame(index):
    with Image.open(root / f"{index:04d}.png") as image:
        if image.size != (1920, 1080):
            raise ValueError(index)
        return image.convert("L").resize((192, 108), Image.Resampling.BOX)


with ThreadPoolExecutor(max_workers=6) as workers:
    frames = list(workers.map(reduce_frame, range(360)))
pairs = [(ImageStat.Stat(ImageChops.difference(a, b)).mean[0], i)
         for i, (a, b) in enumerate(zip(frames, frames[1:]), 1)]
print("359 adjacent pairs, 192 x 108 box average, 8-bit luma MAE")
for start, end in ((0, 359), (145, 190), (300, 359)):
    peak = sorted(pairs[start:end], reverse=True)[:5]
    print(start, end, "peak (MAE, frame)", [(round(d, 3), i) for d, i in peak])
if max(pairs)[0] > 12:
    raise SystemExit("Large adjacent change: inspect motion at the reported frames")
print("No whole-frame jump detected. Inspect the original video for local shimmer and ghosting.")
