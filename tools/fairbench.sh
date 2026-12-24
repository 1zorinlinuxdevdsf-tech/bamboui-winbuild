#!/usr/bin/env bash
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

# Fair benchmark run for BamboUI.
#
# What it does:
#   1. runs cold + warm benchmarks for every built app, in WGSL and SPIR-V.
#   2. runs ctest and writes ONE markdown report, then prints it.
#
# This script NEVER closes a process. A previous version tried to and killed
# the X session; that logic has been removed on purpose.
#
# Usage:
#   ./tools/fairbench.sh
#
# Tune: RUNS (default 5), WARMUP (default 1), RUN_CTEST (default 1),
#       OUT (default build/bench/fair).

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

BIN_DIR="${BIN_DIR:-build}"
OUT="${OUT:-$BIN_DIR/bench/fair}"
RUNS="${RUNS:-5}"
WARMUP="${WARMUP:-1}"
RUN_CTEST="${RUN_CTEST:-1}"
LOAD_TARGET="${LOAD_TARGET:-1.5}"
COOLDOWN="${COOLDOWN:-1.5}"
RETRIES="${RETRIES:-2}"
MAX_WAIT="${MAX_WAIT:-30}"
CPU_PIN="${CPU_PIN:-}"
BENCH_ARGS=(--load-target "$LOAD_TARGET" --cooldown "$COOLDOWN"
            --retries "$RETRIES" --max-wait "$MAX_WAIT")
[[ -n "$CPU_PIN" ]] && BENCH_ARGS+=(--cpu "$CPU_PIN")

mkdir -p "$OUT"

log() { printf '[fairbench] %s\n' "$*" >&2; }

# No process-killing code lives here any more.
KILLED_LIST="(desactivado: este script no cierra nada)"
LOAD_AT_START="$(awk '{print $1}' /proc/loadavg)"

log "load al empezar: $LOAD_AT_START (no se cierra nada)"

command -v python3 >/dev/null || { log "python3 no encontrado"; exit 1; }

COLD_DIR="$OUT/cold"
WARM_DIR="$OUT/warm"
mkdir -p "$COLD_DIR" "$WARM_DIR"

log "corriendo cold (1 run, page cache limpio)"
if [[ "$(id -u)" == "0" ]]; then
    python3 tools/bench.py --bin-dir "$BIN_DIR" --runs 1 --warmup 0 \
        "${BENCH_ARGS[@]}" --drop-caches --out "$COLD_DIR" 2>&1 | tee "$COLD_DIR/stdout.log"
else
    log "sin root: cold = primer lanzamiento con caché de página del sistema"
    python3 tools/bench.py --bin-dir "$BIN_DIR" --runs 1 --warmup 0 \
        "${BENCH_ARGS[@]}" --out "$COLD_DIR" 2>&1 | tee "$COLD_DIR/stdout.log"
fi

log "corriendo warm ($RUNS runs, $WARMUP descartado)"
python3 tools/bench.py --bin-dir "$BIN_DIR" --runs "$RUNS" --warmup "$WARMUP" \
    "${BENCH_ARGS[@]}" --out "$WARM_DIR" 2>&1 | tee "$WARM_DIR/stdout.log"

if [[ "$RUN_CTEST" == "1" ]]; then
    log "corriendo ctest"
    (cd "$BIN_DIR" && ctest --output-on-failure) > "$OUT/ctest.log" 2>&1 || true
fi

REPORT="$OUT/fair_report.md"
{
    echo "# Informe fair benchmark · BamboUI"
    echo
    echo "Generado: $(date '+%Y-%m-%d %H:%M:%S %Z')"
    echo "Host: $(hostname) · $(uname -srm)"
    echo "CPU: $(grep -m1 'model name' /proc/cpuinfo | cut -d: -f2- | xargs)"
    echo "Load al empezar: $LOAD_AT_START"
    echo "Procesos cerrados: $KILLED_LIST"
    echo
    echo '```bash'
    echo "RUNS=$RUNS WARMUP=$WARMUP LOAD_TARGET=$LOAD_TARGET COOLDOWN=$COOLDOWN RETRIES=$RETRIES CPU_PIN=${CPU_PIN:-none} ./tools/fairbench.sh"
    echo '```'
    echo
    echo "## Cold start"
    echo
    sed -n '/^## Results/,$p' "$COLD_DIR/report.md" || true
    echo
    echo "## Warm start"
    echo
    sed -n '/^## Results/,$p' "$WARM_DIR/report.md" || true
    echo
    if [[ "$RUN_CTEST" == "1" ]]; then
        echo
        echo "## CTest"
        echo
        echo "Salida completa: \`$OUT/ctest.log\`"
        echo
        echo '```'
        tail -25 "$OUT/ctest.log" 2>/dev/null || true
        echo '```'
    fi
    echo
    echo "Los percentiles completos y las corridas crudas están en:"
    echo "- \`$COLD_DIR/results.json\`"
    echo "- \`$WARM_DIR/results.json\`"
} > "$REPORT"

echo >&2
echo "=================== INFORME ===================" >&2
cat "$REPORT" >&2
log "informe escrito en $REPORT"
