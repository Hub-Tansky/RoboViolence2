#!/usr/bin/env python3
"""tools/lint-changed.py (ROBO-351): which findings count for a staged diff and for a PR's range. The linters are stubbed
with their JSON output, so the test needs none of them; CI's `lint` job runs the real ones."""
import contextlib
import importlib.util
import io
import os
import shutil
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
spec = importlib.util.spec_from_file_location("lint_changed", os.path.join(ROOT, "tools", "lint-changed.py"))
lint = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lint)

WORKFLOW = ".github/workflows/w.yml"
BASE = {
    "a.py": "import os\nx = 1\ny = 2\n",
    "s.sh": "#!/bin/sh\na=1\nb=2\n",
    WORKFLOW: "jobs:\n  j:\n    steps:\n      - run: |\n          a=1\n          b=2\n      - run: c=3\n      - run: >\n          d=1\n          e=2\n      - run: |\n          f=1\n",
}
EDIT = {  # line 3 of a.py and s.sh; line 6 (script line 2) and 7 (one-line script) and 10 (folded script)
    "a.py": "import os\nx = 1\ny = 3\n",
    "s.sh": "#!/bin/sh\na=1\nb=3\n",
    WORKFLOW: "jobs:\n  j:\n    steps:\n      - run: |\n          a=1\n          b=3\n      - run: c=4\n      - run: >\n          d=1\n          e=3\n      - run: |\n          f=1\n",
}


def ruff(row, code="F401", end=None):
    return [{"filename": "a.py", "code": code, "message": "m", "location": {"row": row}, "end_location": {"row": end or row}}]


def shell(line, level="warning", code=2034):
    return [{"file": "s.sh", "line": line, "endLine": line, "code": code, "level": level, "message": "m"}]


def action(line, inner=None, kind="shellcheck", sc="SC2034:warning"):
    message = f"shellcheck reported issue in this script: {sc}:{inner}:1: m" if inner else "m"
    return [{"filepath": WORKFLOW, "line": line, "kind": kind, "message": message}]


# (case, file, the linter's findings, exit code, text in the output)
CASES = [
    ("ruff: unchanged line", "a.py", ruff(1), 0, ""),
    ("ruff: changed line", "a.py", ruff(3), 1, "a.py:3: F401 m"),
    ("ruff: range reaches the changed line", "a.py", ruff(2, end=3), 1, "a.py:2: F401 m"),
    ("ruff: syntax error on an unchanged line", "a.py", ruff(1, code=None), 1, "a.py:1: invalid-syntax m"),
    ("shellcheck: unchanged line", "s.sh", shell(2), 0, ""),
    ("shellcheck: changed line", "s.sh", shell(3), 1, "s.sh:3: SC2034 m"),
    ("shellcheck: parse error on an unchanged line", "s.sh", shell(2, "error", 1073), 1, "s.sh:2: SC1073 m"),
    ("shellcheck: error-level finding on an unchanged line", "s.sh", shell(2, "error", 2068), 0, ""),
    ("actionlint: unchanged script line", WORKFLOW, action(4, 1), 0, ""),
    ("actionlint: changed script line, reported at run:", WORKFLOW, action(4, 2), 1, f"{WORKFLOW}:6: shellcheck"),
    ("actionlint: one-line script", WORKFLOW, action(7, 1), 1, f"{WORKFLOW}:7: shellcheck"),
    ("actionlint: folded script", WORKFLOW, action(8, 1), 1, f"{WORKFLOW}:8: shellcheck"),
    ("actionlint: script that doesn't parse", WORKFLOW, action(4, 1, sc="SC1073:error"), 1, f"{WORKFLOW}:5: shellcheck"),
    ("actionlint: expression in a script, reported at run:", WORKFLOW, action(4, kind="expression"), 1, f"{WORKFLOW}:4: expression"),
    ("actionlint: expression in an unchanged script", WORKFLOW, action(11, kind="expression"), 0, ""),
    ("actionlint: unchanged key", WORKFLOW, action(2, kind="expression"), 0, ""),
    ("actionlint: syntax error on an unchanged line", WORKFLOW, action(2, kind="syntax-check"), 1, f"{WORKFLOW}:2: syntax-check: m"),
]
failed = 0


def git(*args):
    return subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@example.invalid", "-c", "core.autocrlf=false", *args],
                          check=True, capture_output=True, text=True).stdout.strip()


def write(files):
    for path, text in files.items():
        os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    git("add", "-A")


def check(mode):
    global failed
    for name, path, findings, code, expected in CASES:
        if path == "a.py":  # ruff prints absolute paths
            findings = [dict(f, filename=os.path.abspath(path)) for f in findings]
        lint.run_json = lambda args, findings=findings: findings
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(io.StringIO()):
            got = lint.main([path])
        if got != code or expected not in out.getvalue() or (not expected and out.getvalue()):
            failed += 1
            print(f"FAIL {mode} {name}: exit {got}, {out.getvalue()!r}")


for var in ("PRE_COMMIT_FROM_REF", "PRE_COMMIT_TO_REF"):
    os.environ.pop(var, None)
real_run_json = lint.run_json
repo = tempfile.mkdtemp()
try:
    os.chdir(repo)
    git("init", "-q")
    write(BASE)
    git("commit", "-q", "-m", "base")
    base = git("rev-parse", "HEAD")
    write(EDIT)
    check("staged")
    git("commit", "-q", "-m", "edit")
    os.environ.update(PRE_COMMIT_FROM_REF=base, PRE_COMMIT_TO_REF="HEAD")
    check("range")

    # actionlint reports an empty workflow at line 1, which it doesn't have.
    write({WORKFLOW: ""})
    lint.run_json = lambda args: action(1, kind="syntax-check")
    with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
        if lint.main([WORKFLOW]) != 1:
            failed += 1
            print("FAIL an empty workflow must be reported")
    git("reset", "-q", "--hard")

    # A moved file counts only the lines the move edits.
    git("mv", "s.sh", "moved.sh")
    git("commit", "-q", "-m", "move")
    os.environ.update(PRE_COMMIT_FROM_REF="HEAD^")
    lint.run_json = lambda args: [dict(f, file="moved.sh") for f in shell(2)]
    with contextlib.redirect_stdout(io.StringIO()):
        if lint.main(["moved.sh"]) != 0:
            failed += 1
            print("FAIL a pure move must not report old findings")

    # A linter that can't run must not look clean.
    lint.run_json = lambda args: real_run_json([sys.executable, "-c", "import sys; sys.exit(3)"])
    with contextlib.redirect_stderr(io.StringIO()):
        if lint.main(["a.py"]) != 2:
            failed += 1
            print("FAIL a crashed linter must exit 2")
        lint.run_json = lambda args: real_run_json(["no-such-linter"])
        if lint.main(["a.py"]) != 2:
            failed += 1
            print("FAIL a missing linter must exit 2")
finally:
    os.chdir(ROOT)
    shutil.rmtree(repo, ignore_errors=True)

print("lint changed: ok" if not failed else f"lint changed: {failed} failed")
sys.exit(1 if failed else 0)
