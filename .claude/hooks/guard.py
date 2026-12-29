#!/usr/bin/env python3
"""Claude Code guard hook (ROBO-256, ADR ROBO-256). Reads the hook's JSON on stdin.

Bash: denies the commands in RULES, naming the rule (the list is in ADR ROBO-256). Edit and Write: asks before a
change to a guard file (the GUARDS pattern of tools/merge-risk.py) or to this hook and its settings. Anything else: no
output, so the normal permission flow applies. Fails closed: any error denies the call. Python 3, stdlib only.
After a Bash command (PostToolUse, PostToolUseFailure): names the guard files it changed on stderr (ROBO-257). Exit 10 means
checked and nothing changed; .claude/settings.json turns any other exit into 2, whose stderr Claude Code shows to the agent,
so a command that breaks or empties this file is reported too.
"""
import importlib.util
import json
import os
import re
import subprocess
import sys
import tempfile
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SELF = re.compile(r"^(\.claude/(hooks/|settings\.json$)|tools/merge-risk\.py$)")  # the guard, its wiring and its list: ask too, without changing merge tiers

RULES = [
    ("no --no-verify: hooks are never bypassed (AGENTS.md)", r"\bgit\b.*\s--no-ver\w*\b"),  # review: allow this rule refuses --no-verify
    ("no commit -n: it skips the hooks (AGENTS.md)", r"\bgit\b(\s+-c\s*\S+|\s+-C\s*\S+)*\s+commit\b.*\s-[a-zA-Z]*n[a-zA-Z]*(\s|$)"),
    ("no force push to main (AGENTS.md)", r"\bgit\b.*\bpush\b(?=.*\s(-[a-zA-Z]*f[a-zA-Z]*|--force(-with-lease)?(=\S*)?|\+\S+)(\s|$))(?=.*(\s|:|\+|refs/heads/|[\x22\x27])main(\s|$|[\x22\x27]))"),
    ("no release tags: the owner tags releases (rv2-docs release.md)", r"\bgit\b.*\btag\b(?!.*\s(-l|--list|--contains|--merged|--no-merged|--points-at)\b)(?=.*\s[\x22\x27]?v\d)"),
    ("no push of release tags: the owner pushes them (rv2-docs release.md)", r"\bgit\b.*\bpush\b.*([\s:]refs/tags/v|[\s:][\x22\x27]?v\d+(\.\d+)*([\s\x22\x27]|$)|\s--(tags|follow-tags|mirror)\b)"),
    ("no core.hooksPath override: hooks are never bypassed (AGENTS.md)", r"\bgit\b.*(-c\s*|\bconfig\b(?!.*\s--get\b).*\s)core\.hookspath\b"),
    ("no reading secret files: .env*, ~/.ssh, /etc/rv2-prod.env (AGENTS.md, Agent rules)",
     r"(/etc/rv2-prod\.env|/\.ssh/|(~|\$HOME|\$\{HOME\})/\.ssh\b|(^|[\s/\x22\x27])\.env(?!\.example)(\.[\w-]+)?([\s\x22\x27]|$))"),
    ("no gh auth switch: other projects rely on the active account (AGENTS.md, Agent rules)", r"\bgh\s+auth\s+switch\b"),
    ("no gh secret: secrets are the owner's (AGENTS.md)", r"\bgh\s+secret\b"),
    ("no writes to rulesets: only the owner changes them (AGENTS.md)",
     r"\bgh\s+api\b(?=.*rulesets)(?=.*(\s(-X|--method)[\s=]*(POST|PUT|PATCH|DELETE)\b|\s(-f|-F|--field|--raw-field|--input)\s))"),
]
SPLIT = re.compile(r"&&|\|\||[;|\n]")


def bash_verdict(command):
    """The broken rule's text, or None"""
    for part in SPLIT.split(command):
        part = " " + part.strip()
        for rule, pattern in RULES:
            if re.search(pattern, part, re.I):
                return rule
    return None


def guards():
    """GUARDS of tools/merge-risk.py, loaded per call so a broken file fails closed in main()"""
    spec = importlib.util.spec_from_file_location("merge_risk", os.path.join(ROOT, "tools", "merge-risk.py"))
    risk = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(risk)
    return risk.GUARDS


def checkout(path):
    """The worktree of this repo that holds path, else ROOT (ROBO-446: a session can work in another worktree)"""
    out = subprocess.run(["git", "worktree", "list", "--porcelain"], cwd=ROOT, capture_output=True, check=True).stdout.decode("utf-8", "replace")
    trees = [os.path.realpath(line[len("worktree "):]) for line in out.splitlines() if line.startswith("worktree ")]
    return max((t for t in trees if (os.path.realpath(path) + os.sep).startswith(t + os.sep)), key=len, default=os.path.realpath(ROOT))


def dirty(top):
    """Changed and untracked paths of the checkout top"""
    out = subprocess.run(["git", "--no-optional-locks", "status", "--porcelain", "-z", "--no-renames", "--untracked-files=all"], cwd=top, capture_output=True, check=True).stdout
    return [entry[3:] for entry in out.decode("utf-8", "replace").split("\0") if entry]


def before_file(event):
    """Holds {checkout: dirty()} from before this Bash command. Never deleted: a session can run the hook twice, from the managed and
    the project settings"""
    return os.path.join(tempfile.gettempdir(), f"rv2-guard-{zlib.crc32(ROOT.encode())}-{event['tool_use_id']}.json")


def changed_guards(event):
    """Guard files that are dirty after the command and were not before it"""
    with open(before_file(event), encoding="utf-8") as f:
        before = json.load(f)
    new = [p for top, paths in before.items() if os.path.isdir(top) for p in dirty(top) if p not in paths]
    return [p for p in new if SELF.match(p) or guards().match(p)]


def after_bash(event):
    """Exit code: 10 for nothing changed, else 2"""
    try:
        files = changed_guards(event)
    except Exception as e:
        print(f"ROBO-257 guard: the check for changed guard files failed ({type(e).__name__}: {e}); stop and tell the owner", file=sys.stderr)
        return 2
    if files:
        print(f"ROBO-257 guard: this command changed {', '.join(files)}: guard files; stop and ask the owner to approve the change (REVIEW.md)", file=sys.stderr)
    return 2 if files else 10


def decide(event):
    """(decision, reason) or None"""
    tool, data = event.get("tool_name", ""), event.get("tool_input", {}) or {}
    if tool == "Bash":
        rule = bash_verdict(data.get("command", ""))
        return ("deny", f"ROBO-256 guard: {rule}") if rule else None
    if tool in ("Edit", "Write", "MultiEdit", "NotebookEdit"):
        path = data.get("file_path") or data.get("notebook_path") or ""
        rel = os.path.relpath(os.path.realpath(path), checkout(path)).replace(os.sep, "/")
        if not rel.startswith("../") and (SELF.match(rel) or guards().match(rel)):
            return "ask", f"ROBO-256 guard: {rel} is a guard file; the owner approves changes to it (REVIEW.md)"
    return None


def main():
    try:
        event = json.load(sys.stdin)
        if event.get("hook_event_name", "").startswith("PostToolUse"):
            return after_bash(event)
        verdict = decide(event)
    except Exception as e:  # fail closed: an exit 1 would let the call run
        verdict = ("deny", f"ROBO-256 guard: the hook failed ({type(e).__name__}: {e}); refusing")
    if verdict:
        print(json.dumps({"hookSpecificOutput": {"hookEventName": "PreToolUse", "permissionDecision": verdict[0], "permissionDecisionReason": verdict[1]}}))
    elif event.get("tool_name") == "Bash":
        try:
            with open(before_file(event), "w", encoding="utf-8") as f:
                json.dump({top: dirty(top) for top in (os.path.realpath(ROOT), checkout(event.get("cwd") or ROOT))}, f)
        except Exception as e:  # not a deny: Bash may be needed to repair the checkout, and after_bash reports the missing file
            print(f"ROBO-257 guard: {type(e).__name__}: {e}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
