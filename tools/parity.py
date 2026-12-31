#!/usr/bin/env python3
"""Milestone 1 parity harness: Java oracle vs Blood probe.

Usage:
  python tools/parity.py --mode all
  python tools/parity.py --mode jmath
  python tools/parity.py --mode rng

Exits non-zero on any mismatch.
"""
from __future__ import annotations

import argparse
import os
import subprocess
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent


def find_tool(name: str, env_var: str, local_candidates: list[Path]) -> str:
    v = os.environ.get(env_var)
    if v:
        return v
    for c in local_candidates:
        if c.exists():
            return str(c)
    return name


def run(cmd: list[str], *, cwd: Path, capture: bool = True, stdin_text: str | None = None) -> subprocess.CompletedProcess:
    return subprocess.run(
        cmd,
        cwd=str(cwd),
        text=True,
        input=stdin_text,
        capture_output=capture,
        encoding="utf-8",
        errors="replace",
    )


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--mode", default="all", choices=["all", "jmath", "rng"])
    ap.add_argument("--limit", type=int, default=0, help="compare only first N lines (0=all)")
    ap.add_argument("--verbose", action="store_true")
    args = ap.parse_args()

    java = find_tool("java", "JAVA_BIN", [
        ROOT / ".local/tooling/jdk21/bin/java.exe",
        ROOT / ".local/tooling/jdk21/bin/java",
    ])
    javac = find_tool("javac", "JAVAC_BIN", [
        ROOT / ".local/tooling/jdk21/bin/javac.exe",
        ROOT / ".local/tooling/jdk21/bin/javac",
    ])
    blood = find_tool("blood", "BLOOD_BIN", [
        Path.home() / "AppData/Local/Programs/Blood/bin/blood.exe",
        Path("/home/codespace/.blood/blood-0.0.28/bin/blood"),
        Path("/usr/local/bin/blood"),
    ])

    build_dir = ROOT / ".local/build/oracles"
    build_dir.mkdir(parents=True, exist_ok=True)
    cases_dir = ROOT / ".local/build/parity"
    cases_dir.mkdir(parents=True, exist_ok=True)

    oracle_java = ROOT / "oracles/MathRngOracle.java"
    if not oracle_java.exists():
        print(f"FAIL: missing {oracle_java}", file=sys.stderr)
        return 2

    print(f"[parity] javac={javac}")
    print(f"[parity] java={java}")
    print(f"[parity] blood={blood}")

    # Compile oracle
    cp = run([javac, "-d", str(build_dir), str(oracle_java)], cwd=ROOT)
    if cp.returncode != 0:
        print(cp.stdout)
        print(cp.stderr, file=sys.stderr)
        print("FAIL: oracle compile failed", file=sys.stderr)
        return 2
    print("[parity] oracle compiled")

    # Generate expected cases
    expected_path = cases_dir / f"{args.mode}_expected.tsv"
    actual_path = cases_dir / f"{args.mode}_actual.tsv"

    cp = run([java, "-cp", str(build_dir), "MathRngOracle", args.mode], cwd=ROOT)
    if cp.returncode != 0:
        print(cp.stdout)
        print(cp.stderr, file=sys.stderr)
        print("FAIL: oracle run failed", file=sys.stderr)
        return 2
    expected_path.write_text(cp.stdout, encoding="utf-8", newline="\n")
    expected_lines = [l for l in cp.stdout.splitlines() if l.strip()]
    print(f"[parity] oracle cases: {len(expected_lines)} -> {expected_path}")

    # Build/run blood probe
    # First check compile
    cp = run([blood, "check"], cwd=ROOT)
    if cp.returncode != 0:
        print(cp.stdout)
        print(cp.stderr, file=sys.stderr)
        print("FAIL: blood check failed", file=sys.stderr)
        return 2
    print("[parity] blood check ok")

    # Run probe
    cp = run([blood, "run", "minecraft_blood_probe.main", "--", str(expected_path)], cwd=ROOT)
    if cp.returncode != 0:
        print(cp.stdout[-2000:] if len(cp.stdout) > 2000 else cp.stdout)
        print(cp.stderr[-2000:] if len(cp.stderr) > 2000 else cp.stderr, file=sys.stderr)
        print("FAIL: blood probe failed", file=sys.stderr)
        return 2
    actual_path.write_text(cp.stdout, encoding="utf-8", newline="\n")
    actual_lines = [l for l in cp.stdout.splitlines() if l.strip()]
    print(f"[parity] probe cases: {len(actual_lines)} -> {actual_path}")

    # Compare
    n = max(len(expected_lines), len(actual_lines))
    if args.limit > 0:
        n = min(n, args.limit)

    mismatches = 0
    compared = 0
    for i in range(n):
        if i >= len(expected_lines):
            mismatches += 1
            print(f"MISMATCH line {i+1}: missing expected")
            continue
        if i >= len(actual_lines):
            mismatches += 1
            print(f"MISMATCH line {i+1}: missing actual")
            if mismatches <= 20:
                print(f"  expected: {expected_lines[i]}")
            continue
        e = expected_lines[i]
        a = actual_lines[i]
        if e == a:
            compared += 1
            continue
        # Allow numeric-near for float hex? No - protocol says 1 ULP max; compare as bits.
        # But parse and compare float outputs with 1 ULP tolerance for sqrt/gaussian if needed.
        eparts = e.split("\t")
        aparts = a.split("\t")
        if len(eparts) != len(aparts):
            mismatches += 1
            if mismatches <= 30:
                print(f"MISMATCH line {i+1}: column count {len(eparts)} vs {len(aparts)}")
                print(f"  expected: {e}")
                print(f"  actual:   {a}")
            continue
        ok = True
        for j in range(len(eparts)):
            if eparts[j] == aparts[j]:
                continue
            # 1-ULP tolerance for floating-point outputs (not inputs)
            if j == len(eparts) - 1 and eparts[0] in ("sqrt_f32","fast_inv_sqrt","lerp_f32","lerp_f64","clamped_lerp_f32","clamped_lerp_f64","sin","cos"):
                # compare as float bits distance
                try:
                    if eparts[0] in ("sqrt_f32","lerp_f32","clamped_lerp_f32","sin","cos","legacy_nextFloat","xoro_nextFloat"):
                        ev = int(eparts[j], 16)
                        av = int(aparts[j], 16)
                        # treat as signed int32 for ulp distance on floats
                        def f32_order(x):
                            return x ^ 0x80000000 if x & 0x80000000 else x
                        ulp = abs(f32_order(ev) - f32_order(av))
                        if ulp <= 1:
                            continue
                    else:
                        ev = int(eparts[j], 16)
                        av = int(aparts[j], 16)
                        def f64_order(x):
                            return x ^ 0x8000000000000000 if x & 0x8000000000000000 else x
                        ulp = abs(f64_order(ev) - f64_order(av))
                        if ulp <= 1:
                            continue
                except Exception:
                    pass
            ok = False
            break
        if ok:
            compared += 1
        else:
            mismatches += 1
            if mismatches <= 30:
                print(f"MISMATCH line {i+1}:")
                print(f"  expected: {e}")
                print(f"  actual:   {a}")

    print(f"[parity] compared={compared} mismatches={mismatches} total={n}")
    if mismatches > 0:
        print("FAIL: parity mismatch", file=sys.stderr)
        return 1
    print("PASS: parity OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
