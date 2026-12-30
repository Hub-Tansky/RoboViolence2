#!/usr/bin/env python3
"""ROBO-061: tools/ci-build.py repeats a build once when only link steps on locked files failed, and never otherwise."""
import contextlib
import importlib.util
import io
import os
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
spec = importlib.util.spec_from_file_location("ci_build", os.path.join(ROOT, "tools", "ci-build.py"))
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)
mod.WAIT = 0

# Ninja's output in the failed run https://github.com/Hub-Tansky/RoboViolence2/actions/jobs/159884164501, command shortened
LOCKED = r"""[343/365] Linking CXX executable runtime\test_lang.exe
FAILED: [code=1] runtime/test_lang.exe 
C:\Windows\system32\cmd.exe /C "cd . && cmake.exe -E vs_link_exe -- link.exe /out:runtime\test_lang.exe"
The process cannot access the file because it is being used by another process.
"""
# The failed run https://github.com/Hub-Tansky/RoboViolence2/actions/jobs/161079813983 (ROBO-430)
DENIED = LOCKED.replace("The process cannot access the file because it is being used by another process.", "Access is denied.")
UNRESOLVED = r"""[344/365] Linking CXX executable runtime\test_paste.exe
FAILED: [code=4294967295] runtime/test_paste.exe 
test_paste.cpp.obj : error LNK2019: unresolved external symbol paste
"""
COMPILE = r"""[12/365] Building CXX object tests\test_paste.cpp.obj
FAILED: [code=2] tests/test_paste.cpp.obj 
fatal error C1083: The process cannot access the file because it is being used by another process.
"""
PASSED = "[345/365] Linking CXX executable runtime\\roboviolence.exe\n"
STOPPED = "ninja: build stopped: cannot make progress due to previous errors.\n"

# A build that prints argv[2], argv[3], ... on its first, second, ... run; "ok" is a run that passes. argv[1] counts the runs.
BUILD = """import sys
with open(sys.argv[1], "a+") as f:
    f.write("x"); f.seek(0); n = len(f.read())
out = sys.argv[n + 1]
print(out); sys.exit(0 if out == "ok" else 3)"""

# (case, output of each run, runs, exit code)
CASES = [
    ("a passing build", ["ok"], 1, 0),
    ("a locked link", [LOCKED + PASSED + STOPPED, "ok"], 2, 0),
    ("a link with access denied", [DENIED + PASSED + STOPPED, "ok"], 2, 0),
    ("two locked links", [LOCKED + PASSED + LOCKED + STOPPED, "ok"], 2, 0),
    ("locked twice", [LOCKED + STOPPED, LOCKED + STOPPED, "ok"], 2, 3),
    ("another link error", [UNRESOLVED + STOPPED, "ok"], 1, 3),
    ("a locked link and another error", [LOCKED + UNRESOLVED + STOPPED, "ok"], 1, 3),
    ("a compile step on a locked file", [COMPILE + STOPPED, "ok"], 1, 3),
    ("a failure outside any step", ["ninja: error: loading 'build.ninja'", "ok"], 1, 3),
]

failures = 0
for name, outputs, runs, code in CASES:
    with tempfile.TemporaryDirectory() as d:
        count = os.path.join(d, "runs")
        log = io.TextIOWrapper(io.BytesIO(), encoding="utf-8")
        with contextlib.redirect_stdout(log):
            got_code = mod.main([sys.executable, "-c", BUILD, count, *outputs])
        log.flush()
        text = log.buffer.getvalue().decode("utf-8")
        got_runs = os.path.getsize(count)
    said = "::warning::" in text
    if (got_runs, got_code, said) != (runs, code, runs == 2) or outputs[0].splitlines()[0] not in text:
        print(f"FAIL {name}: {got_runs} runs, exit {got_code}, retry in the log: {said}; expected {runs} runs, exit {code}")
        failures += 1

print("ci build: ok" if failures == 0 else f"ci build: {failures} failed")
sys.exit(1 if failures else 0)
