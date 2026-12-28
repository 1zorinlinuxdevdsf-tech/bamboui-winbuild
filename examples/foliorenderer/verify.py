# Copyright 2026 BamboUI Contributors
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# SPDX-License-Identifier: Apache-2.0

#!/usr/bin/env python3
"""Compare a FolioRenderer capture with the 1195x751 reference capture.

Usage:
    python3 examples/foliorenderer/verify.py \
        examples/foliorenderer/reference.png \
        examples/foliorenderer/screenshots/foliorenderer.png \
        [--diff out.png]
"""
from __future__ import annotations

import argparse
import sys

import numpy as np
from PIL import Image


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference")
    parser.add_argument("capture")
    parser.add_argument("--diff", help="optional path for an amplified diff image")
    args = parser.parse_args()

    ref = np.asarray(Image.open(args.reference).convert("RGB"), dtype=np.int16)
    out = np.asarray(Image.open(args.capture).convert("RGB"), dtype=np.int16)
    if ref.shape != out.shape:
        print(f"size mismatch: reference {ref.shape[1]}x{ref.shape[0]} vs capture {out.shape[1]}x{out.shape[0]}")
        return 1

    delta = np.abs(ref - out)
    per_pixel = delta.max(axis=2)
    pixels = per_pixel.size
    exact = int(np.count_nonzero(per_pixel == 0))
    near = int(np.count_nonzero(per_pixel <= 2))
    visible = int(np.count_nonzero(per_pixel > 8))
    mae = float(delta.mean())
    rmse = float(np.sqrt(np.mean(delta.astype(np.float64) ** 2)))
    psnr = float("inf") if rmse == 0 else float(20 * np.log10(255.0 / rmse))

    # Regions that are pure background in the reference (no text/icons).
    bg_mask = np.ones(per_pixel.shape, dtype=bool)
    for x0, y0, x1, y1 in [
        (20, 13, 43, 34), (172, 13, 194, 34), (205, 13, 229, 34),
        (18, 52, 42, 76), (45, 55, 106, 76), (18, 94, 42, 116), (45, 96, 106, 116),
        (17, 713, 43, 738), (45, 716, 100, 738),
        (266, 10, 335, 35), (950, 10, 1190, 38),
        (310, 100, 475, 145), (310, 150, 410, 180), (312, 195, 580, 230),
        (962, 509, 980, 538),
    ]:
        bg_mask[y0:y1, x0:x1] = False
    bg_diff = int(np.count_nonzero(per_pixel[bg_mask]))

    print(f"resolution           : {ref.shape[1]} x {ref.shape[0]}")
    print(f"mean absolute error  : {mae:.4f} / 255")
    print(f"RMSE                 : {rmse:.4f} / 255")
    print(f"PSNR                 : {psnr:.2f} dB")
    print(f"exact pixels         : {exact}/{pixels} ({100.0 * exact / pixels:.3f}%)")
    print(f"within +/-2 levels   : {near}/{pixels} ({100.0 * near / pixels:.3f}%)")
    print(f"pixels with diff > 8 : {visible}/{pixels} ({100.0 * visible / pixels:.3f}%)")
    print(f"background pixels changed: {bg_diff}")

    if args.diff:
        amp = np.clip(delta.max(axis=2) * 4, 0, 255).astype(np.uint8)
        Image.fromarray(np.stack([amp, amp, amp], axis=2)).save(args.diff)
        print(f"diff image written to {args.diff}")
    return 0 if (ref.shape == out.shape and bg_diff == 0) else 2


if __name__ == "__main__":
    sys.exit(main())
