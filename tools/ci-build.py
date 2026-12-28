#!/usr/bin/env python3
"""Runs a Ninja build and repeats it once when nothing but locked files stopped it (ROBO-061, ADR ROBO-061).

Usage: ci-build.py <build command>...

Now and then a link step on the Windows runner fails because another process holds the file. When every failed step is
such a link step, the command runs once more: Ninja repeats only what is missing. Any other failure ends the build at once.
"""
import re
import subprocess
import sys
import time

LOCKED = ("being used by another process", "Access is denied.")  # the second is a guess at the same cause (ROBO-430)
STATUS = re.compile(r"\[\d+/\d+\] (.*)")  # Ninja's line for a finished step; a failed step's FAILED line follows it
WAIT = 5  # seconds for the other process to let go


def run(command):
    """(exit code, output lines) of `command`, its output passed on as it comes."""
    lines = []
    with subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT) as p:
        for raw in p.stdout:
            sys.stdout.buffer.write(raw)
            sys.stdout.flush()
            lines.append(raw.decode("utf-8", "replace").rstrip("\r\n"))
    return p.returncode, lines


def only_locked_links(lines):
    """True when at least one step failed, and each one is a link step whose output names a locked file."""
    failed, step, in_failed = [], "", False  # failed: [is a link step, names a locked file]
    for line in lines:
        status = STATUS.match(line)
        if status:
            step, in_failed = status.group(1), False
        elif line.startswith("FAILED: "):
            failed.append([step.startswith("Linking "), False])
            step, in_failed = "", True
        elif in_failed and any(message in line for message in LOCKED):
            failed[-1][1] = True
    return bool(failed) and all(link and locked for link, locked in failed)


def main(command):
    code, lines = run(command)
    if code == 0 or not only_locked_links(lines):
        return code
    print("::warning::A link step failed on a file used by another process: running the build once more (ROBO-061)", flush=True)
    time.sleep(WAIT)
    return run(command)[0]


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
