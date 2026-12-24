#!/usr/bin/env python3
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

"""BamboUI startup benchmark layer.

Runs every built app several times, reads the JSON snapshot emitted by the core
at the first presented frame, and samples process CPU/RAM from /proc (plus
nvidia-smi when a real NVIDIA GPU is present). Results go to build/bench/.

Definitions used here:
  cold  - first launch of a given binary in the batch (optionally after
          dropping the OS page cache with --drop-caches, needs root).
  warm  - later launches of the same binary: code, fonts, themes and icons
          are already in the OS page cache. This is the number that matters
          for "opening the app again" and for comparisons between examples.
  wgsl  - default renderer: shaders compiled by Tint inside the process.
  spirv - BAMBOO_SPIRV=1: shaders compiled at build time, uploaded as SPIR-V.

Usage:
  python3 tools/bench.py --runs 5
  python3 tools/bench.py --runs 3 --apps bamboo_layout_system_example bamboo_text_example
  python3 tools/bench.py --drop-caches --runs 1   # careful: needs root
"""

import argparse
import json
import os
import statistics
import subprocess
import sys
import time
from pathlib import Path

FIELDS = [
    "total_ms", "glfw_ms", "text_ms", "components_ms", "build_ms", "layout_ms",
    "gpu_ms", "device_ms", "surface_ms", "pipelines_ms", "draw_ms",
    "paint_ms", "upload_ms", "present_ms",
    "cpu_ms", "wall_cpu_ms", "peak_rss_kb", "gpu_rss_mb", "nodes",
    "draw_calls", "rects", "glyphs", "images", "gpu_bytes_uploaded",
    "gpu_textures", "gpu_buffers", "gpu_pipelines", "gpu_shader_modules", "load1",
]

PRIMARY = ["total_ms", "cpu_ms", "peak_rss_kb", "gpu_bytes_uploaded", "nodes", "draw_calls"]


def load1():
    try:
        return float(Path("/proc/loadavg").read_text().split()[0])
    except (OSError, ValueError, IndexError):
        return 0.0


def wait_for_load(target, max_wait):
    """Never benchmark while the machine is busy; returns the load used."""
    deadline = time.monotonic() + max_wait
    current = load1()
    while target > 0 and current > target and time.monotonic() < deadline:
        time.sleep(0.5)
        current = load1()
    return current


def sample_process(pid):
    """CPU time, RSS and load at the moment of the first frame."""
    out = {"wall_cpu_ms": 0.0, "peak_rss_kb": 0, "gpu_rss_mb": 0, "load1": load1()}
    ticks = os.sysconf("SC_CLK_TCK")
    try:
        raw = Path(f"/proc/{pid}/stat").read_text()
        fields = raw[raw.rfind(")") + 2:].split()
        out["wall_cpu_ms"] = round((int(fields[11]) + int(fields[12])) * 1000.0 / ticks, 2)
    except (OSError, ValueError, IndexError):
        pass
    try:
        for line in Path(f"/proc/{pid}/status").read_text().splitlines():
            if line.startswith("VmHWM:"):
                out["peak_rss_kb"] = int(line.split()[1])
                break
    except (OSError, ValueError, IndexError):
        pass
    try:
        q = subprocess.run(
            ["nvidia-smi", "--query-compute-apps=pid,used_gpu_memory", "--format=csv,noheader"],
            capture_output=True, text=True, timeout=1,
        )
        for line in q.stdout.splitlines():
            parts = [p.strip() for p in line.split(",")]
            if len(parts) >= 2 and parts[0] == str(pid):
                out["gpu_rss_mb"] = float(parts[1].split()[0])
                break
    except (OSError, subprocess.SubprocessError, ValueError, IndexError):
        pass
    return out


def run_once(binary, cwd, env_extra, record_path, timeout=20.0, start_line=0,
             cooldown=0.0, cpu_pin=None):
    env = os.environ.copy()
    env.update(env_extra)
    env["BAMBOO_BENCH"] = "1"
    env["BAMBOO_BENCH_OUT"] = str(record_path)
    cmd = [str(binary)]
    if cpu_pin is not None and cpu_pin != "":
        cmd = ["taskset", "-c", str(cpu_pin)] + cmd
    proc = subprocess.Popen(
        cmd, cwd=str(cwd), env=env, stdout=subprocess.DEVNULL,
        stderr=subprocess.PIPE, text=True, start_new_session=True,
    )
    snap = None
    deadline = time.monotonic() + timeout
    try:
        while time.monotonic() < deadline:
            ready, _, _ = _select([proc.stderr], [], [], max(0.0, deadline - time.monotonic()))
            if not ready:
                break
            line = proc.stderr.readline()
            if not line:
                break
            if '"event":"startup"' in line:
                try:
                    snap = json.loads(line.strip())
                except json.JSONDecodeError:
                    pass
                break
        sampled = sample_process(proc.pid)
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=2)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()
    # Let the driver, compositor and leftover threads settle before the next
    # launch; otherwise the next app inherits the previous peak.
    if cooldown > 0:
        time.sleep(cooldown)
    # The core writes the snapshot to BAMBOO_BENCH_OUT independently of
    # stderr, which can interleave GLFW/Dawn warnings. Trust the file.
    lines = record_path.read_text().splitlines()
    if len(lines) > start_line:
        try:
            snap = json.loads(lines[-1])
        except json.JSONDecodeError:
            snap = None
    if snap:
        snap.update(sampled)
    return snap


def _select(r, w, x, timeout):
    import select
    return select.select(r, w, x, timeout)


def stats(values):
    if not values:
        return {}
    ordered = sorted(values)
    return {
        "min": round(ordered[0], 2),
        "median": round(statistics.median(ordered), 2),
        "p95": round(ordered[min(len(ordered) - 1, int(0.95 * (len(ordered) - 1)) + 1)], 2),
        "max": round(ordered[-1], 2),
    }


def drop_caches():
    try:
        Path("/proc/sys/vm/drop_caches").write_text("3\n")
        return True
    except OSError:
        return False


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--bin-dir", default="build")
    ap.add_argument("--runs", type=int, default=5)
    ap.add_argument("--warmup", type=int, default=1)
    ap.add_argument("--apps", nargs="*", default=None)
    ap.add_argument("--out", default=None)
    ap.add_argument("--timeout", type=float, default=20.0)
    ap.add_argument("--drop-caches", action="store_true")
    ap.add_argument("--load-target", type=float, default=1.5,
                    help="retry a run if load average is above this (0 disables)")
    ap.add_argument("--cooldown", type=float, default=1.5,
                    help="seconds to wait after each launch before the next")
    ap.add_argument("--retries", type=int, default=2,
                    help="extra attempts for runs measured while loaded")
    ap.add_argument("--max-wait", type=float, default=30.0,
                    help="max seconds to wait for load to settle before a run")
    ap.add_argument("--cpu", default=None, help="pin measurements with taskset -c N")
    args = ap.parse_args()

    bin_dir = Path(args.bin_dir).resolve()
    out_dir = Path(args.out or bin_dir / "bench").resolve()
    out_dir.mkdir(parents=True, exist_ok=True)

    apps = args.apps or sorted(
        p.name for p in bin_dir.glob("bamboo_*_example") if p.is_file() and os.access(p, os.X_OK)
    )
    if not apps:
        print(f"No apps found in {bin_dir}; build first.", file=sys.stderr)
        return 1

    if args.drop_caches and not drop_caches():
        print("warning: could not drop page caches (need root); cold numbers are 'first after build'", file=sys.stderr)

    modes = {"wgsl": {}, "spirv": {"BAMBOO_SPIRV": "1"}}
    results = {"apps": {}, "definitions": {
        "cold": "first launch; --drop-caches for a true cold read",
        "warm": "later launches with OS caches warm",
        "wgsl": "runtime WGSL compilation (default)",
        "spirv": "build-time SPIR-V via BAMBOO_SPIRV=1",
    }}

    for app in apps:
        binary = bin_dir / app
        if not binary.exists():
            continue
        results["apps"][app] = {}
        for mode, extra in modes.items():
            rec_path = out_dir / f"{app}_{mode}.jsonl"
            rec_path.write_text("")
            runs = []
            discarded = 0
            for i in range(args.warmup + args.runs):
                if i == 0 and args.drop_caches:
                    drop_caches()
                for attempt in range(args.retries + 1):
                    start_load = wait_for_load(args.load_target, args.max_wait)
                    start_line = len(rec_path.read_text().splitlines())
                    snap = run_once(binary, bin_dir, extra, rec_path, args.timeout,
                                    start_line, args.cooldown, args.cpu)
                    dirty = (snap is None or
                             (args.load_target > 0 and
                              snap.get("load1", start_load) > args.load_target))
                    if not dirty:
                        break
                    discarded += 1
                    if attempt < args.retries:
                        print(f"  descartado ({app} {mode}: load="
                              f"{snap.get('load1', start_load) if snap else start_load})",
                              file=sys.stderr)
                if snap and i >= args.warmup and not dirty:
                    runs.append(snap)
            results["apps"][app][mode] = {
                "label": "cold" if args.warmup == 0 else "warm",
                "runs": runs,
                "discarded": discarded,
                "load_target": args.load_target,
                "summary": {
                    field: stats([r[field] for r in runs if field in r])
                    for field in FIELDS
                },
            }
            got = len(runs)
            print(f"{app:35s} {mode:5s} {got}/{args.runs} runs "
                  f"({discarded} descartados)")

    (out_dir / "results.json").write_text(json.dumps(results, indent=2))
    (out_dir / "report.md").write_text(render_report(results))
    print(f"\nReport: {out_dir / 'report.md'}")
    return 0


def render_report(results):
    lines = [
        "# BamboUI startup benchmarks", "",
        "Generated by `python3 tools/bench.py`. See `docs/en/guides/benchmarks.md` for the definitions.", "",
        "## What the phases mean", "",
        "- `glfw` - window creation and GLFW accessors.",
        "- `text` / `components` - font stack and component manifest discovery.",
        "- `build` + `layout` - first view build, flex layout and text shaping.",
        "- `gpu (device ∥ surface · pipelines)` - Dawn init on the worker; the UI thread only waits.",
        "- `draw` - first paint, glyph/icon uploads and present.",
        "- `cpu_ms` - processor time consumed by the process up to the first frame.",
        "- `gpu_bytes_uploaded` - pixels pushed into glyph/icon/image atlases on the first frame.",
        "- `load1` - load average when the first frame was reported. Runs above",
        "  `--load-target` are discarded and retried, so they never skew the median.", "",
        "## Results (median)", "",
    ]
    lines.append("| app | mode | total ms | cpu ms | RSS MB | GPU up MB | nodes | draws | load | desc. |")
    lines.append("| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |")
    for app, modes in results["apps"].items():
        for mode, data in modes.items():
            s = data["summary"]
            def med(key, div=1.0):
                v = s.get(key, {}).get("median", 0)
                return round(v / div, 1)
            lines.append(
                f"| {app} | {mode} | {med('total_ms')} | {med('cpu_ms')} | "
                f"{med('peak_rss_kb', 1024)} | {med('gpu_bytes_uploaded', 1048576)} | "
                f"{med('nodes')} | {med('draw_calls')} | {med('load1')} | "
                f"{data.get('discarded', 0)} |"
            )
    lines += ["", "Full percentiles and raw runs are in `results.json`.", ""]
    return "\n".join(lines)


if __name__ == "__main__":
    raise SystemExit(main())
