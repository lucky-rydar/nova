"""Checks that every test file under tests/ follows the project's test file format.

The format: a module docstring first, with one line `- test_name: what is checked` per
test; then imports, then helpers of this file, then tests; at most 150 lines. Files in
tests/clientless and tests/ui drive the system only through the framework.

- test_docstring_lists_tests: the docstring lists exactly the tests defined in the file
- test_file_order: docstring, then imports, then helpers, then tests
- test_file_length: the file has at most 150 lines
- test_uses_only_framework: clientless and ui files have no direct process, socket or sleep use
"""

import ast
import re
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parent
MAX_LINES = 150
FRAMEWORK_ONLY_DIRS = {"clientless", "ui"}
FORBIDDEN_MODULES = {"subprocess", "socket"}
FORBIDDEN_CALLS = {"os.system", "time.sleep"}
LISTED = re.compile(r"^\s*-\s+(test_\w+)\s*:\s*\S")
FILES = sorted(p for p in ROOT.rglob("test_*.py") if ".run" not in p.relative_to(ROOT).parts)


def name_of(path):
    return path.relative_to(ROOT).as_posix()


def parse(path):
    return ast.parse(path.read_text(encoding="utf-8"), filename=str(path))


def report(path, problems):
    if problems:
        lines = "".join(f"\n  - {problem}" for problem in problems)
        pytest.fail(f"tests/{name_of(path)}:{lines}", pytrace=False)


def is_test(node):
    if isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef)):
        return node.name.startswith("test_")
    return isinstance(node, ast.ClassDef) and node.name.startswith("Test")


def forbidden_uses(tree):
    """Yields (line, what) for each use of a forbidden module or call, aliases included."""
    aliases = {}
    for node in ast.walk(tree):
        if isinstance(node, ast.Import):
            for alias in node.names:
                aliases[alias.asname or alias.name] = alias.name
                if alias.name.split(".")[0] in FORBIDDEN_MODULES:
                    yield node.lineno, f"import {alias.name}"
        elif isinstance(node, ast.ImportFrom) and node.module:
            if node.module.split(".")[0] in FORBIDDEN_MODULES:
                yield node.lineno, f"from {node.module} import ..."
            for alias in node.names:
                if f"{node.module}.{alias.name}" in FORBIDDEN_CALLS:
                    yield node.lineno, f"from {node.module} import {alias.name}"
    for node in ast.walk(tree):
        if isinstance(node, ast.Attribute) and isinstance(node.value, ast.Name):
            call = f"{aliases.get(node.value.id)}.{node.attr}"
            if call in FORBIDDEN_CALLS:
                yield node.lineno, call


@pytest.mark.parametrize("path", FILES, ids=name_of)
def test_docstring_lists_tests(path):
    tree = parse(path)
    docstring = ast.get_docstring(tree)
    if docstring is None:
        report(path, ["add a module docstring at the top with `- test_name: what is checked` lines"])
    listed = [m.group(1) for line in docstring.splitlines() if (m := LISTED.match(line))]
    functions = (ast.FunctionDef, ast.AsyncFunctionDef)
    defined = [n.name for n in ast.walk(tree) if isinstance(n, functions) and is_test(n)]
    problems = [f"add to the module docstring: `- {n}: <what is checked>`"
                for n in defined if n not in listed]
    problems += [f"docstring lists `{n}` but there is no such test: remove the line or fix the name"
                 for n in listed if n not in defined]
    problems += [f"docstring lists `{n}` more than once: keep one line"
                 for n in sorted(set(listed)) if listed.count(n) > 1]
    report(path, problems)


@pytest.mark.parametrize("path", FILES, ids=name_of)
def test_file_order(path):
    body = parse(path).body
    if body and isinstance(body[0], ast.Expr) and isinstance(body[0].value, ast.Constant):
        body = body[1:]
    problems, seen_code, seen_test = [], False, False
    for node in body:
        if isinstance(node, (ast.Import, ast.ImportFrom)):
            if seen_code:
                problems.append(f"line {node.lineno}: move this import up, above helpers and tests")
        elif is_test(node):
            seen_code = seen_test = True
        else:
            seen_code = True
            if seen_test:
                problems.append(f"line {node.lineno}: move this helper above the first test")
    report(path, problems)


@pytest.mark.parametrize("path", FILES, ids=name_of)
def test_file_length(path):
    count = len(path.read_text(encoding="utf-8").splitlines())
    if count > MAX_LINES:
        report(path, [f"{count} lines, the limit is {MAX_LINES}: split it into smaller test files"])


@pytest.mark.parametrize("path", [p for p in FILES if p.relative_to(ROOT).parts[0]
                                  in FRAMEWORK_ONLY_DIRS], ids=name_of)
def test_uses_only_framework(path):
    report(path, [f"line {line}: remove `{what}`; use the framework (framework.wait.until to wait)"
                  for line, what in sorted(forbidden_uses(parse(path)))])
