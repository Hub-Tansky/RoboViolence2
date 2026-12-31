#!/usr/bin/env python3
"""ROBO-150: `reportui`, which reaches the player's clipboard and mail app, does nothing for a remote admin of a hosting client.

Usage: test_report_remote.py <bv2> <scratch dir>
"""
import os
import socket
import sys
import threading
import time
import urllib.error
import urllib.request

from autotest_client import run_client

exe, scratch = sys.argv[1], sys.argv[2]
PASSWORD = "report-remote-test-password"
with socket.socket() as s:
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
os.makedirs(scratch, exist_ok=True)
script = os.path.join(scratch, "report-remote.txt")
with open(script, "w") as f:
    f.write(f"expect-scene menu\nset zsv_adminPass {PASSWORD}\nset zsv_adminApiPort {port}\nhost Rig\nexpect-scene game\n"
            "expect-console > remote-done\nreportui state\nexpect-console reportui: view 0\n")
answers = {}


def remote():
    for command in ("reportui open", "getvar remote-done"):
        request = urllib.request.Request(f"http://127.0.0.1:{port}/command", data=command.encode(), method="POST",
                                         headers={"Authorization": "Bearer " + PASSWORD})
        deadline = time.monotonic() + 60
        while command not in answers and time.monotonic() < deadline:
            try:
                with urllib.request.urlopen(request, timeout=5) as r:
                    answers[command] = r.read().decode()
            except (urllib.error.URLError, OSError):  # not hosting yet
                time.sleep(0.25)


thread = threading.Thread(target=remote, daemon=True)
thread.start()
returncode, out = run_client(exe, os.path.join(scratch, "report-remote"), script)
thread.join(5)
print(out[-4000:])
print(answers)
if returncode != 0 or "autotest: PASS" not in out or answers.get("reportui open") != "" or "remote-done" not in answers.get("getvar remote-done", ""):
    print(f"FAIL: exit code {returncode}; expected 0, autotest: PASS, no answer to reportui and one to getvar")
    sys.exit(1)
print("ok: a remote admin can't open the report dialog")
