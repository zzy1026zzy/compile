#!/usr/bin/env python3
"""Run the 2026 public L2 parser corpus against Compiler.exe."""

from __future__ import annotations

import argparse
import subprocess
import sys
import tempfile
from pathlib import Path


def first_difference(expected: str, actual: str) -> str:
    left, right = expected.splitlines(), actual.splitlines()
    for line, (want, got) in enumerate(zip(left, right), start=1):
        if want != got:
            return f"line {line}: expected {want!r}, got {got!r}"
    if len(left) != len(right):
        return f"line {min(len(left), len(right)) + 1}: line count differs"
    return "contents differ"


def main() -> int:
    root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser(description="Run the 2026 public L2 parser corpus")
    parser.add_argument("--compiler", type=Path, help="path to Compiler.exe")
    parser.add_argument("--library", type=Path, help="public test library directory")
    parser.add_argument("--timeout", type=float, default=15.0)
    args = parser.parse_args()

    compiler = (args.compiler or root / "test" / "build" / "bin" / "ParserTest.exe").resolve()
    library = (args.library or Path(__file__).resolve().parent /
               "2026语法分析作业公共测试程序库").resolve()
    if not compiler.exists():
        print(f"Compiler not found: {compiler}", file=sys.stderr)
        return 2
    if not library.is_dir():
        print(f"Test library not found: {library}", file=sys.stderr)
        return 2

    cases = sorted(path for path in library.rglob("testcase*") if path.is_dir())
    if not cases:
        print(f"No testcase directories found under {library}", file=sys.stderr)
        return 2

    passed = failed = 0
    for case in cases:
        source = case / "testfile.txt"
        expected_path = case / ("error.txt" if (case / "error.txt").exists() else "parser.txt")
        if not source.exists() or not expected_path.exists():
            failed += 1
            print(f"[FAIL] {case.relative_to(library)}: missing input or expected output")
            continue

        with tempfile.TemporaryDirectory(prefix="l2_public_") as temp:
            work = Path(temp)
            (work / "testfile.txt").write_bytes(source.read_bytes())
            try:
                result = subprocess.run(
                    [str(compiler)], cwd=work, capture_output=True, text=True,
                    timeout=args.timeout,
                )
            except subprocess.TimeoutExpired:
                failed += 1
                print(f"[FAIL] {case.relative_to(library)}: timed out")
                continue

            if result.returncode != 0:
                failed += 1
                detail = result.stderr.strip().splitlines()
                reason = detail[-1] if detail else f"exit {result.returncode}"
                print(f"[FAIL] {case.relative_to(library)}: {reason}")
                continue

            actual_path = work / expected_path.name
            actual = actual_path.read_text(encoding="utf-8") if actual_path.exists() else ""
            expected = expected_path.read_text(encoding="utf-8")
            if actual != expected:
                failed += 1
                print(f"[FAIL] {case.relative_to(library)}: {first_difference(expected, actual)}")
            else:
                passed += 1

    print(f"Summary: {passed} passed, {failed} failed ({len(cases)} total)")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
