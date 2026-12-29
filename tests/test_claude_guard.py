#!/usr/bin/env python3
""".claude/hooks/guard.py (ROBO-256): each denied command with its rule named, commands that stay allowed, the guard-file
ask on Edit and Write, the hook's JSON output, and .githooks/commit-msg (ADR ROBO-256)."""
import importlib.util
import json
import os
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GUARD = os.path.join(ROOT, ".claude", "hooks", "guard.py")
spec = importlib.util.spec_from_file_location("guard", GUARD)
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)
failures = 0


def check(name, cond, detail=""):
    global failures
    if not cond:
        print(f"FAIL {name} {detail}")
        failures += 1


DENY = [
    ("git commit --no-verify -m x", "--no-verify"),  # review: allow test of the rule that refuses it
    ("git push --no-verify origin claude/x", "--no-verify"),  # review: allow test of the rule that refuses it
    ("git commit -n -m x", "commit -n"),
    ("git commit --no-verif -m x", "hooks are never bypassed"),
    ("git -c core.hooksPath=/dev/null commit -m x", "core.hooksPath"),
    ("git push -uf origin main", "force push"),
    ("git push --force origin 'main'", "force push"),
    ("git config core.hooksPath /dev/null", "core.hooksPath"),
    ("cat /home/user/.ssh/id_ed25519", "secret files"),
    ("git tag -m rel v1.2.0", "release tags"),
    ("git tag 'v1.2.0'", "release tags"),
    ("git push origin 'v1.2.0'", "push of release tags"),
    ("cat .env", "secret files"),
    ("grep -r key ~/.ssh/", "secret files"),
    ("cat /etc/rv2-prod.env", "secret files"),
    ("cat config/.env.local", "secret files"),
    ("git commit -an -m x", "commit -n"),
    ("git push --force origin main", "force push"),
    ("git push -f origin HEAD:refs/heads/main", "force push"),
    ("git push -f origin HEAD:main", "force push"),
    ("git push --force-with-lease origin HEAD:main", "force push"),
    ("git push origin +HEAD:main", "force push"),
    ("cd repo && GH_TOKEN=$(gh auth token) git -c x=y push -f origin main", "force push"),
    ("git tag v0.1.0", "release tags"),
    ("git tag -a v0.1.0 -m 'r'", "release tags"),
    ("git push origin v0.1.0", "push of release tags"),
    ("git push origin refs/tags/v0.1.0", "push of release tags"),
    ("git push --tags", "push of release tags"),
    ("git push --follow-tags origin claude/x", "push of release tags"),
    ("git push --mirror origin", "push of release tags"),
    ("git push origin :refs/tags/v0.1.0", "push of release tags"),
    ("bash -c \"git push -f origin main\"", "force push"),
    ("gh api repos/Hub-Tansky/RoboViolence2/rulesets --method=POST", "rulesets"),
    ("gh auth switch --user patpi", "gh auth switch"),
    ("gh secret set NTFY_TOPIC", "gh secret"),
    ("echo x | gh secret list", "gh secret"),
    ("gh api -X PUT repos/Hub-Tansky/RoboViolence2/rulesets/24412532 --input r.json", "rulesets"),
    ("gh api repos/Hub-Tansky/RoboViolence2/rulesets -f name=x", "rulesets"),
    ("gh api --method DELETE repos/Hub-Tansky/RoboViolence2/rulesets/1", "rulesets"),
]
ALLOW = [
    "git push -u origin claude/wp-16-hooks",
    "git push -f origin claude/wp-16-hooks",
    "git push origin main",
    "git commit -m 'fix: x'",
    "git tag -l",
    "cat config/.env.example",
    "git log --grep=commit -n 5",
    "git config --get core.hooksPath",
    "ls .envrc-docs",
    "git tag --list v1*",
    "git tag --contains v0.1.0",
    "git push origin v2-branch",
    "git push -n origin claude/x",
    "git commit -m 'fix: n'",
    "git log --tags --oneline",
    "gh api repos/Hub-Tansky/RoboViolence2/rulesets/24412532 --jq '.rules'",
    "gh auth token --user Hub-Tansky",
    "gh pr view 5",
    "ls main",
]
for command, rule in DENY:
    got = guard.decide({"tool_name": "Bash", "tool_input": {"command": command}})
    check(f"deny {command}", got and got[0] == "deny" and rule in got[1] and got[1].startswith("ROBO-256 guard: "), got)
for command in ALLOW:
    got = guard.decide({"tool_name": "Bash", "tool_input": {"command": command}})
    check(f"allow {command}", got is None, got)

for path, ask in [(".github/workflows/build.yml", True), (".githooks/commit-msg", True), ("REVIEW.md", True), ("tools/review.sh", True),
                  (".claude/hooks/guard.py", True), (".claude/settings.json", True), (".claude/skills/rv2-code-review/SKILL.md", False), ("game/src/Game.cpp", False), ("tools/merge-risk.py", True), ("docs/build/README.md", False), ("../rv2-docs/REVIEW.md", False)]:
    for tool in ("Edit", "Write"):
        got = guard.decide({"tool_name": tool, "tool_input": {"file_path": os.path.join(ROOT, path)}})
        check(f"{tool} {path}", (got is not None and got[0] == "ask" and path in got[1]) if ask else got is None, got)
check("relative path", guard.decide({"tool_name": "Edit", "tool_input": {"file_path": "/nowhere/REVIEW.md"}}) is None)
check("other tool", guard.decide({"tool_name": "Read", "tool_input": {"file_path": os.path.join(ROOT, "REVIEW.md")}}) is None)

for event, want in [({"tool_name": "Bash", "tool_input": {"command": "gh secret list"}}, "deny"), ({"tool_name": "Bash", "tool_input": {"command": "ls"}}, None)]:
    r = subprocess.run([sys.executable, "-B", GUARD], input=json.dumps(event), capture_output=True, text=True)
    out = json.loads(r.stdout)["hookSpecificOutput"] if r.stdout.strip() else None
    check(f"cli {want}", r.returncode == 0 and (out["permissionDecision"] == want and out["hookEventName"] == "PreToolUse" if want else out is None), (r.stdout, r.stderr))

r = subprocess.run([sys.executable, "-B", GUARD], input="not json", capture_output=True, text=True)
check("bad input fails closed", r.returncode == 0 and json.loads(r.stdout)["hookSpecificOutput"]["permissionDecision"] == "deny", (r.stdout, r.stderr))

# A broken tools/merge-risk.py fails closed too
import shutil
with tempfile.TemporaryDirectory() as tmp:
    os.makedirs(os.path.join(tmp, ".claude", "hooks"))
    os.makedirs(os.path.join(tmp, "tools"))
    shutil.copy(GUARD, os.path.join(tmp, ".claude", "hooks", "guard.py"))
    open(os.path.join(tmp, "tools", "merge-risk.py"), "w").write("GUARDS = (\n")
    for event in [{"tool_name": "Bash", "tool_input": {"command": "git push -f origin main"}}, {"tool_name": "Edit", "tool_input": {"file_path": os.path.join(tmp, "REVIEW.md")}}]:
        r = subprocess.run([sys.executable, "-B", os.path.join(tmp, ".claude", "hooks", "guard.py")], input=json.dumps(event), capture_output=True, text=True)
        check(f"broken merge-risk.py fails closed: {event['tool_name']}", r.returncode == 0 and r.stdout.strip() and json.loads(r.stdout)["hookSpecificOutput"]["permissionDecision"] == "deny", (r.stdout, r.stderr[-300:]))

# ROBO-257: guard files changed through Bash, in a small repository with the real guard.py and merge-risk.py
with tempfile.TemporaryDirectory() as tmp:
    SETTINGS = json.load(open(os.path.join(ROOT, ".claude", "settings.json")))
    for path in (".claude/hooks/guard.py", "tools/merge-risk.py"):
        os.makedirs(os.path.dirname(os.path.join(tmp, path)), exist_ok=True)
        shutil.copy(os.path.join(ROOT, path), os.path.join(tmp, path))
    os.makedirs(os.path.join(tmp, "game", "src"))
    for path in ("REVIEW.md", "game/src/a.cpp"):
        open(os.path.join(tmp, path), "w").write("a\n")
    git = ["git", "-c", "user.name=t", "-c", "user.email=t@example.invalid", "-c", "commit.gpgsign=false", "-c", "core.hooksPath="]
    for args in (["init", "-q"], ["add", "-A"], ["commit", "-q", "-m", "base"]):
        subprocess.run(git + args, cwd=tmp, check=True, capture_output=True)

    tree = os.path.join(tmp, ".claude", "worktrees", "w")  # another worktree of the repository (ROBO-446)
    subprocess.run(git + ["worktree", "add", "-q", "--detach", tree], cwd=tmp, check=True, capture_output=True)
    for path, ask in [("REVIEW.md", True), (".claude/hooks/guard.py", True), ("game/src/a.cpp", False)]:
        r = subprocess.run([sys.executable, "-B", os.path.join(tmp, ".claude", "hooks", "guard.py")], input=json.dumps({"tool_name": "Edit", "tool_input": {"file_path": os.path.join(tree, path)}}), capture_output=True, text=True)
        check(f"Edit {path} in another worktree", ('"ask"' in r.stdout and f"{path} is a guard file" in r.stdout) if ask else r.stdout == "", (r.stdout, r.stderr))

    def bash(change, post="PostToolUse", cwd=tmp):
        """The hook's (exit code, stderr) after a command that writes `change` = (path, text) in cwd"""
        def hook(event):
            data = {"hook_event_name": event, "tool_name": "Bash", "tool_use_id": f"test-{os.getpid()}", "tool_input": {"command": "x"}, "cwd": cwd}
            command = SETTINGS["hooks"][event][0]["hooks"][0]["command"].replace("python3", f'"{sys.executable}" -B'.replace(os.sep, "/"))
            return subprocess.run(["sh", "-c", command], env=dict(os.environ, CLAUDE_PROJECT_DIR=tmp), input=json.dumps(data), capture_output=True, text=True)
        before = hook("PreToolUse")
        check("nothing said before the command", (before.returncode, before.stdout, before.stderr) == (0, "", ""), before)
        open(os.path.join(cwd, change[0]), "w").write(change[1])
        after = hook(post)
        check("the hook registered twice says the same", hook(post).stderr == after.stderr)
        return after.returncode, after.stderr

    got = bash(("REVIEW.md", "b\n"), cwd=tree)
    check("Bash: guard file in another worktree", got[0] == 2 and "changed REVIEW.md" in got[1], got)
    got = bash(("game/src/a.cpp", "b\n"), cwd=tree)
    check("Bash: game file in another worktree", got == (0, ""), got)
    for name, change, post, code, text in [
        ("game file", ("game/src/a.cpp", "b\n"), "PostToolUse", 0, ""),
        ("guard file", ("REVIEW.md", "b\n"), "PostToolUse", 2, "changed REVIEW.md: guard files; stop and ask the owner"),
        ("guard file already changed before", ("REVIEW.md", "c\n"), "PostToolUse", 0, ""),
        ("guard file, command failed", (".claude/settings.json", "{}"), "PostToolUseFailure", 2, "changed .claude/settings.json"),
        ("merge-risk.py", ("tools/merge-risk.py", "GUARDS = (\n"), "PostToolUse", 2, "changed tools/merge-risk.py"),
        ("broken merge-risk.py", ("game/src/b.cpp", "b\n"), "PostToolUse", 2, "check for changed guard files failed (SyntaxError"),
        ("emptied guard.py", (".claude/hooks/guard.py", ""), "PostToolUse", 2, "no clean result from guard.py"),
    ]:
        got = bash(change, post)
        check(f"Bash: {name}", got[0] == code and (text in got[1] if text else got[1] == ""), got)

# .githooks/commit-msg: Claude trailers refused, other trailers kept
hook = os.path.join(ROOT, ".githooks", "commit-msg")
with tempfile.TemporaryDirectory() as tmp:
    msg = os.path.join(tmp, "msg")
    for text, ok in [("fix: x\n\nCo-Authored-By: Claude Opus <noreply@anthropic.com>\n", False), ("fix: x\n\nclaude-session: https://x\n", False),
                     ("fix: x\n\nCo-Authored-By: Alice <a@b>\n", True), ("fix: talk about Claude-Session: lines\n", True)]:
        open(msg, "w").write(text)
        r = subprocess.run(["sh", hook, msg], capture_output=True, text=True)
        check(f"commit-msg {text!r}", (r.returncode == 0) == ok, (r.returncode, r.stderr))

print("ok" if failures == 0 else f"{failures} failed")
sys.exit(1 if failures else 0)
