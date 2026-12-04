#!/usr/bin/env python3
"""Record native Google Benchmark timings and optional macOS stack profiles."""

from __future__ import annotations

import argparse
import csv
import datetime as dt
import json
import platform
import subprocess
import time
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SUITES = (
    "benchmark-puq", "benchmark-puq-scalar", "benchmark-puq-array",
    "benchmark-mat", "benchmark-dip", "benchmark-dip-schema-map", "benchmark-dip-workloads",
)
PROFILES = (
    ("puq-cold-units", "benchmark-puq", "BM_SNT_PUQ_UnitSolver_ColdArithmeticsWithReset"),
    ("puq-scalar-uncertainty", "benchmark-puq-scalar", "BM_Result_ScalarAddWithUncertainty"),
    ("puq-array-uncertainty", "benchmark-puq-array", "BM_Quantity_ConvertWithUncertainty/100000"),
    ("puq-array-logarithmic", "benchmark-puq-array", "BM_Quantity_Convert/dBm_to_mW/100000"),
    ("mat-water", "benchmark-mat", "BM_SubstanceConstruct/water"),
    ("mat-mixture", "benchmark-mat", "BM_MaterialConstruct/expression"),
    ("dip-parse", "benchmark-dip", "BM_DipParseEndToEnd/parameters:1000"),
    ("dip-schema", "benchmark-dip-schema-map", "BM_DipTypedSchemaMapCondition/parameters:1000"),
    ("dip-records", "benchmark-dip-workloads", "BM_DipRecords/map_tsv/300"),
)


def executable_for(build: Path, suite: str) -> Path:
    filename = suite + (".exe" if platform.system() == "Windows" else "")
    candidates = [build / "bin" / filename]
    candidates.extend(build / "bin" / config / filename for config in ("Release", "RelWithDebInfo"))
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    raise FileNotFoundError(f"Build {suite} in an optimized configuration first: {build}")


def record_metadata(build: Path, output: Path, args: argparse.Namespace) -> None:
    cache = build / "CMakeCache.txt"
    if cache.exists():
        (output / "CMakeCache.txt").write_bytes(cache.read_bytes())
    metadata = {
        "date_utc": dt.datetime.now(dt.timezone.utc).isoformat(),
        "platform": platform.platform(), "machine": platform.machine(),
        "build": str(build), "arguments": vars(args),
        "commit": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
        "working_tree": subprocess.check_output(["git", "status", "--short"], cwd=ROOT, text=True),
    }
    (output / "metadata.json").write_text(json.dumps(metadata, indent=2, default=str) + "\n", encoding="utf-8")


def run_timings(build: Path, output: Path, args: argparse.Namespace) -> None:
    rows = []
    for suite in SUITES:
        executable = executable_for(build, suite)
        result = output / (suite + ".json")
        command = [str(executable), f"--benchmark_min_time={args.min_time}",
                   f"--benchmark_repetitions={args.repetitions}",
                   "--benchmark_min_warmup_time=0.05", "--benchmark_enable_random_interleaving=true",
                   "--benchmark_report_aggregates_only=true", "--benchmark_color=false",
                   f"--benchmark_out={result}", "--benchmark_out_format=json"]
        print("Running", suite, flush=True)
        with (output / (suite + ".log")).open("w", encoding="utf-8") as log:
            subprocess.run(command, cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
        data = json.loads(result.read_text(encoding="utf-8"))
        for case in data["benchmarks"]:
            if case.get("error_occurred"):
                raise RuntimeError(f"{case['name']}: {case.get('error_message')}")
            if case.get("aggregate_name") == "median":
                rows.append({"suite": suite, "case": case["run_name"],
                             "cpu_time": case["cpu_time"], "real_time": case["real_time"],
                             "unit": case["time_unit"]})
    with (output / "medians.csv").open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=("suite", "case", "cpu_time", "real_time", "unit"))
        writer.writeheader()
        writer.writerows(rows)
    print(f"Recorded {len(rows)} benchmark medians in {output}", flush=True)


def run_profiles(build: Path, output: Path) -> None:
    if platform.system() != "Darwin":
        raise RuntimeError("--sample uses macOS /usr/bin/sample; use your platform's profiler elsewhere")
    for name, suite, case in PROFILES:
        print("Sampling", name, flush=True)
        command = [str(executable_for(build, suite)), f"--benchmark_filter=^{case}$",
                   "--benchmark_min_time=30s", "--benchmark_color=false"]
        with (output / (name + ".profile.log")).open("w", encoding="utf-8") as log:
            process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT, cwd=ROOT)
            try:
                time.sleep(1)
                if process.poll() is not None:
                    raise RuntimeError(f"Profiling workload exited early: {case}; see {log.name}")
                subprocess.run(["/usr/bin/sample", str(process.pid), "5", "1", "-mayDie", "-file",
                                str(output / (name + ".sample.txt"))], stdout=log, stderr=subprocess.STDOUT,
                               check=True, timeout=30)
            finally:
                if process.poll() is None:
                    process.terminate()
                process.wait(timeout=10)
    print("Profiles are separate runs; their timings are excluded from medians.csv", flush=True)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--min-time", default="0.1s")
    parser.add_argument("--repetitions", type=int, default=5)
    parser.add_argument("--sample", action="store_true", help="Collect separate macOS stack profiles")
    parser.add_argument("--sample-only", action="store_true", help="Collect profiles without rerunning timings")
    args = parser.parse_args()
    build, output = args.build.resolve(), args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    if not args.sample_only:
        record_metadata(build, output, args)
        run_timings(build, output, args)
    if args.sample or args.sample_only:
        run_profiles(build, output)


if __name__ == "__main__":
    main()
