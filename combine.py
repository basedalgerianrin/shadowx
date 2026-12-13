"""Join every GIF in ./screens into one (the keyboard holds 250 frames)."""
import glob, os
from PIL import Image, ImageSequence

HERE = os.path.dirname(os.path.abspath(__file__))
SIZE, EACH = (96, 160), 18
JELLY_FRAMES = 10  # shortened: this animation barely changes
# Bleach is picked by source frame number: a short intro, then the whole laser
# charge (16-26) with frames 17-23 held twice so it lasts longer.
BLEACH = [0, 4, 8, 9, 10, 14, 16] + [n for n in range(17, 24) for _ in range(2)] + [24, 25, 26]

def timeline(path):
    """Return (frame, duration_ms) pairs, each frame fitted onto a black screen."""
    out = []
    for f in ImageSequence.Iterator(Image.open(path)):
        rgba = f.convert("RGBA")
        rgba.thumbnail(SIZE, Image.LANCZOS)
        screen = Image.new("RGB", SIZE, "black")
        screen.paste(rgba, ((SIZE[0] - rgba.width) // 2, (SIZE[1] - rgba.height) // 2), rgba)
        out.append((screen, f.info.get("duration") or 100))
    return out

def sample(frames, step_ms, count):
    """Pick count frames at a fixed time step, looping the source as needed."""
    total = sum(d for _, d in frames)
    picked = []
    for k in range(count):
        t = (k * step_ms) % total
        for img, d in frames:
            if t < d:
                break
            t -= d
        picked.append(img)
    return picked

files = sorted(glob.glob(os.path.join(HERE, "screens", "*.gif")))
sources = [timeline(f) for f in files]
frames = []
for path, source in zip(files, sources):
    name = os.path.basename(path)
    if "bleach" in name:
        frames += [source[n][0] for n in BLEACH]
    else:
        frames += sample(source, 100, JELLY_FRAMES if "jelly" in name else EACH)
assert len(frames) <= 250

# Pillow merges identical neighbours, but the keyboard has one delay for all
# frames, so mark every other frame with a near-black corner pixel.
frames = [f.copy() for f in frames]
for f in frames[1::2]:
    f.putpixel((SIZE[0] - 1, SIZE[1] - 1), (24, 24, 24))
out = os.path.join(HERE, "combined-smooth.gif")
frames[0].save(out, save_all=True, append_images=frames[1:], duration=100, loop=0)
saved = Image.open(out)
print(len(files), "animations,", saved.n_frames, "frames,", os.path.getsize(out) // 1024, "KB")
