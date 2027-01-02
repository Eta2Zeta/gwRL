"""Pack the fixed-camera Blender throws for the world table. Requires Pillow."""

from math import ceil
from pathlib import Path
import json

from PIL import Image, ImageChops, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "output/world/dice-render"
TARGET = ROOT / "web/world/public/dice"
CELL = 164
STILL = 216
COLS = 8


def tile(path, size):
    with Image.open(path) as source:
        a, b, c, d = source.getbbox()
        if min(a, b, source.width - c, source.height - d) < 1:
            raise ValueError(f"{path} clipped")
        frame = source.convert("RGBA").resize((size, size), Image.Resampling.LANCZOS)
    # Preserve hard silhouettes and smooth only path-tracing noise.
    blurred = frame.filter(ImageFilter.GaussianBlur(0.5))
    mask = frame.getchannel("A").filter(ImageFilter.MinFilter(3)).point(lambda a: 255 if a == 255 else 0)
    return Image.composite(blurred, frame, mask)


def put_frame(sheet, size, col, row, body, shadow):
    # Each row holds the bodies above their half-resolution shadow masks.
    # Keep the shadow separate so it never darkens a neighboring die.
    x, y = col * size, row * (size + size // 2)
    sheet.paste(tile(body, size), (x, y))
    with Image.open(shadow) as source:
        mask = source.getchannel("A").resize((size // 2, size // 2), Image.Resampling.LANCZOS)
    # Feather the outer fringe where an oblique light reaches a crop edge.
    edge = Image.new("L", mask.size)
    inset = size // 20
    ImageDraw.Draw(edge).rounded_rectangle((inset, inset, mask.width - inset, mask.height - inset),
                                          radius=2 * inset, fill=255)
    edge = edge.filter(ImageFilter.GaussianBlur(inset / 2))
    ink = Image.new("RGBA", mask.size, (0, 8, 9))
    ink.putalpha(ImageChops.multiply(mask, edge))
    sheet.paste(ink, (x, y + size))


def pack(sides, face, still):
    key = f"{sides}-{face}"
    folder = SOURCE / key
    take = json.loads((folder / "frames.json").read_text())
    if (sides, face, 60) != (take["sides"], take["face"], take["fps"]):
        raise ValueError(f"Unexpected clip in {folder}")
    poses = take["frames"]
    x0, y0 = poses[-1]
    # One unit is a thousandth of the crop width in either direction.
    # The browser restores these offsets without rescaling the path.
    unit = 1000 / take["size"]
    sheet = Image.new("RGBA", (COLS * CELL, ceil((len(poses) - 1) / COLS) * CELL * 3 // 2))
    motion = []
    for i, (x, y) in enumerate(poses[:-1]):
        put_frame(sheet, CELL, i % COLS, i // COLS, folder / f"{i:03d}.png", folder / f"shadow-{i:03d}.png")
        motion.append([round((x - x0) * unit), round((y - y0) * unit)])
    sheet.save(TARGET / (key + ".webp"), quality=80, method=5, alpha_quality=80)

    col = (face - 1) % 6
    row = (face - 1) // 6 + (1 if sides == 12 else 0)
    last = len(poses) - 1
    for shift, file in [(0, f"{last:03d}.png"), (3, "gold.png")]:
        put_frame(still, STILL, col, row + shift, folder / file, folder / f"shadow-{last:03d}.png")
    return motion


def main():
    TARGET.mkdir(exist_ok=True, parents=True)
    still = Image.new("RGBA", (6 * STILL, 9 * STILL))
    frames = {}
    for sides in (6, 12):
        for face in range(1, sides + 1):
            frames[f"{sides}-{face}"] = pack(sides, face, still)
    still.save(TARGET / "faces.webp", quality=92, method=5, alpha_quality=95)
    (TARGET / "motion.json").write_text(json.dumps(frames, separators=(",", ":")) + "\n")


if __name__ == "__main__":
    main()
