"""Pack the offline Blender throws for playback in the world table. Requires Pillow."""

from math import ceil, sin, cos
from pathlib import Path
import json

from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "output/world/dice-render"
TARGET = ROOT / "web/world/public/dice"
CELL = 144
STILL = 216
COLS = 8


def tile(path, size):
    with Image.open(path) as source:
        a, b, c, d = source.getbbox()
        if min(a, b, source.width - c, source.height - d) < 1:
            raise ValueError(f"{path} clipped")
        frame = source.convert("RGBA").resize((size, size), Image.Resampling.LANCZOS)
    # Keep alpha and the silhouettes sharp when smoothing path-tracing noise.
    blurred = frame.filter(ImageFilter.GaussianBlur(0.55))
    mask = frame.getchannel("A").filter(ImageFilter.MinFilter(3)).point(lambda a: 255 if a == 255 else 0)
    return Image.composite(blurred, frame, mask)


def pack(sides, face, still):
    key = f"{sides}-{face}"
    folder = SOURCE / key
    take = json.loads((folder / "frames.json").read_text())
    if (sides, face) != (take["sides"], take["face"]):
        raise ValueError(f"Unexpected clip in {folder}")
    poses = take["frames"]
    factor = 1.19 if sides == 6 else 0.954
    span = take["span"]
    c, s = cos(take["tilt"]), sin(take["tilt"])
    length = abs(min(p[0] for p in poses))
    motion = []
    sheet = Image.new("RGBA", (COLS * CELL, ceil((len(poses) - 1) / COLS) * CELL))
    for i, (x, y, z) in enumerate(poses[:-1]):
        sheet.paste(tile(folder / f"{i:03d}.png", CELL), (i % COLS * CELL, i // COLS * CELL))
        # Project center, height over felt, and perspective for the tracking
        # camera once. Store thousandths of a slot. Horizontal travel uses
        # the available space on each line of the player's tray.
        scale = factor * 16 / (16 - z * c + y * s)
        shadow = -y * c / span * scale
        lift = z * s / span * scale
        # The roll and its shadow may move above or below their resting
        # spot. Compress the crosswise drift to stay inside a narrow row.
        height = max(0, z)
        motion.append(
            [
                round(v * 1000)
                for v in (
                    x / length,
                    shadow * 0.47 - lift,
                    shadow * 0.47,
                    scale,
                    max(0.6, 1 - height * 0.2),
                    max(0.18, 1 - height * 0.42),
                )
            ]
        )
    sheet.save(TARGET / (key + ".webp"), quality=78, method=5, alpha_quality=82)
    col = (face - 1) % 6
    row = (face - 1) // 6 + (1 if sides == 12 else 0)
    for shift, file in [(0, f"{len(poses)-1:03d}.png"), (3, "gold.png")]:
        # Trim transparent padding around the cube in its resting pose.
        img = tile(folder / file, round(STILL * factor))
        offset = (STILL - img.width) // 2
        cell = Image.new("RGBA", (STILL, STILL))
        cell.paste(img, (offset, offset))
        if any(a == 0 for a in cell.getbbox()[:2]) or max(cell.getbbox()[2:]) == STILL:
            raise ValueError("Resting face cropped: " + key)
        still.paste(cell, (col * STILL, (row + shift) * STILL))
    return motion


def main():
    TARGET.mkdir(exist_ok=True, parents=True)
    still = Image.new("RGBA", (6 * STILL, 6 * STILL))
    frames = {}
    for sides in (6, 12):
        for face in range(1, sides + 1):
            frames[f"{sides}-{face}"] = pack(sides, face, still)
    still.save(TARGET / "faces.webp", quality=92, method=5, alpha_quality=95)
    (TARGET / "motion.json").write_text(json.dumps(frames, separators=(",", ":")) + "\n")


if __name__ == "__main__":
    main()
