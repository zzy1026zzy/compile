#!/usr/bin/env python3
"""Small differential tester for the L1 lexer.

The oracle implements only the lexical rules required by L1:
identifiers/keywords, integers, chars, strings, comments, operators, and
the single-character '&' / '|' lexical errors.
"""

from __future__ import annotations

import argparse
import random
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


KEYWORDS = {
    "const": "CONSTTK",
    "int": "INTTK",
    "char": "CHARTK",
    "static": "STATICTK",
    "break": "BREAKTK",
    "continue": "CONTINUETK",
    "if": "IFTK",
    "main": "MAINTK",
    "else": "ELSETK",
    "while": "WHILETK",
    "switch": "SWITCHTK",
    "case": "CASETK",
    "default": "DEFAULTTK",
    "return": "RETURNTK",
    "void": "VOIDTK",
    "printf": "PRINTFTK",
}

TWO_CHAR = {
    "&&": "AND",
    "||": "OR",
    "<=": "LEQ",
    ">=": "GEQ",
    "==": "EQL",
    "!=": "NEQ",
}

ONE_CHAR = {
    "!": "NOT",
    "+": "PLUS",
    "-": "MINU",
    "*": "MULT",
    "/": "DIV",
    "%": "MOD",
    "<": "LSS",
    ">": "GRE",
    ";": "SEMICN",
    ",": "COMMA",
    ":": "COLON",
    "(": "LPARENT",
    ")": "RPARENT",
    "[": "LBRACK",
    "]": "RBRACK",
    "{": "LBRACE",
    "}": "RBRACE",
    "=": "ASSIGN",
}


def is_ident_start(ch: str) -> bool:
    return ch == "_" or ch.isascii() and ch.isalpha()


def is_ident_part(ch: str) -> bool:
    return is_ident_start(ch) or ch.isascii() and ch.isdigit()


def oracle(source: str) -> tuple[str, str | None]:
    """Return (expected_output, output_kind), where kind is lexer/error."""
    i = 0
    line = 1
    tokens: list[str] = []
    errors: list[str] = []

    def add(kind: str, text: str) -> None:
        tokens.append(f"{kind} {text}")

    while i < len(source):
        ch = source[i]

        if ch.isspace():
            if ch == "\n":
                line += 1
            i += 1
            continue

        if source.startswith("//", i):
            i += 2
            while i < len(source) and source[i] != "\n":
                i += 1
            continue

        if source.startswith("/*", i):
            i += 2
            while i < len(source) and not source.startswith("*/", i):
                if source[i] == "\n":
                    line += 1
                i += 1
            if i < len(source):
                i += 2
            continue

        if is_ident_start(ch):
            start = i
            i += 1
            while i < len(source) and is_ident_part(source[i]):
                i += 1
            text = source[start:i]
            add(KEYWORDS.get(text, "IDENFR"), text)
            continue

        if ch.isascii() and ch.isdigit():
            start = i
            i += 1
            while i < len(source) and source[i].isascii() and source[i].isdigit():
                i += 1
            add("INTCON", source[start:i])
            continue

        if ch == "'":
            start = i
            i += 1
            if i < len(source) and source[i] == "\\":
                i += 2
            elif i < len(source):
                i += 1
            if i < len(source) and source[i] == "'":
                i += 1
            add("CHARCON", source[start:i])
            continue

        if ch == '"':
            start = i
            i += 1
            while i < len(source) and source[i] != '"':
                if source[i] == "\\" and i + 1 < len(source):
                    i += 2
                else:
                    i += 1
            if i < len(source):
                i += 1
            add("STRCON", source[start:i])
            continue

        pair = source[i:i + 2]
        if pair in TWO_CHAR:
            add(TWO_CHAR[pair], pair)
            i += 2
            continue

        if ch in "&|":
            errors.append(f"{line} a")
            add("AND" if ch == "&" else "OR", ch)
            i += 1
            continue

        if ch in ONE_CHAR:
            add(ONE_CHAR[ch], ch)
            i += 1
            continue

        # The official L1 error set only requires standalone & and |.
        # Treat an unexpected character as a lexical error in the oracle so
        # that the tester does not silently hang on a malformed test case.
        errors.append(f"{line} a")
        i += 1

    if errors:
        return "\n".join(errors) + "\n", "error"
    return "\n".join(tokens) + ("\n" if tokens else ""), "lexer"


FIXED_CASES = [
    "int main() { int a = 123; return 0; }\n",
    "const int charlie = 0; char _x2 = '\\n';\nprintf(\"%d%c\\n\", charlie, _x2);\n",
    "a&&b || c<=d >= e == f != g; !x + - * / % < > = ; , : ( ) [ ] { }\n",
    "int a; // ignored\n/* multi\n   line */ int b;\n",
    "if (1 & 2) { | }\n",
    "intValue int _main2 main while switch case default continue return void printf\n",
]


def generated_cases(rounds: int, seed: int) -> list[str]:
    rng = random.Random(seed)
    words = ["a", "abc", "intValue", "_x", "v2"]
    nums = ["0", "1", "10", "300", "99999"]
    ops = list(TWO_CHAR) + list(ONE_CHAR)
    cases: list[str] = []
    for _ in range(rounds):
        parts: list[str] = []
        for _ in range(rng.randint(5, 25)):
            choice = rng.randrange(7)
            if choice == 0:
                parts.append(rng.choice(words))
            elif choice == 1:
                parts.append(rng.choice(nums))
            elif choice == 2:
                parts.append(rng.choice(ops))
            elif choice == 3:
                parts.append(rng.choice(["'A'", "'0'", "'\\n'", "'\\t'"]))
            elif choice == 4:
                parts.append(rng.choice(['"x"', '"%d %c\\n"', '"hello world"']))
            elif choice == 5:
                parts.append("// comment")
            else:
                parts.append("/* block comment */")
            parts.append(rng.choice([" ", "  ", "\n", "\t"]))
        cases.append("".join(parts) + "\n")
    return cases


def first_difference(expected: str, actual: str) -> str:
    exp = expected.splitlines()
    act = actual.splitlines()
    for index, (left, right) in enumerate(zip(exp, act), start=1):
        if left != right:
            return f"line {index}: expected {left!r}, got {right!r}"
    if len(exp) != len(act):
        return f"line {min(len(exp), len(act)) + 1}: output length differs"
    return "different bytes (possibly line endings)"


def run_one(compiler: Path, source: str, work_root: Path, case_no: int, keep: bool) -> tuple[bool, str]:
    expected, kind = oracle(source)
    case_dir = work_root / f"case_{case_no:04d}"
    case_dir.mkdir(parents=True, exist_ok=True)
    (case_dir / "testfile.txt").write_text(source, encoding="utf-8", newline="")

    result = subprocess.run(
        [str(compiler)],
        cwd=case_dir,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        timeout=3,
    )

    actual_path = case_dir / ("lexer.txt" if kind == "lexer" else "error.txt")
    actual = actual_path.read_text(encoding="utf-8") if actual_path.exists() else ""
    ok = result.returncode == 0 and actual == expected
    if ok and not keep:
        shutil.rmtree(case_dir)
        return True, ""

    if ok:
        return True, str(case_dir)

    detail = first_difference(expected, actual)
    message = f"case {case_no} failed: {detail}"
    if result.returncode != 0:
        message += f"; return code={result.returncode}"
    if result.stderr:
        message += f"; stderr={result.stderr.strip()!r}"
    report = (
        f"{message}\n"
        f"expected file: {kind}.txt\n"
        f"--- expected ---\n{expected}"
        f"--- actual ({actual_path.name}) ---\n{actual}"
        f"--- compiler stdout ---\n{result.stdout}"
        f"--- compiler stderr ---\n{result.stderr}"
    )
    (case_dir / "failure.txt").write_text(report, encoding="utf-8")
    return False, f"{message}; details in {case_dir / 'failure.txt'}"


def main() -> int:
    parser = argparse.ArgumentParser(description="Differential test the L1 lexer")
    parser.add_argument("--compiler", type=Path, help="path to Compiler.exe")
    parser.add_argument("--rounds", type=int, default=100, help="random cases")
    parser.add_argument("--seed", type=int, default=20261001)
    parser.add_argument("--keep", action="store_true", help="keep passing case directories")
    args = parser.parse_args()

    root = Path(__file__).resolve().parent
    compiler = (args.compiler or (root.parent.parent / "code" / "build" / "Compiler.exe")).resolve()
    if not compiler.exists():
        print(f"Compiler not found: {compiler}", file=sys.stderr)
        return 2

    work_root = root / ".work"
    if work_root.exists():
        shutil.rmtree(work_root)
    work_root.mkdir()

    cases = FIXED_CASES + generated_cases(args.rounds, args.seed)
    failed = 0
    reports: list[str] = []
    for case_no, source in enumerate(cases, start=1):
        try:
            ok, message = run_one(compiler, source, work_root, case_no, args.keep)
        except subprocess.TimeoutExpired:
            ok = False
            message = f"case {case_no} timed out; files in {work_root / f'case_{case_no:04d}'}"
        if ok:
            print(f"[PASS] {case_no}/{len(cases)}")
        else:
            failed += 1
            print(f"[FAIL] {message}")
            reports.append(message)

    summary = f"Summary: {len(cases) - failed} passed, {failed} failed\n"
    (work_root / "summary.txt").write_text(
        summary + ("\n".join(reports) + "\n" if reports else ""),
        encoding="utf-8",
    )
    print(f"\n{summary.strip()}")
    print(f"Work directory: {work_root}")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
