#!/usr/bin/env bash
# CI (build.yml package-check, .github/actions/package-smoke): the server and the master start from an extracted
# package. The server quits cleanly after "Server Created on port 3333"; the master listens on 10207.
# Usage: tools/package-start-check.sh <package folder>
set -euo pipefail
cd "$1"
export MSYS_NO_PATHCONV=1  # Git Bash would turn cmd's /c and taskkill's /F into paths
export BV2_PREF_DIR="$RUNNER_TEMP/pref-server"
if [ "$RUNNER_OS" = Windows ]; then
  printf 'quit\n' | cmd /c run-server.cmd > server.log 2>&1  # pipefail: the server's exit code counts
  cmd /c run-master.cmd &   # $! would be cmd's pid, not bv2master's: stopped by name below
else
  printf 'quit\n' | ./run-server.sh > server.log 2>&1
  ./run-master.sh & pid=$!
fi
cat server.log
grep "Server Created on port 3333" server.log           # printed after data root, launch script, map and network init
for _ in $(seq 1 20); do (exec 3<>/dev/tcp/127.0.0.1/10207) 2>/dev/null && break; sleep 0.5; done
(exec 3<>/dev/tcp/127.0.0.1/10207)                      # master listens on 10207
if [ "$RUNNER_OS" = Windows ]; then taskkill /F /IM bv2master.exe; else kill "$pid"; fi
