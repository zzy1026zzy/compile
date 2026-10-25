"""统一入口：已有L1/L2对拍 + 文件样例 + L3随机测试 + 可选公共库。"""
from __future__ import annotations

import argparse
from datetime import datetime
import difflib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parent
STAGES = {"L1": ("L1_lexer", "LexerTest", "lexer"),
          "L2": ("L2_parser", "ParserTest", "parser"),
          "L3": ("L3_semantic", "Compiler", "symbol")}


def run_case(compiler, source, expected, kind, work, timeout, keep):
    work.mkdir(parents=True, exist_ok=True)
    (work / "testfile.txt").write_text(source, encoding="utf-8")
    (work / f"expected.{kind}.txt").write_text(expected, encoding="utf-8")
    problems = []
    try:
        result = subprocess.run([str(compiler)], cwd=work, capture_output=True,
                                timeout=timeout)
        (work / "stdout.txt").write_bytes(result.stdout)
        (work / "stderr.txt").write_bytes(result.stderr)
        if result.returncode:
            problems.append(f"exit code: {result.returncode}")
    except subprocess.TimeoutExpired as error:
        problems.append(f"timeout: {timeout}s")
        (work / "stdout.txt").write_bytes(error.stdout or b"")
        (work / "stderr.txt").write_bytes(error.stderr or b"")
    output = work / f"{kind}.txt"
    actual = output.read_text(encoding="utf-8", errors="replace") if output.exists() else ""
    if not output.exists():
        problems.append(f"missing {kind}.txt")
    if kind != "error" and (work / "error.txt").exists():
        problems.append("unexpected error.txt: " + (work / "error.txt").read_text())
    if kind == "error" and (work / "symbol.txt").exists():
        problems.append("unexpected symbol.txt")
    if actual != expected:
        problems.append("".join(difflib.unified_diff(
            expected.splitlines(True), actual.splitlines(True),
            fromfile="expected", tofile=f"{kind}.txt")))
    if problems:
        (work / "failure.txt").write_text("\n".join(problems), encoding="utf-8")
        return False
    if not keep:
        shutil.rmtree(work)
    return True


def fixtures(folder, output_kind):
    for source in sorted((folder / "cases").rglob("*.c")):
        answers = [source.with_suffix(f".{kind}.txt") for kind in (output_kind, "error")]
        present = [answer for answer in answers if answer.exists()]
        if len(present) != 1:
            raise ValueError(f"{source}: provide exactly one expected .{output_kind}.txt or .error.txt")
        answer = present[0]
        yield source.stem, source.read_text(encoding="utf-8-sig"), \
            answer.read_text(encoding="utf-8-sig"), answer.name.split(".")[-2]


def public_cases(path):
    # 直接读取ZIP，避免路径和解压目录影响测试
    with zipfile.ZipFile(path) as archive:
        names = set(archive.namelist())
        found = 0
        for name in sorted(names):
            if name.endswith("/testfile.txt") or name == "testfile.txt":
                parent = name.rsplit("/", 1)[0] + "/" if "/" in name else ""
                answer = parent + "error.txt"
                if answer not in names:
                    raise ValueError(f"ZIP missing expected file: {answer}")
                def read(member):
                    data = archive.read(member)
                    try:
                        return data.decode("utf-8-sig").replace("\r\n", "\n")
                    except UnicodeDecodeError:
                        return data.decode("gb18030").replace("\r\n", "\n")
                found += 1
                yield f"public_{found}", read(name), read(answer), "error"
        if not found:
            raise ValueError("ZIP contains no testfile.txt/error.txt pairs")


def main():
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.stderr.reconfigure(encoding="utf-8", errors="replace")
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--stage", choices=["All", *STAGES], default="All")
    cli.add_argument("--rounds", type=int, default=100)
    cli.add_argument("--seed", type=int, default=20261024)
    cli.add_argument("--compiler", type=Path, help="single-stage executable")
    cli.add_argument("--public-zip", type=Path)
    cli.add_argument("--timeout", type=float, default=3)
    cli.add_argument("--keep", action="store_true")
    args = cli.parse_args()
    if args.rounds < 0 or args.timeout <= 0:
        cli.error("rounds >= 0 and timeout > 0 required")
    if args.compiler and args.stage == "All":
        cli.error("--compiler requires a single --stage L1/L2/L3")
    failed = 0
    for stage in STAGES if args.stage == "All" else [args.stage]:
        directory, target, kind = STAGES[stage]
        folder = ROOT / directory
        compiler = (args.compiler or ROOT / "build" / "bin" / f"{target}.exe").resolve()
        if not compiler.is_file():
            print(f"Missing {compiler}; run .\\test\\run_tests.ps1 -Build", flush=True)
            return 2
        work = folder / ".work"
        work.mkdir(parents=True, exist_ok=True)
        legacy_ok = True
        if stage in ("L1", "L2"):
            command = [sys.executable, str(folder / "differential_test.py"),
                       "--compiler", str(compiler), "--rounds", str(args.rounds),
                       "--seed", str(args.seed)]
            if stage == "L2":
                command += ["--mutations", str(args.rounds), "--timeout", str(args.timeout)]
            if args.keep:
                command += ["--keep"]
            print(f"[{stage}] running existing differential tests...", flush=True)
            # L1/L2会重建.work，因此先执行，再保存自己的批次结果
            result = subprocess.run(command, capture_output=True,
                                    env={**os.environ, "PYTHONIOENCODING": "utf-8"})
            work.mkdir(parents=True, exist_ok=True)
            (work / "runner.log").write_bytes(result.stdout + result.stderr)
            legacy_ok = result.returncode == 0
            print(result.stdout.decode(errors="replace").split("Summary:")[-1].strip(), flush=True)
            if not legacy_ok:
                print(f"[FAIL] See {work / 'runner.log'}", flush=True)
                failed += 1
        cases = list(fixtures(folder, kind))
        if stage == "L3":
            from L3_semantic.random_cases import generate
            cases += list(generate(args.rounds, args.seed))
            public_zip = args.public_zip or ROOT.parent / "tmp" / "2026语义分析作业公共测试程序库-错误程序库.zip"
            if public_zip.is_file():
                cases += list(public_cases(public_zip))
            elif args.public_zip:
                cli.error(f"Public ZIP not found: {public_zip}")
            else:
                print("[SKIP] L3 public ZIP absent; use -PublicZip <path>.", flush=True)
        batch = work / ("extra_" + datetime.now().strftime("%Y%m%d_%H%M%S_%f"))
        failures = []
        for index, (name, source, expected, output_kind) in enumerate(cases, 1):
            case_work = batch / f"{index:04d}_{name}"
            if not run_case(compiler, source, expected, output_kind, case_work,
                            args.timeout, args.keep):
                failures.append(str(case_work))
                print(f"[FAIL] {stage} {name}: {case_work}", flush=True)
        summary = dict(stage=stage, seed=args.seed, rounds=args.rounds,
                       cases=len(cases), passed=len(cases) - len(failures),
                       failed=len(failures), failures=failures, differential_passed=legacy_ok)
        (work / "extra_summary.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
        print(f"[{stage}] file/random/public cases: {summary['passed']} passed, {len(failures)} failed", flush=True)
        failed += len(failures)
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
