#!/usr/bin/env python3
"""tools/check-review-record.py: tier, protocol hash and every way a ready PR's record can fail."""
import importlib.util
import os
import shutil
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
spec = importlib.util.spec_from_file_location("gate", os.path.join(ROOT, "tools", "check-review-record.py"))
gate = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gate)

HEAD = "a" * 40
PROTOCOL = gate.protocol_line("# skill\n")
CODE = ["game/src/Game.cpp"]
DOCS = ["docs/build/README.md"]
RISKY = ["game/src/netPacket.h"]
MATRIX = "| Criterion | Diff/test evidence | Status |\n|---|---|---|\n| It works | `a.cpp:1`, test_a | pass |\n"


def report(extra="", protocol=PROTOCOL):
    return f"<details><summary>Raw report</summary>\n\n{protocol}\n{extra}\n</details>\n"


def body(standards=None, spec=None, risk="", outcomes="", diff=f"Diff: {'b' * 7}...{HEAD[:7]}",
         source="Spec source: ROBO-181 rv2-docs@cccc123 blob:0123456789ab", head="| Item | ROBO-181 |\n| Allowed paths | `a` |\n"):
    standards = report() if standards is None else standards
    spec = report(MATRIX) if spec is None else spec
    risk_part = f"### Risk\n\n{risk}\n" if risk else ""
    return (f"{head}\n## Review record\n\n{diff}\n{source}\n\n### review.sh\n\npassed\n\n### Standards\n\n{standards}\n"
            f"### Spec\n\n{spec}\n{risk_part}### Outcomes\n\n| # | Axis | Finding | Severity | Outcome |\n|---|---|---|---|---|\n{outcomes}\n"
            "### Fix proof\n\nnone\n\n### Not done / unsure\n\nnone\n")


def row(axis="Standards", finding="x", severity="blocker", outcome="fixed in abc1234"):
    return f"| 1 | {axis} | {finding} | {severity} | {outcome} |\n"


# (case, description, changed paths, text the single problem must contain; None means it passes)
CASES = [
    ("good record", body(), CODE, None),
    ("template comment isn't a record", "| Allowed paths | `a` |\n<!-- add \"## Review record\" -->\n", CODE, "no '## Review record'"),
    ("no Allowed paths row", "## Review record\n", CODE, "Allowed paths row"),
    ("no record", "| Allowed paths | `a` |\n", CODE, "no '## Review record'"),
    ("old two-dot diff", body(diff=f"Diff: bbbbbbb..{HEAD[:7]}"), CODE, "lacks 'Diff"),
    ("stale head", body(diff="Diff: bbbbbbb...ddddddd"), CODE, "review the new commits"),
    ("no spec source", body(source="Spec source: not assessable"), CODE, "lacks 'Spec source"),
    ("uncommitted spec source", body(source="Spec source: ROBO-181 rv2-docs@cccc123 blob:0123456789ab (uncommitted)"), CODE, None),
    ("openboard spec source", body(source="Spec source: ROBO-181 openboard sha256:0123456789ab"), CODE, None),
    ("openboard spec source without a hash", body(source="Spec source: ROBO-181 openboard"), CODE, "lacks 'Spec source"),
    ("openboard spec source isn't the item", body(source="Spec source: ROBO-999 openboard sha256:0123456789ab"), CODE, "Item row"),
    ("spec source isn't the item", body(source="Spec source: ROBO-999 rv2-docs@cccc123 blob:0123456789ab"), CODE, "Item row"),
    ("standards outside details", body(standards=f"{PROTOCOL}\n"), CODE, "'### Standards' needs its raw report"),
    ("two rounds of raw reports", body(standards=report() + report()), CODE, "'### Standards' needs its raw report"),
    ("stale protocol", body(standards=report(protocol="Protocol: rv2-code-review 000000000000")), CODE, "the Standards report lacks"),
    ("no protocol line", body(standards=report(protocol="")), CODE, "the Standards report lacks"),
    ("protocol only in Outcomes", body(standards=report(protocol=""), outcomes=row(finding=PROTOCOL, severity="suggestion", outcome="not taken")), CODE, "the Standards report lacks"),
    ("no fix proof section", body().replace("### Fix proof", "Fix proof"), CODE, "lacks '### Fix proof'"),
    ("outcomes row without 5 columns", body(outcomes="| 1 | x | fixed in abc1234 |\n"), CODE, "needs 5 columns"),
    ("no spec on code", body(spec="none"), CODE, "'### Spec' needs its raw report"),
    ("heading in a raw report isn't a section", body(standards=report("### Outcomes"), spec=report(MATRIX + "### Risk")), CODE, None),
    ("docs tier needs no worker report", body(standards="none", spec="none"), DOCS, None),
    ("docs tier ignores a stale Diff", body(standards="none", spec="none", diff="Diff: bbbbbbb...ddddddd"), DOCS, None),
    ("docs tier needs review.sh", body(standards="none", spec="none").replace("### review.sh", "review.sh"), DOCS, "lacks '### review.sh'"),
    ("docs tier needs Not done", body(standards="none", spec="none").replace("### Not done / unsure", "Not done"), DOCS, "lacks '### Not done / unsure'"),
    ("docs tier needs Allowed paths", body(standards="none", spec="none", head="| Item | ROBO-181 |\n"), DOCS, "Allowed paths row"),
    ("spec not assessable", body(spec=report("no matrix")), CODE, "not assessable"),
    ("spec fail", body(spec=report(MATRIX.replace("pass", "fail"))), CODE, "Spec says 'fail'"),
    ("spec partial alone", body(spec=report(MATRIX.replace("pass", "partial"))), CODE, "partial criterion"),
    ("spec partial confirmed", body(spec=report(MATRIX.replace("pass", "partial")),
                                    outcomes=row("Spec", "It works", "suggestion", "confirmed with owner: later")), CODE, None),
    ("spec partial with owner phrase mid-outcome", body(spec=report(MATRIX.replace("pass", "partial")),
                                                        outcomes=row("Spec", "It works", "suggestion", "not taken, not confirmed with owner: pending")),
     CODE, "partial criterion"),
    ("blocker fixed", body(outcomes=row()), CODE, None),
    ("blocker pending", body(outcomes=row(outcome="pending")), CODE, "blocker without a valid outcome"),
    ("blocker rejected without evidence", body(outcomes=row(outcome="rejected: disagree")), CODE, "blocker without a valid outcome"),
    ("blocker rejected with evidence", body(outcomes=row(outcome="rejected: see game/src/Game.cpp:12")), CODE, None),
    ("suggestion not taken", body(outcomes=row(severity="suggestion", outcome="not taken")), CODE, None),
    ("blocker not taken", body(outcomes=row(outcome="not taken")), CODE, "blocker without a valid outcome"),
    ("suggestion rejected without evidence", body(outcomes=row(severity="suggestion", outcome="rejected: disagree")), CODE, "suggestion without a valid outcome"),
    ("blocker not yet confirmed", body(outcomes=row(outcome="not confirmed with owner yet")), CODE, "blocker without a valid outcome"),
    ("blocker confirmed without a decision", body(outcomes=row(outcome="confirmed with owner")), CODE, "blocker without a valid outcome"),
    ("blocker not fixed", body(outcomes=row(outcome="not fixed in abc1234")), CODE, "blocker without a valid outcome"),
    ("unknown severity", body(outcomes=row(severity="major")), CODE, "severity must be"),
    ("deferred without item", body(outcomes=row(severity="suggestion", outcome="not taken, deferred")), CODE, "deferred finding"),
    ("deferred with item", body(outcomes=row(severity="suggestion", outcome="deferred → ROBO-123")), CODE, None),
    ("report blocker dropped from outcomes", body(standards=report("## Blockers\n1. `a.cpp:1` bad\n")), CODE, "has 1 blockers but Outcomes lists 0"),
    ("report blocker downgraded", body(standards=report("## Blockers\n1. `a.cpp:1` bad\n"),
                                       outcomes=row(severity="suggestion", outcome="not taken")), CODE, "has 1 blockers but Outcomes lists 0"),
    ("report blocker listed", body(standards=report("## Blockers\n1. `a.cpp:1` bad\n"), outcomes=row()), CODE, None),
    ("report suggestion dropped from outcomes", body(standards=report("## Blockers\nnone\n## Suggestions\n1. y\n")), CODE, "has 1 suggestions but Outcomes lists 0"),
    ("report suggestion listed", body(standards=report("## Suggestions\n1. y\n"), outcomes=row(severity="suggestion", outcome="not taken")), CODE, None),
    ("owner-requested Risk needs its report", body(risk="none"), CODE, "'### Risk' needs its raw report"),
]

failed = 0
for name, text, changed, expected in CASES:
    problems = gate.check_record(text, changed, HEAD, PROTOCOL)
    good = not problems if expected is None else len(problems) == 1 and expected in problems[0]
    if not good:
        failed += 1
        print(f"FAIL {name}: {problems}")

# ROBO-350: merge tier HIGH needs a Risk report in every review tier; in the docs tier it is the only report.
for name, text, changed, high, expected in [
    ("HIGH code without Risk", body(), CODE, True, "'### Risk' needs its raw report"),
    ("HIGH code with Risk", body(risk=report()), CODE, True, None),
    ("MEDIUM code without Risk", body(), CODE, False, None),
    ("HIGH docs without Risk", body(standards="none", spec="none"), DOCS, True, "'### Risk' needs its raw report"),
    ("HIGH docs with Risk only", body(standards="none", spec="none", risk=report(), source=""), DOCS, True, None),
    ("HIGH docs, Risk blocker not in Outcomes", body(standards="none", spec="none", risk=report("## Blockers\n1. `a.md:1` bad\n")), DOCS, True,
     "the Risk report has 1 blockers"),
]:
    problems = gate.check_record(text, changed, HEAD, PROTOCOL, high=high)
    good = not problems if expected is None else len(problems) == 1 and expected in problems[0]
    if not good:
        failed += 1
        print(f"FAIL {name}: {problems}")

# ROBO-224: a moved head passes when the diff's patch-id is the recorded one; `post-deploy` needs the tagged criterion.
PID, OTHER_PID = "1" * 40, "2" * 40
MOVED = f"Diff: {'b' * 7}...ddddddd\nPatch-id: {PID}"
POST = "| Criterion | Diff/test evidence | Status |\n|---|---|---|\n| (post-deploy) Players see it on prod | `a.cpp:1` | post-deploy |\n"
PID_CASES = [
    ("merge-only head change, same patch-id", body(diff=MOVED), PID, None),
    ("code change after the record", body(diff=MOVED), OTHER_PID, "Patch-id changed"),
    ("moved head, record without Patch-id", body(diff="Diff: bbbbbbb...ddddddd"), PID, "Patch-id changed"),
    ("moved head, git failed", body(diff=MOVED), None, "Patch-id changed"),
    ("moved head, short Patch-id", body(diff=f"Diff: {'b' * 7}...ddddddd\nPatch-id: {PID[:12]}"), PID, "Patch-id changed"),
    ("post-deploy with the tag", body(spec=report(POST)), None, None),
    ("post-deploy without the tag", body(spec=report(POST.replace("(post-deploy) ", ""))), None, "needs a criterion starting '(post-deploy)'"),
    ("post-deploy tag not at the start", body(spec=report(POST.replace("(post-deploy) Players", "Players (post-deploy)"))), None, "needs a criterion starting"),
]
for name, text, current, expected in PID_CASES:
    problems = gate.check_record(text, CODE, HEAD, PROTOCOL, current)
    good = not problems if expected is None else len(problems) == 1 and expected in problems[0]
    if not good:
        failed += 1
        print(f"FAIL {name}: {problems}")

TIERS = [
    (["docs/a.md", "README.md"], "docs"),
    (["docs/img.png"], "docs"),
    (["engine/dko/README.md"], "docs"),
    (["docs/a.md", "game/src/a.cpp"], "code"),
    (["REVIEW.md"], "code"),
    (["AGENTS.md"], "code"),
    (["CLAUDE.md"], "code"),
    ([".claude/skills/x/SKILL.md"], "code"),
    ([".github/pull_request_template.md"], "code"),
    (["docs/agents/domain.md"], "code"),
    ([], "code"),
]
for changed, expected in TIERS:
    if gate.review_tier(changed) != expected:
        failed += 1
        print(f"FAIL tier {changed}: expected {expected}")

for path, expected in [("game/src/ServerRecv.cpp", True), ("engine/credentials/src/Credentials.cpp", True), ("game/src/Server.cpp", False)]:
    if gate.risk_required([path]) != expected:
        failed += 1
        print(f"FAIL risk {path}: expected {expected}")

MED = "Tier: MEDIUM (game/src/Game.cpp)"
for name, text, line, expected in [
    ("LOW needs no brief", "", "Tier: LOW (docs only)", None),
    ("MEDIUM without brief", "## How\n", MED, "needs '## Owner brief'"),
    ("MEDIUM with brief", f"## Owner brief\n{MED}\nPlayer sees: x\n## How\n", MED, None),
    ("brief with another tier", "## Owner brief\nTier: LOW (docs only)\n## How\n", MED, "Tier line must be"),
    ("tier line outside the brief", f"## Owner brief\nPlayer sees: x\n## How\n{MED}\n", MED, "Tier line must be"),
    ("HIGH without brief", "", "Tier: HIGH (tools/review.sh)", "needs '## Owner brief'"),
]:
    got = gate.check_owner_brief(text, line)
    if (expected is None and got) or (expected is not None and not (len(got) == 1 and expected in got[0])):
        failed += 1
        print(f"FAIL owner brief {name}: {got}")

a = gate.protocol_line("x\nProtocol: rv2-code-review old\nProtocol: template\ny\n")
if a != gate.protocol_line("x\nProtocol: rv2-code-review new\nProtocol: template\ny\n") or a == gate.protocol_line("x\nProtocol: old\nProtocol: changed\ny\n"):
    failed += 1
    print("FAIL protocol hash: must ignore only its own line")


def git(cwd, *args):
    subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@example.invalid", *args], cwd=cwd, check=True, capture_output=True)


def run_script(cwd, base, draft, bot, head=HEAD, text=""):
    env = dict(os.environ, REVIEW_BASE=base, REVIEW_HEAD=head, REVIEW_BODY=text, REVIEW_DRAFT=draft, REVIEW_BOT=bot)
    script = os.path.join(ROOT, "tools", "check-review-record.py")
    return subprocess.run([sys.executable, "-B", script], cwd=cwd, env=env, capture_output=True, text=True)


# The command line: draft and bot skip the record, a stale Protocol line always fails, the tier comes from the diff.
repo = tempfile.mkdtemp()
try:
    skill_path = os.path.join(repo, *gate.SKILL.split("/"))
    os.makedirs(os.path.dirname(skill_path))
    with open(skill_path, "w", encoding="utf-8", newline="\n") as f:
        f.write(gate.protocol_line("# skill\n") + "\n# skill\n")
    git(repo, "init", "-q")
    git(repo, "add", "-A")
    git(repo, "commit", "-q", "-m", "base")
    base = subprocess.run(["git", "rev-parse", "HEAD"], cwd=repo, capture_output=True, text=True, check=True).stdout.strip()
    os.makedirs(os.path.join(repo, "docs"))
    with open(os.path.join(repo, "docs", "a.md"), "w", encoding="utf-8") as f:
        f.write("a\n")
    git(repo, "add", "-A")
    git(repo, "commit", "-q", "-m", "docs")

    for draft, bot, code, expected in [("true", "false", 0, "review tier: docs"), ("false", "true", 0, "review tier: docs"),
                                       ("false", "false", 1, "Allowed paths row")]:
        result = run_script(repo, base, draft, bot)
        if result.returncode != code or expected not in result.stdout:
            failed += 1
            print(f"FAIL script draft={draft} bot={bot}: {result.returncode} {result.stdout} {result.stderr}")

    # A non-ASCII path is read unquoted, so docs stay in the docs tier (ROBO-370).
    with open(os.path.join(repo, "docs", "\u00e9.md"), "w", encoding="utf-8") as f:
        f.write("a\n")
    git(repo, "add", "-A")
    git(repo, "commit", "-q", "-m", "non-ASCII name")
    result = run_script(repo, base, "true", "false")
    if "review tier: docs" not in result.stdout:
        failed += 1
        print(f"FAIL script non-ASCII docs path: {result.stdout} {result.stderr}")

    # The script passes merge-risk.py's tier on: a guard file is HIGH, other tooling is LOW (ROBO-350).
    docs_commit = subprocess.run(["git", "rev-parse", "HEAD"], cwd=repo, capture_output=True, text=True, check=True).stdout.strip()
    os.makedirs(os.path.join(repo, "tools"))
    for path, risk_text, missing in [("tools/x.py", "", False), ("tools/check-x.py", "", True), ("tools/check-x.py", report(), False)]:
        with open(os.path.join(repo, path), "w", encoding="utf-8") as f:
            f.write(f"# {risk_text}\n")
        git(repo, "add", "-A")
        git(repo, "commit", "-q", "-m", path)
        head = subprocess.run(["git", "rev-parse", "HEAD"], cwd=repo, capture_output=True, text=True, check=True).stdout.strip()
        result = run_script(repo, base, "false", "false", head, body(risk=risk_text))
        if ("'### Risk' needs its raw report" in result.stdout) != missing or result.stderr:
            failed += 1
            print(f"FAIL script {path}, Risk report {bool(risk_text)}: {result.stdout} {result.stderr}")
    git(repo, "checkout", "-q", docs_commit)

    # patch_id(): a merge from main that leaves the PR's change alone keeps it; a new change to the PR alters it.
    def rev(ref):
        return subprocess.run(["git", "rev-parse", ref], cwd=repo, capture_output=True, text=True, check=True).stdout.strip()
    def commit(path, text, msg):
        with open(os.path.join(repo, path), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        git(repo, "add", "-A")
        git(repo, "commit", "-q", "-m", msg)
    pr = rev("HEAD")
    git(repo, "checkout", "-q", "-b", "main2", base)
    commit("other.txt", "main moved on\n", "main")
    main2 = rev("HEAD")
    git(repo, "checkout", "-q", pr)
    git(repo, "merge", "-q", "--no-edit", main2)
    merged = rev("HEAD")
    recorded = gate.patch_id(base, pr, cwd=repo)
    if not recorded or gate.patch_id(main2, merged, cwd=repo) != recorded:
        failed += 1
        print(f"FAIL patch-id: a merge from main changed it ({recorded})")
    commit("docs/a.md", "a\nb\n", "change")
    if gate.patch_id(main2, rev("HEAD"), cwd=repo) == recorded:
        failed += 1
        print("FAIL patch-id: a new change to the PR kept it")
    git(repo, "config", "diff.noprefix", "true")  # a Mac setting must not change the id CI computes
    if gate.patch_id(base, pr, cwd=repo) != recorded:
        failed += 1
        print("FAIL patch-id: diff.noprefix changed it")
    git(repo, "config", "--unset", "diff.noprefix")
    reindent = rev("HEAD")
    commit("docs/a.md", "a\n  b\n", "indent only")
    if gate.patch_id(main2, rev("HEAD"), cwd=repo) == gate.patch_id(main2, reindent, cwd=repo):
        failed += 1
        print("FAIL patch-id: an indentation-only change kept it")
    if gate.patch_id(base, "0" * 40, cwd=repo) is not None:
        failed += 1
        print("FAIL patch-id: an unknown head must give None")

    with open(skill_path, "a", encoding="utf-8", newline="\n") as f:
        f.write("edited\n")
    result = run_script(repo, base, "true", "false")
    if result.returncode != 1 or "Protocol line is stale" not in result.stdout:
        failed += 1
        print(f"FAIL script stale skill: {result.returncode} {result.stdout} {result.stderr}")
finally:
    shutil.rmtree(repo, ignore_errors=True)

# tools/review.sh passes the PR's head and bot flag to the script. Other checks can fail here, so read only the gate's lines.
if os.name != "nt" and os.path.exists(os.path.join(ROOT, ".git")):
    sentinel = "f" * 40
    def run_review(bot):
        env = dict(os.environ, REVIEW_PR_BODY=body(), REVIEW_PR_DRAFT="false", REVIEW_PR_HEAD=sentinel, REVIEW_PR_BOT=bot)
        return subprocess.run(["bash", os.path.join(ROOT, "tools", "review.sh"), "--base", "HEAD"],
                              cwd=ROOT, env=env, capture_output=True, text=True).stdout
    if f"the PR head is {sentinel}" not in run_review("false"):
        failed += 1
        print("FAIL review.sh: REVIEW_PR_HEAD must reach the head check")
    if "review gate:" in run_review("true"):
        failed += 1
        print("FAIL review.sh: REVIEW_PR_BOT must skip the record checks")

    # The dirty-tree NOTE, in a clone so this checkout stays clean.
    clone = tempfile.mkdtemp()
    try:
        git(clone, "clone", "-q", ROOT, ".")
        def dirty_note():
            return "working tree is dirty" in subprocess.run(["bash", "tools/review.sh", "--base", "HEAD", "--scope", os.devnull],
                                                             cwd=clone, capture_output=True, text=True).stdout
        clean = dirty_note()
        with open(os.path.join(clone, "untracked.txt"), "w", encoding="utf-8") as f:
            f.write("x\n")
        if clean or not dirty_note():
            failed += 1
            print("FAIL review.sh: the dirty-tree NOTE must show only on a dirty tree")
    finally:
        shutil.rmtree(clone, ignore_errors=True)

print("review record: FAILED" if failed else "review record: ok")
sys.exit(1 if failed else 0)
