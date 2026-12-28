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
SHELL_IN_RUN = re.compile(r"SC(\d+):(\w+):(\d+):\d+:")


def renamed(diff_args):
    """{new path: old path}, so a moved file counts only the lines the move edits."""
    out = subprocess.run(["git", "--literal-pathspecs", "diff", "-M", "--diff-filter=R", "--name-status", "-z", *diff_args],
                         capture_output=True, check=True).stdout.decode("utf-8", "replace").split("\0")
    return dict(zip(out[2::3], out[1::3]))


def changed_lines(path, old, diff_args):
    """Line numbers of `path` (named `old` before the change) that the diff adds or edits."""
    diff = subprocess.run(["git", "--literal-pathspecs", "diff", "-M", "--text", "-U0", "--no-color", "--no-ext-diff", *diff_args, "--", old, path],
                          capture_output=True, check=True).stdout.decode("utf-8", "replace")
    lines = set()
    for start, count in HUNK.findall(diff):
        lines.update(range(int(start), int(start) + int(count or 1)))
    return lines


def shell_parse_error(code, level):
    """SC1xxx are shellcheck's parser messages; an error-level SC2xxx is an ordinary finding."""
    return level == "error" and 1000 <= int(code) < 2000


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
    for f in run_json(["shellcheck", "--norc", "--format=json", *files]):
        yield f["file"], f["line"], f["endLine"], f"SC{f['code']} {f['message']}", shell_parse_error(f["code"], f["level"])


def block_end(text, line):
    """Last line of the block scalar or folded text whose key is on `line`; `line` itself for a one-line value."""
    indent = re.match(r"[\s-]*", text[line - 1]).end()  # the key's column, past a list item's dash
    end = line
    while end < len(text) and (not text[end].strip() or len(text[end]) - len(text[end].lstrip()) > indent):
        end += 1
    return end


def actionlint(files):
    """actionlint reports a finding in a script at its `run:` key: map it to the script line, or to the whole script."""
    for f in run_json(["actionlint", "-pyflakes=", "-format", "{{json .}}", *files]):
        line = last = f["line"]
        broken = f["kind"] == "syntax-check"
        with open(f["filepath"], encoding="utf-8") as workflow:
            text = workflow.read().splitlines() or [""]  # an empty workflow is reported at line 1
        inner = SHELL_IN_RUN.search(f["message"]) if f["kind"] == "shellcheck" else None
        if inner:
            broken = shell_parse_error(inner.group(1), inner.group(2))
        if inner and re.search(r"\brun:\s*\|", text[line - 1]):
            line = last = line + int(inner.group(3))
        elif inner or re.search(r":\s*[|>]", text[line - 1]):
            last = block_end(text, line)
        yield f["filepath"], line, last, f"{f['kind']}: {f['message']}", broken


def main(files):
    base, head = os.environ.get("PRE_COMMIT_FROM_REF"), os.environ.get("PRE_COMMIT_TO_REF")
    diff_args = [f"{base}...{head}"] if base and head else ["--cached"]
    groups = [(ruff, [f for f in files if f.endswith(".py")]),
              (shellcheck, [f for f in files if SHELL.search(f)]),
              (actionlint, [f for f in files if WORKFLOW.match(f)])]
    found = 0
    try:
        moved = renamed(diff_args)
        for tool, paths in groups:
            if not paths:
                continue
            lines = {p: changed_lines(p, moved.get(p, p), diff_args) for p in paths}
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
