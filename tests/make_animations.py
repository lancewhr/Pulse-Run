"""Encode deterministic frames produced by pulse_run_p6 --record-dir."""
from pathlib import Path
import argparse
from PIL import Image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("frames", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    for name in ("runner", "bounce", "moving_obstacle", "gap", "particles"):
        paths = sorted((args.frames / name).glob("frame_*.png"))
        if not paths:
            raise SystemExit(f"No frames found for {name}; run --record-dir first.")
        frames = []
        for path in paths:
            with Image.open(path) as image:
                frames.append(image.convert("RGB").quantize(colors=128))
        destination = args.output / f"{name}.gif"
        frames[0].save(destination, save_all=True, append_images=frames[1:], duration=50, loop=0, disposal=2)
        print(f"{destination}: {len(frames)} frames")


if __name__ == "__main__":
    main()
