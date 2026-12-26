#!/usr/bin/env python3
"""ROBO-421: packaging/store-symbols.sh stores the symbols whatever file names the vault holds, also when another
platform's build pushes first. Runs the real script against a local bare repository. Its Windows run is the proof:
only Windows refuses a name with : * ? " < > |."""
import os
import shutil
import stat
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
URL = "https://x-access-token:secret@github.com/Hub-Tansky/rv2-docs.git"  # what the script clones with SYMBOLS_TOKEN=secret
TAG = "v9.9.9"
PRESET = "win-x64-msvc"
ZIP = f"roboviolence2-{PRESET}-{TAG}-symbols.zip"
OTHER_ZIP = f"roboviolence2-linux-x64-{TAG}-symbols.zip"
DIR = "30-dev/crash-debug"
BAD_NAMES = ["a ? b.md", "20-product/a: b.md", "30-dev/a ? b.md"]  # the root and a parent of DIR too
OLD = {**{name: name.encode() for name in BAD_NAMES}, f"{DIR}/v9.9.8/old.zip": b"old"}

if os.name == "nt":  # Git's bash, as in the workflow; plain "bash" can be WSL's in System32
    git_core = subprocess.run(["git", "--exec-path"], check=True, capture_output=True, text=True).stdout.strip()
    BASH = str(Path(git_core).parents[2] / "bin" / "bash.exe")
else:
    BASH = "bash"


def git(*args, data=None):
    who = ["-c", "user.name=t", "-c", "user.email=t@example.com"]
    return subprocess.run(["git", *who, f"--git-dir={vault}", *args], input=data, check=True, stdout=subprocess.PIPE).stdout


def write_tree(files):
    """The tree of {path: bytes}, made without an index: the index refuses the bad names on Windows."""
    entries, folders = b"", {}
    for path, content in files.items():
        folder, _, rest = path.partition("/")
        if rest:
            folders.setdefault(folder, {})[rest] = content
        else:
            entries += b"100644 blob %s\t%s\0" % (git("hash-object", "-w", "--stdin", data=content).strip(), path.encode())
    for folder, content in folders.items():
        entries += b"040000 tree %s\t%s\0" % (write_tree(content).encode(), folder.encode())
    return git("mktree", "-z", data=entries).decode().strip()


def commit(files, *parent):
    return git("commit-tree", "-m", "vault", *parent, write_tree(files)).decode().strip()


def files_on_main():
    names = git("ls-tree", "-r", "-z", "--name-only", "main").decode().split("\0")[:-1]
    return {name: git("cat-file", "blob", f"main:{name}") for name in names}


def remove_read_only(func, path, _):  # git's object files on Windows
    os.chmod(path, stat.S_IWRITE)
    func(path)


failures = 0
for case in ("alone", "another platform pushed first"):
    tmp = Path(tempfile.mkdtemp())
    vault = tmp / "vault.git"
    subprocess.run(["git", "init", "-q", "--bare", "-b", "main", str(vault)], check=True)
    first = commit(OLD)
    git("update-ref", "refs/heads/main", first)
    want = {**OLD, f"{DIR}/{TAG}/{ZIP}": b"symbols"}
    if case != "alone":
        want[f"{DIR}/{TAG}/{OTHER_ZIP}"] = b"other"
        other = commit({**OLD, f"{DIR}/{TAG}/{OTHER_ZIP}": b"other"}, "-p", first)
        # The first push meets a main that has just moved
        hook = vault / "hooks" / "update"
        hook.parent.mkdir(exist_ok=True)
        hook.write_bytes(f'#!/bin/sh\n[ "$2" = {first} ] || exit 0\ngit update-ref refs/heads/main {other}\nexit 1\n'.encode())
        hook.chmod(0o755)
    symbols = tmp / "workspace" / "symbols"
    symbols.mkdir(parents=True)
    (symbols / ZIP).write_bytes(b"symbols")
    temp = tmp / "runner"
    temp.mkdir()
    env = {**os.environ, "SYMBOLS_TOKEN": "secret", "RUNNER_TEMP": str(temp), "GITHUB_WORKSPACE": str(tmp / "workspace"),
           "GITHUB_REF_NAME": TAG, "GITHUB_SHA": "0" * 40, "GIT_CONFIG_COUNT": "2",
           "GIT_CONFIG_KEY_0": f"url.{vault.as_uri()}.insteadOf", "GIT_CONFIG_VALUE_0": URL,
           # No identity but the script's own, as on a runner
           "GIT_CONFIG_KEY_1": "user.useConfigOnly", "GIT_CONFIG_VALUE_1": "true", "GIT_CONFIG_GLOBAL": os.devnull}
    run = subprocess.run([BASH, "packaging/store-symbols.sh", PRESET], cwd=ROOT, env=env, stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT, encoding="utf-8", errors="replace")
    got = files_on_main()
    problems = [f"exit code {run.returncode}"] if run.returncode else []
    if got != want:
        problems.append(f"main holds {sorted(got)}, expected {sorted(want)}")
    if any(temp.iterdir()):
        problems.append("the clone with the token is left behind")
    if problems:
        failures += 1
        print(f"FAIL {case}: {'; '.join(problems)}\n{run.stdout}")
    shutil.rmtree(tmp, onerror=remove_read_only)
sys.exit(1 if failures else 0)
