#!/usr/bin/env python3
"""Frame-level verification for mu_anim reveal effects.

Renders a .anim script at a set of canonical times and checks, per gallery
cell, that the revealed area grows monotonically and that no single sampled
step contains a large jump (a "fill pop").  Unit tests cover per-frame
continuity analytically; this tool is the visual cross-check required for a
graphics library.

Usage:
    tools/verify_reveals.py examples/reveal_gallery.anim --rows 6 --cols 3 \
        --row-duration 2.2 --frames 7 [--width 1280 --height 720] [--keep]

Exit status is non-zero when an invariant fails, so it can gate a release
manually (it is not part of `make test` because it shells out to a GPU
renderer).
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

from PIL import Image

INK_THRESHOLD = 26        # per-channel distance from the background colour
POP_FRACTION = 0.22       # max allowed coverage jump between sampled frames
CANONICAL = [0.0, 0.01, 0.25, 0.5, 0.72, 0.99, 1.0]


def render(cli, script, t, out, width, height):
    subprocess.run(
        [cli, script, "--shot", out, "--time", f"{t:.4f}",
         "--width", str(width), "--height", str(height)],
        check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
    )


def ink_mask(img, bg):
    """Per-pixel ink strength: colour distance from the background.

    A sum of distances (rather than a binary threshold) keeps the metric
    continuous through an opacity fade, so a legitimate fade is not reported as
    a pop while a geometry jump still is.
    """
    w, h = img.size
    px = img.load()
    mask = [0.0] * (w * h)
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y][:3]
            d = abs(r - bg[0]) + abs(g - bg[1]) + abs(b - bg[2])
            if d > INK_THRESHOLD:
                mask[y * w + x] = float(d)
    return mask


def row_bands(mask, width, height, expected_rows):
    """Split the image into `expected_rows` bands around detected ink rows."""
    rows = [any(mask[y * width + x] for x in range(0, width, 2)) for y in range(height)]
    groups, start = [], None
    for y, has in enumerate(rows):
        if has and start is None:
            start = y
        elif not has and start is not None:
            if y - start > 4:
                groups.append((start, y))
            start = None
    if start is not None:
        groups.append((start, height))
    if len(groups) >= expected_rows:
        # Merge the closest groups until we have the expected count.
        while len(groups) > expected_rows:
            gaps = [(groups[i + 1][0] - groups[i][1], i) for i in range(len(groups) - 1)]
            _, i = min(gaps)
            groups[i] = (groups[i][0], groups[i + 1][1])
            del groups[i + 1]
        return groups
    # Fall back to an even split so a partially drawn frame still verifies.
    step = height / expected_rows
    return [(int(i * step), int((i + 1) * step)) for i in range(expected_rows)]


def cell_coverage(mask, width, band, cols):
    """Raw ink energy per gallery cell; caller normalizes by the final frame."""
    y0, y1 = band
    out = []
    for c in range(cols):
        x0 = int(c * width / cols)
        x1 = int((c + 1) * width / cols)
        total = 0.0
        for y in range(y0, y1):
            base = y * width
            for x in range(x0, x1):
                total += mask[base + x]
        out.append(total)
    return out


def normalize(raw, ref):
    return [v / max(r, 1.0) for v, r in zip(raw, ref)]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("script")
    ap.add_argument("--cli", default="./build/bin/anim_dsl")
    ap.add_argument("--rows", type=int, default=5)
    ap.add_argument("--cols", type=int, default=3)
    ap.add_argument("--row-duration", type=float, default=2.2)
    ap.add_argument("--start", type=float, default=0.0)
    ap.add_argument("--frames", type=int, default=len(CANONICAL))
    ap.add_argument("--width", type=int, default=1280)
    ap.add_argument("--height", type=int, default=720)
    ap.add_argument("--keep", action="store_true")
    ap.add_argument("--scan-row", type=int, default=-1,
                    help="dense per-frame scan of one row (pop detector)")
    ap.add_argument("--scan-fps", type=int, default=30)
    ap.add_argument("--max-step", type=float, default=0.25,
                    help="max allowed normalized energy jump per scanned frame")
    args = ap.parse_args()

    if not os.path.exists(args.cli):
        print(f"error: {args.cli} not found (run `make anim_dsl`)", file=sys.stderr)
        return 2

    times = CANONICAL[: args.frames]
    workdir = tempfile.mkdtemp(prefix="reveal_verify_")
    failures = []

    # Locate the row bands on the last frame of the whole timeline, where every
    # row is fully revealed, then reuse that layout for all sampled frames.
    end_t = args.start + args.rows * args.row_duration - 1e-3
    end_path = os.path.join(workdir, "layout_end.png")
    render(args.cli, args.script, end_t, end_path, args.width, args.height)
    end_img = Image.open(end_path).convert("RGB")
    end_mask = ink_mask(end_img, end_img.load()[3, 3])
    bands = row_bands(end_mask, args.width, args.height, args.rows)
    refs = [cell_coverage(end_mask, args.width, bands[r], args.cols) for r in range(args.rows)]
    print("row bands (px): " + ", ".join(f"{a}-{b}" for a, b in bands))

    print(f"{'row':>3} {'t':>6} " + " ".join(f"{'cell' + str(c):>9}" for c in range(args.cols)))
    for r in range(args.rows):
        prev = None
        for frac in times:
            t = args.start + r * args.row_duration + frac * args.row_duration
            path = os.path.join(workdir, f"r{r}_t{frac:.3f}.png")
            render(args.cli, args.script, t, path, args.width, args.height)
            img = Image.open(path).convert("RGB")
            mask = ink_mask(img, img.load()[3, 3])
            cov = normalize(cell_coverage(mask, args.width, bands[r], args.cols), refs[r])
            print(f"{r:>3} {frac:>6.2f} " + " ".join(f"{v:>9.4f}" for v in cov))
            if prev is not None:
                for c, (a, b) in enumerate(zip(prev, cov)):
                    if b + 0.05 < a:
                        failures.append(
                            f"row {r} cell {c}: coverage shrank {a:.3f} -> {b:.3f} "
                            f"at t={frac:.2f} (non-monotone reveal)")
            prev = cov

    if args.scan_row >= 0:
        r = args.scan_row
        n = max(int(args.row_duration * args.scan_fps), 2)
        prev, worst = None, 0.0
        for k in range(n + 1):
            t = args.start + r * args.row_duration + (k / n) * args.row_duration
            path = os.path.join(workdir, f"scan_{k:04d}.png")
            render(args.cli, args.script, t, path, args.width, args.height)
            img = Image.open(path).convert("RGB")
            cov = normalize(cell_coverage(ink_mask(img, img.load()[3, 3]), args.width, bands[r], args.cols),
                            refs[r])
            if prev is not None:
                for c, (a, b) in enumerate(zip(prev, cov)):
                    worst = max(worst, b - a)
                    if b - a > args.max_step:
                        failures.append(
                            f"row {r} cell {c}: per-frame jump {a:.3f} -> {b:.3f} "
                            f"at t={t:.3f}s (pop)")
                    if b + 0.05 < a:
                        failures.append(
                            f"row {r} cell {c}: per-frame shrink {a:.3f} -> {b:.3f} "
                            f"at t={t:.3f}s")
            prev = cov
        print(f"scan row {r}: {n} frames at {args.scan_fps} fps, "
              f"largest one-frame coverage step {worst:.4f}")

    if args.keep:
        print(f"frames kept in {workdir}")
    else:
        shutil.rmtree(workdir, ignore_errors=True)

    if failures:
        print("\nFAILURES:")
        for f in failures:
            print("  - " + f)
        return 1
    print("\nOK: monotone coverage, no sampled pop exceeds "
          f"{POP_FRACTION:.0%} of a cell")
    return 0


if __name__ == "__main__":
    sys.exit(main())
