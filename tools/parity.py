#!/usr/bin/env python3
"""Differential parity harness for Minecraft Blood.

Compares Blood probe outputs against Java oracles for identical JSON inputs.
A case is VERIFIED only when outputs match within JVM float precision.

Phase 2 will add real probes/oracles. For now this validates the ledger and
exits successfully when there are no runnable parity cases.
"""

from __future__ import annotations

import csv
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LEDGER = ROOT / "tools" / "port_ledger.tsv"
LOCAL = ROOT / ".local"


def load_ledger() -> list[dict[str, str]]:
    if not LEDGER.exists():
        print(f"parity: ledger not found: {LEDGER}")
        return []
    with LEDGER.open("r", encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f, delimiter="\t"))


def main() -> int:
    rows = load_ledger()
    by_status: dict[str, int] = {}
    for row in rows:
        status = (row.get("status") or "UNKNOWN").strip()
        by_status[status] = by_status.get(status, 0) + 1

    print("Minecraft Blood parity harness")
    print(f"ledger: {LEDGER}")
    for status in sorted(by_status):
        print(f"  {status}: {by_status[status]}")

    runnable = [r for r in rows if (r.get("status") or "").strip() in {"IN_PROGRESS", "VERIFIED"}]
    if not runnable:
        print("no runnable parity cases yet (TODO only).")
        print("next: add Java oracle + Blood probe + JSON cases, then mark IN_PROGRESS/VERIFIED.")
        return 0

    # Future: run each case by invoking Java oracle and Blood probe with identical JSON.
    # For now, fail closed if rows claim verification but no harness cases exist.
    print("runnable parity cases listed but case runner not implemented yet:")
    for row in runnable:
        print(f"- {row.get('status')}\t{row.get('java_class')}.{row.get('java_method')}")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
