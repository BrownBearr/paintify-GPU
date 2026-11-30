"""Frame-to-frame stability of painted videos, against their source clip.

    python tools/motion_stability.py source.mp4 painted_a.mp4 [painted_b.mp4 ...]
        [--size 640x360] [--fps 30] [--frames 150] [--warmup 5]

Each painted video is a Paintify export of the same source (same frame rate;
the script resamples all of them to --size and --fps with ffmpeg). Needs
ffmpeg on PATH and numpy.

Columns:
  still px changing   share of pixels whose source changed < 3/255 (eroded)
                      but whose painting changed > 6/255 since the last frame.
                      This is flicker; lower is better.
  moving px changing  the same over pixels whose source changed > 10/255.
  hold median         median number of frames a pixel's paint stays put
                      between changes. Higher reads as painted, not boiling.
  colour error        mean |painting - source| over 8x8 blocks. Lower tracks
                      the footage better.

Numbers from the steadier-video change (640x360, 30 fps, classic brush,
--temporal-diff 12) are in system_architecture.md under "Temporal repaint
corrects, it does not rebuild".
"""
import argparse
import subprocess
import sys

import numpy as np


def frames(path, w, h, fps, n):
    cmd = ['ffmpeg', '-v', 'error', '-i', path, '-vf', f'fps={fps},scale={w}:{h}:flags=area',
           '-frames:v', str(n), '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-']
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE)
    size = w * h * 3
    while True:
        buf = p.stdout.read(size)
        if len(buf) < size:
            break
        yield np.frombuffer(buf, np.uint8).reshape(h, w, 3).astype(np.float32) / 255
    p.wait()


def maxfilt(m, r):
    """Binary dilation by a (2r+1) square, without scipy."""
    out = m.copy()
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            out |= np.roll(np.roll(m, dy, 0), dx, 1)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('source')
    ap.add_argument('painted', nargs='+')
    ap.add_argument('--size', default='640x360')
    ap.add_argument('--fps', type=float, default=30)
    ap.add_argument('--frames', type=int, default=150)
    ap.add_argument('--warmup', type=int, default=5)
    a = ap.parse_args()
    w, h = map(int, a.size.lower().split('x'))
    src = list(frames(a.source, w, h, a.fps, a.frames))
    if len(src) < a.warmup + 2:
        sys.exit('source too short')
    rows = {}
    for path in a.painted:
        out = list(frames(path, w, h, a.fps, a.frames))
        n = min(len(src), len(out))
        still_c, mov_c, err = [], [], []
        hold = np.zeros((h, w), np.int32)
        holds = []
        for i in range(1, n):
            sd = np.abs(src[i] - src[i - 1]).max(2)
            od = np.abs(out[i] - out[i - 1]).max(2)
            moving = maxfilt(sd > 10 / 255, 2)
            still = ~maxfilt(~(sd < 3 / 255), 6)
            ch = od > 6 / 255
            hold += 1
            if i > a.warmup:
                holds.extend(hold[ch].tolist())
            hold[ch] = 0
            if i <= a.warmup:
                continue
            if still.any():
                still_c.append(ch[still].mean())
            if moving.any():
                mov_c.append(ch[moving].mean())
            bo = out[i][:h // 8 * 8, :w // 8 * 8].reshape(h // 8, 8, w // 8, 8, 3).mean((1, 3))
            bs = src[i][:h // 8 * 8, :w // 8 * 8].reshape(h // 8, 8, w // 8, 8, 3).mean((1, 3))
            err.append(np.abs(bo - bs).mean())
        rows[path] = (np.mean(still_c) if still_c else float('nan'),
                      np.mean(mov_c) if mov_c else float('nan'),
                      float(np.median(holds)) if holds else float('nan'),
                      np.mean(err), n)
    print(f"{'video':40s} {'still px changing':>18s} {'moving px changing':>19s} {'hold median':>12s} {'colour error':>13s} {'frames':>7s}")
    for k, (s, m, hm, e, n) in rows.items():
        print(f'{k[-40:]:40s} {s:18.2%} {m:19.2%} {hm:12.0f} {e:13.4f} {n:7d}')


if __name__ == '__main__':
    main()
