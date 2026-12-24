#!/usr/bin/env python3
"""Lint Python, shell and workflow files, reporting only lines a change adds or edits (ROBO-351, ADR ROBO-351).

Usage: tools/lint-changed.py <file>...   (run by the `lint-changed-lines` hook in .pre-commit-config.yaml, which pins the tools)
On commit it reads the staged diff. With `pre-commit run --from-ref <base> --to-ref HEAD`, as CI's `lint` job runs it, it reads
<base>...HEAD. An error that stops a file from parsing counts on any line: the line that breaks it may not be the one reported.
Runs ruff on *.py, shellcheck on *.sh and .githooks/*, actionlint (with shellcheck on `run:` scripts) on workflows.
Exit 0: clean. 1: findings. 2: a tool failed or is missing.
"""
import json
import os
import re
import subprocess
import sys

RUFF_RULES = "E9,F,PLE"  # errors only: syntax, undefined and unused names, wrong format strings; no style rules
SHELL_SEVERITY = "warning"  # not info and style, e.g. SC2086 on every unquoted variable
SHELL = re.compile(r"\.sh$|^\.githooks/")
WORKFLOW = re.compile(r"^\.github/workflows/[^/]+\.ya?ml$")
HUNK = re.compile(r"^@@ -\S+ \+(\d+)(?:,(\d+))? @@", re.M)
SHELL_IN_RUN = re.compile(r"SC\d+:\w+:(\d+):\d+:")


def changed_lines(path, diff_args):
    """Line numbers of `path` that the diff adds or edits."""
    diff = subprocess.run(["git", "diff", "--text", "-U0", "--no-color", "--no-ext-diff", *diff_args, "--", path],
                          capture_output=True, check=True).stdout.decode("utf-8", "replace")
    lines = set()
    for start, count in HUNK.findall(diff):
        lines.update(range(int(start), int(start) + int(count or 1)))
    return lines


def run_json(args):
    """The tool's JSON output. These linters exit 1 on findings; anything else, or no JSON, is a tool failure."""
    env = dict(os.environ, SHELLCHECK_OPTS=f"--severity={SHELL_SEVERITY}")
    result = subprocess.run(args, capture_output=True, text=True, encoding="utf-8", env=env)
    if result.returncode not in (0, 1):
        raise RuntimeError(f"{args[0]} exited {result.returncode}: {result.stderr.strip()[:500]}")
    return json.loads(result.stdout)


def ruff(files):
    """Yields (path, first line, last line, message, stops parsing), as the two functions below do."""
    out = run_json(["ruff", "check", "--isolated", "--no-cache", "--select", RUFF_RULES, "--output-format", "json", *files])
    for f in out:
        code = f["code"] or "invalid-syntax"
        yield (os.path.relpath(f["filename"]).replace(os.sep, "/"), f["location"]["row"], f["end_location"]["row"],
               f"{code} {f['message']}", code == "invalid-syntax")


def shellcheck(files):
    for f in run_json(["shellcheck", "--format=json", *files]):
        yield f["file"], f["line"], f["endLine"], f"SC{f['code']} {f['message']}", f["level"] == "error"


def actionlint(files):
    for f in run_json(["actionlint", "-pyflakes=", "-format", "{{json .}}", *files]):
        line = last = f["line"]
        inner = SHELL_IN_RUN.search(f["message"]) if f["kind"] == "shellcheck" else None
        if inner:  # reported at the `run:` key, with the line inside the script
            with open(f["filepath"], encoding="utf-8") as workflow:
                block = re.search(r"\brun:\s*[|>]", workflow.read().splitlines()[line - 1])
            line = last = line + int(inner.group(1)) - (0 if block else 1)
        yield f["filepath"], line, last, f"{f['kind']}: {f['message']}", f["kind"] == "syntax-check"


def main(files):
    base, head = os.environ.get("PRE_COMMIT_FROM_REF"), os.environ.get("PRE_COMMIT_TO_REF")
    diff_args = [f"{base}...{head}"] if base and head else ["--cached"]
    groups = [(ruff, [f for f in files if f.endswith(".py")]),
              (shellcheck, [f for f in files if SHELL.search(f)]),
              (actionlint, [f for f in files if WORKFLOW.match(f)])]
    found = 0
    try:
        for tool, paths in groups:
            if not paths:
                continue
            lines = {p: changed_lines(p, diff_args) for p in paths}
            for path, first, last, message, broken in tool(paths):
                if broken or lines[path].intersection(range(first, last + 1)):
                    found += 1
                    print(f"{path}:{first}: {message}")
    except (OSError, RuntimeError, ValueError, KeyError, subprocess.CalledProcessError) as e:
        print(f"lint-changed: {type(e).__name__}: {e}", file=sys.stderr)
        return 2
    if found:
        print(f"lint-changed: {found} finding(s) on changed lines", file=sys.stderr)
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
