#!/usr/bin/env python3
"""Regression tester for the L2 recursive-descent parser.

Valid cases are checked for exact token order (using the L1 lexer oracle),
expected grammar markers, clean completion, and basic AST output ordering.
Malformed cases exercise the required missing ;, ), and ] diagnostics.
"""

from __future__ import annotations

import argparse
import importlib.util
import random
import re
import shutil
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path


@dataclass
class Case:
    name: str
    source: str
    required_markers: tuple[str, ...] = ()
    expected_error: str | None = None
    expected_output: str | None = None
    marker_counts: dict[str, int] | None = None
    any_error: bool = False


CASES = [
    Case("minimal_return", "int main() { return 0; }\n",
         ("<Number>", "<PrimaryExp>", "<UnaryExp>", "<MulExp>",
          "<AddExp>", "<Exp>", "<Stmt>", "<Block>", "<MainFuncDef>", "<CompUnit>")),
    Case("repeated_expression_reductions", "int main() { return 1 + 2 * 3; }\n",
         marker_counts={"<Number>": 3, "<PrimaryExp>": 3, "<UnaryExp>": 3,
                        "<MulExp>": 3, "<AddExp>": 2, "<Exp>": 1}),
    Case("declarations_and_array", """const int n = 3;
int data[3] = {1, 2, 3};
int main() { return data[1]; }
""", ("<ConstDecl>", "<ConstDef>", "<ConstInitVal>", "<VarDecl>",
       "<VarDef>", "<InitVal>", "<LVal>", "<ConstExp>")),
    Case("function_and_calls", """int add(int a, char b[]) { return a + b[0]; }
int main() { int x = add(1, 2); return x; }
""", ("<FuncDef>", "<FuncType>", "<FuncFParams>", "<FuncFParam>",
       "<FuncRParams>", "<UnaryExp>", "<LVal>")),
    Case("precedence_and_condition", """int main() {
  int x;
  x = 1 + 2 * 3;
  if (x >= 7 && x != 9 || !x) x = x - 1;
  return x;
}
""", ("<MulExp>", "<AddExp>", "<RelExp>", "<EqExp>", "<LAndExp>",
       "<LOrExp>", "<Cond>")),
    Case("loops_and_switch", """int main() {
  int i = 0;
  while (i < 2) i = i + 1;
  switch (i) { case 1: break; default: continue; }
  return i;
}
""", ("<CaseStmt>", "<Stmt>", "<LVal>", "<Cond>")),
    Case("printf_and_empty_statement", """int main() {
  printf("value=%d\\n", 5);
  ;
  return 0;
}
""", ("<Stmt>", "<Exp>")),
    Case("declaration_productions", """const char letter = 'a';
const int limits[2] = {1, 2};
static char global_char;
int plain, initialized = 2;
int array[2];
int values[2] = {3, 4};
int main() { return limits[0]; }
""", ("<ConstDecl>", "<ConstDef>", "<ConstInitVal>", "<VarDecl>",
       "<VarDef>", "<InitVal>", "<ConstExp>", "<Number>")),
    Case("function_type_and_parameter_forms", """void noop() { return; }
char identity(char value) { return value; }
int sum(int first, char rest[]) { return first + rest[0]; }
int main() { int result = sum(1, 2); noop(); return result; }
""", ("<FuncDef>", "<FuncType>", "<FuncFParams>", "<FuncFParam>",
       "<FuncRParams>", "<UnaryExp>", "<Number>")),
    Case("statement_alternatives", """int main() {
  int x = 0;
  { x = 1; }
  x + 1;
  if (x) x = 2; else x = 3;
  while (x < 4) ;
  switch (x) { case 'a': break; default: continue; }
  return;
}
""", ("<Block>", "<Stmt>", "<Cond>", "<CaseStmt>", "<Number>")),
    Case("expression_operator_and_lvalue_forms", """int main() {
  int a[2];
  char c = 'x';
  a = -(int)(+c) + 8 * 4 / 2 % 3 - 1;
  if (a[0] < 9 && a[0] > 1 && a[0] <= 8 && a[0] >= 2
      && a[0] == 3 && a[0] != 4 || !c) return (a[0]);
  return c;
}
""", ("<LVal>", "<PrimaryExp>", "<Number>", "<UnaryOp>", "<UnaryExp>",
       "<MulExp>", "<AddExp>", "<RelExp>", "<EqExp>", "<LAndExp>",
       "<LOrExp>", "<Cond>", "<Exp>")),
    Case("indexed_lvalue_assignment", "int main() { int a[2]; a[0] = 1; return a[0]; }\n",
         ("<LVal>", "<Exp>", "<Stmt>")),
    Case("missing_semicolon", "int main() {\n int x\n return 0;\n}\n", expected_error="2 i\n"),
    Case("missing_rparen", "int main() {\n if (1 { return 0; }\n return 0;\n}\n", expected_error="2 j\n"),
    Case("missing_rbracket", "int main() {\n int a[2;\n return 0;\n}\n", expected_error="2 k\n"),
    Case("missing_semicolon_return", "int main() {\n return 1\n}\n", expected_error="2 i\n"),
    Case("missing_semicolon_bare_return", "int main() {\n return\n}\n", expected_error="2 i\n"),
    Case("missing_semicolon_bare_return_before_assignment", "int main() {\n return\n x = 1;\n return 0;\n}\n", expected_error="2 i\n"),
    Case("missing_semicolon_break", "int main() {\n while (1) break\n return 0;\n}\n", expected_error="2 i\n"),
    Case("missing_rparen_function", "int f(int x { return x; }\nint main() { return 0; }\n", expected_error="1 j\n"),
    Case("missing_rparen_call", "int f() { return 1; }\nint main() { return f(1; }\n", expected_error="2 j\n"),
    Case("missing_rparen_printf", "int main() {\n printf(\"x\";\n return 0;\n}\n", expected_error="2 j\n"),
    Case("missing_rparen_switch", "int main() {\n switch (1 { case 1: break; }\n return 0;\n}\n", expected_error="2 j\n"),
    Case("missing_rbracket_parameter", "int f(int a[) { return a[0]; }\nint main() { return 0; }\n", expected_error="1 k\n"),
    Case("missing_rbracket_lvalue", "int main() {\n int a[2];\n return a[0;\n}\n", expected_error="3 k\n"),
    Case("missing_rbracket_assignment", "int main() {\n int a[2];\n a[0 = 1;\n return 0;\n}\n", expected_error="3 k\n"),
    Case("official_error_sample", """int main(){
    int c;
    c = get_int()
    if(1 & 2){
        printf("output is %d\\n", c);
    }
    return 0;
}
""", expected_error="3 i\n4 a\n"),
]

CASE_COUNT = 64
CASES += [
    Case("string_array_initializer", 'int main() { char text[5] = "test"; return 0; }\n',
         ("<InitVal>", "<VarDef>")),
    Case("const_string_array_initializer", 'const char text[5] = "test"; int main() { return text[0]; }\n',
         ("<ConstInitVal>", "<ConstDef>", "<ConstDecl>")),
    Case("block_comment_line_recovery", """/* comment start
comment body
*/
int main() {
  int value = 1
  return value;
}
""", expected_error="5 i\n"),
    Case("missing_call_argument_before_semicolon", """int f() { return 0; }
int main() {
  f(;
  return 0;
}
""", expected_error="3 j\n"),
    Case("missing_formal_list_before_block", """int f({ return 0; }
int main() { return 0; }
""", expected_error="1 j\n"),
    Case("deep_parentheses", "int main() { return " + "(" * CASE_COUNT + "1" + ")" * CASE_COUNT + "; }\n",
         ("<PrimaryExp>", "<Exp>")),
    Case("long_operator_chain", "int main() { return " + " + ".join(["1"] * CASE_COUNT) + "; }\n",
         ("<AddExp>", "<CompUnit>")),
    Case("many_function_parameters", "int f(" + ", ".join(
         f"int p{i}" for i in range(CASE_COUNT)) + ") { return 0; }\n" +
         "int main() { return f(" + ", ".join(["1"] * CASE_COUNT) + "); }\n",
         ("<FuncFParams>", "<FuncRParams>", "<CompUnit>")),
    Case("many_switch_cases", "int main() { switch (1) { " +
         " ".join(f"case {i}: ;" for i in range(CASE_COUNT)) +
         " default: ; } return 0; }\n", ("<CaseStmt>", "<CompUnit>")),
]


def generated_cases(rounds: int, seed: int) -> list[Case]:
    rng = random.Random(seed)
    names = ["a", "b", "value", "items", "result"]
    numbers = ["0", "1", "2", "7", "12"]
    bin_ops = ["+", "-", "*", "/", "%"]
    rel_ops = ["<", ">", "<=", ">=", "==", "!="]

    def lval() -> str:
        name = rng.choice(names)
        return f"{name}[{rng.choice(numbers)}]" if rng.randrange(3) == 0 else name

    def exp(depth: int = 0) -> str:
        if depth >= 2 or rng.randrange(3) == 0:
            atom = rng.choice(numbers + ["'a'", "'\\n'", lval()])
            if rng.randrange(5) == 0:
                atom = f"({atom})"
            return atom
        left = exp(depth + 1)
        right = exp(depth + 1)
        return f"{left} {rng.choice(bin_ops)} {right}"

    def cond() -> str:
        terms = [f"{exp()} {rng.choice(rel_ops)} {exp()}" for _ in range(rng.randint(1, 3))]
        result = f" {rng.choice(['&&', '||'])} ".join(terms)
        if rng.randrange(4) == 0:
            result += f" || !{lval()}"
        return result

    def stmt(depth: int = 0) -> str:
        choice = rng.randrange(8 if depth < 2 else 6)
        if choice == 0:
            return f"{lval()} = {exp()};"
        if choice == 1:
            return f"{exp()};"
        if choice == 2:
            return "return;" if rng.randrange(2) == 0 else f"return {exp()};"
        if choice == 3:
            return f"printf(\"%d\\n\", {exp()});"
        if choice == 4:
            return f"if ({cond()}) {stmt(depth + 1)} else {stmt(depth + 1)}"
        if choice == 5:
            return f"while ({cond()}) {stmt(depth + 1)}"
        if choice == 6 and depth < 2:
            return "{ " + " ".join(stmt(depth + 1) for _ in range(rng.randint(1, 3))) + " }"
        return rng.choice([";", "break;", "continue;"])

    cases: list[Case] = []
    for index in range(1, rounds + 1):
        declarations = [
            f"int {name};" if rng.randrange(2) else f"int {name} = {exp()};"
            for name in names
        ]
        if rng.randrange(2):
            declarations.append(f"int items[{rng.randint(1, 8)}] = {{{exp()}, {exp()}}};")

        helper_type = rng.choice(["int", "char", "void"])
        helper_body = "return;" if helper_type == "void" else f"return {exp()};"
        helper = f"{helper_type} helper(int p, char q[]) {{ {helper_body} }}"
        body = [stmt() for _ in range(rng.randint(3, 7))]
        body.append(f"{rng.choice(names)} = helper({exp()}, {exp()});")
        source = "\n".join(declarations + [helper,
            "int main() { " + " ".join(body) + " return 0; }"])
        cases.append(Case(f"random_{index:04d}", source))
    return cases


def generated_missing_delimiters(rounds: int, seed: int) -> list[Case]:
    rng = random.Random(seed)
    cases: list[Case] = []
    for index, case in enumerate(generated_cases(rounds, seed + 1), start=1):
        matches = []
        matches = list(re.finditer(r"\)|\]", case.source))
        if not matches:
            continue
        token = rng.choice(matches)
        source = case.source[:token.start()] + case.source[token.end():]
        cases.append(Case(f"mutation_{index:04d}", source, any_error=True))
    return cases


def load_l1_oracle(repo: Path):
    # Import the existing oracle without leaving generated files in the repo.
    sys.dont_write_bytecode = True
    path = repo / "test" / "L1_lexer" / "differential_test.py"
    spec = importlib.util.spec_from_file_location("l1_lexer_oracle", path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load L1 oracle: {path}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module.oracle


def first_difference(expected: str, actual: str) -> str:
    exp = expected.splitlines()
    act = actual.splitlines()
    for line, (left, right) in enumerate(zip(exp, act), start=1):
        if left != right:
            return f"line {line}: expected {left!r}, got {right!r}"
    if len(exp) != len(act):
        return f"line {min(len(exp), len(act)) + 1}: line count differs"
    return "contents differ"


def run_case(case: Case, number: int, compiler: Path, work_root: Path,
             lexer_oracle, timeout: float, keep: bool) -> tuple[bool, str]:
    case_dir = work_root / f"case_{number:02d}_{case.name}"
    case_dir.mkdir(parents=True, exist_ok=True)
    (case_dir / "testfile.txt").write_text(case.source, encoding="utf-8", newline="")

    try:
        result = subprocess.run(
            [str(compiler)], cwd=case_dir, capture_output=True, text=True,
            timeout=timeout,
        )
    except subprocess.TimeoutExpired:
        report = f"case timed out after {timeout}s; likely parser made no progress\n"
        (case_dir / "failure.txt").write_text(report, encoding="utf-8")
        return False, f"{case.name}: timed out; see {case_dir}"

    if result.returncode != 0:
        detail = (f"nonzero exit {result.returncode}\nstdout:\n{result.stdout}"
                  f"\nstderr:\n{result.stderr}")
        (case_dir / "failure.txt").write_text(detail, encoding="utf-8")
        return False, f"{case.name}: compiler returned {result.returncode}; see {case_dir}"

    if case.any_error:
        output_path = case_dir / "error.txt"
        actual = output_path.read_text(encoding="utf-8") if output_path.exists() else ""
        if not actual:
            detail = f"expected a syntax error, but error.txt is missing or empty\n{result.stderr}"
            (case_dir / "failure.txt").write_text(detail, encoding="utf-8")
            return False, f"{case.name}: missing syntax error output; see {case_dir}"
        if not keep:
            shutil.rmtree(case_dir)
        return True, ""

    if case.expected_error is not None:
        output_path = case_dir / "error.txt"
        actual = output_path.read_text(encoding="utf-8") if output_path.exists() else ""
        if actual != case.expected_error:
            detail = (f"expected error.txt:\n{case.expected_error}"
                      f"actual error.txt:\n{actual}\nstdout:\n{result.stdout}"
                      f"stderr:\n{result.stderr}")
            (case_dir / "failure.txt").write_text(detail, encoding="utf-8")
            return False, f"{case.name}: {first_difference(case.expected_error, actual)}; see {case_dir}"
        if not keep:
            shutil.rmtree(case_dir)
        return True, ""

    output_path = case_dir / "parser.txt"
    actual = output_path.read_text(encoding="utf-8") if output_path.exists() else ""
    expected_tokens, kind = lexer_oracle(case.source)
    if kind != "lexer":
        return False, f"internal test setup error in {case.name}: lexer oracle returned {kind}"

    actual_lines = actual.splitlines()
    actual_tokens = [line for line in actual_lines if line.split(" ", 1)[0] in TOKEN_CODES]
    expected_token_lines = expected_tokens.splitlines()
    problems: list[str] = []
    if actual_tokens != expected_token_lines:
        problems.append("Token sequence: " + first_difference(
            "\n".join(expected_token_lines), "\n".join(actual_tokens)))

    for marker in case.required_markers:
        if marker not in actual_lines:
            problems.append(f"missing grammar marker {marker}")
    if case.marker_counts is not None:
        for marker, expected_count in case.marker_counts.items():
            actual_count = actual_lines.count(marker)
            if actual_count != expected_count:
                problems.append(f"{marker}: expected {expected_count} outputs, got {actual_count}")
    forbidden = {"<Decl>", "<BType>", "<BlockItem>", "<StringConst>"}
    emitted_forbidden = sorted(forbidden.intersection(actual_lines))
    if emitted_forbidden:
        problems.append("must not emit: " + ", ".join(emitted_forbidden))
    if actual_lines and actual_lines[-1] != "<CompUnit>":
        problems.append("output does not end with <CompUnit>")
    if not actual:
        problems.append("parser.txt is missing or empty")
    if case.expected_output is not None and actual != case.expected_output:
        problems.append("parser.txt differs from the official sample output: " +
                        first_difference(case.expected_output, actual))

    if problems:
        detail = ("\n".join(problems) + f"\n--- source ---\n{case.source}"
                  f"\n--- parser.txt ---\n{actual}\n--- stderr ---\n{result.stderr}")
        (case_dir / "failure.txt").write_text(detail, encoding="utf-8")
        return False, f"{case.name}: {problems[0]}; see {case_dir}"

    if not keep:
        shutil.rmtree(case_dir)
    return True, ""


TOKEN_CODES = {
    "IDENFR", "INTCON", "CHARCON", "STRCON", "CONSTTK", "INTTK", "CHARTK",
    "STATICTK", "BREAKTK", "CONTINUETK", "IFTK", "MAINTK", "ELSETK",
    "WHILETK", "RETURNTK", "VOIDTK", "PRINTFTK", "SWITCHTK", "CASETK",
    "DEFAULTTK", "AND", "OR", "LEQ", "GEQ", "EQL", "NEQ", "NOT", "PLUS",
    "MINU", "MULT", "DIV", "MOD", "LSS", "GRE", "SEMICN", "COMMA", "COLON",
    "LPARENT", "RPARENT", "LBRACK", "RBRACK", "LBRACE", "RBRACE", "ASSIGN",
}


def main() -> int:
    root = Path(__file__).resolve().parents[2]
    cli = argparse.ArgumentParser(description="Test the L2 recursive-descent parser")
    cli.add_argument("--compiler", type=Path, help="path to Compiler.exe")
    cli.add_argument("--timeout", type=float, default=3.0, help="seconds per input")
    cli.add_argument("--keep", action="store_true", help="keep passing case directories")
    cli.add_argument("--rounds", type=int, default=100, help="generated valid programs")
    cli.add_argument("--mutations", type=int, default=100,
                     help="generated programs with one missing ;, ), or ]")
    cli.add_argument("--seed", type=int, default=20261010, help="random seed")
    args = cli.parse_args()

    if args.rounds < 0 or args.mutations < 0:
        cli.error("--rounds and --mutations must be non-negative")

    compiler = (args.compiler or root / "test" / "build" / "bin" / "ParserTest.exe").resolve()
    if not compiler.exists():
        print(f"Compiler not found: {compiler}", file=sys.stderr)
        return 2

    try:
        lexer_oracle = load_l1_oracle(root)
    except Exception as exc:
        print(f"Unable to load lexer oracle: {exc}", file=sys.stderr)
        return 2

    work_root = Path(__file__).resolve().parent / ".work"
    if work_root.exists():
        shutil.rmtree(work_root)
    work_root.mkdir(parents=True)

    cases = (CASES + generated_cases(args.rounds, args.seed) +
             generated_missing_delimiters(args.mutations, args.seed ^ 0x5A5A))
    official_doc_path = root / "doc" / "question" / "L2-语法分析.md"
    doc_text = official_doc_path.read_text(encoding="utf-8").replace("\u00a0", " ")
    official_source = doc_text.split("### 正确源程序样例", 1)[1].split("样例输入：", 1)[1].split("样例输出：", 1)[0].strip() + "\n"
    output_section = doc_text.split("### 正确源程序样例", 1)[1].split("### 错误源程序样例", 1)[0]
    output_section = output_section.split("样例输出：", 1)[1]
    official_lines = []
    for line in output_section.splitlines():
        line = line.strip()
        if not line:
            if official_lines:
                break
            continue
        official_lines.append(line)
    cases.insert(0, Case("official_correct_sample", official_source,
                         expected_output="\n".join(official_lines) + "\n"))
    failures: list[str] = []
    for number, case in enumerate(cases, start=1):
        ok, message = run_case(case, number, compiler, work_root,
                               lexer_oracle, args.timeout, args.keep)
        if ok:
            print(f"[PASS] {number}/{len(cases)} {case.name}")
        else:
            print(f"[FAIL] {message}")
            failures.append(message)

    summary = f"Summary: {len(cases) - len(failures)} passed, {len(failures)} failed (seed={args.seed})"
    (work_root / "summary.txt").write_text(
        summary + ("\n" + "\n".join(failures) if failures else "") + "\n",
        encoding="utf-8",
    )
    print("\n" + summary)
    print(f"Work directory: {work_root}")
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
