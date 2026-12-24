#!/usr/bin/env python3
"""Checks the installed vcpkg ports against OSV (PNS-22; CI `osv-vcpkg` workflow, weekly).

Dependabot and OSV can't match `pkg:vcpkg` purls, but each port's vcpkg.spdx.json names its upstream repository and
tag. The tag is resolved to a commit with `git ls-remote` and OSV is queried by commit (its GIT ranges).
A reviewed finding that does not reach a shipped binary goes into tools/osv-ignore.json (port, ids, reason, review_by): it is
printed as ignored and does not fail the run until the review_by date has passed (ADR ROBO-193).
Usage: tools/osv-vcpkg.py <vcpkg_installed dir>   (e.g. build/linux-x64/vcpkg_installed)
Exit 0: no known vulnerability outside the ignore list; 1: vulnerabilities found; 2: a port could not be checked.
Python 3, stdlib only; needs git and network access.
"""
import datetime
import glob
import json
import os
import re
import subprocess
import sys
import urllib.request

IGNORE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "osv-ignore.json")
# Ports built from a release tarball: (file name with the version, upstream repository, its tag for that version)
TARBALLS = [
    (r"/gperf-([\d.]+)\.tar", "https://git.savannah.gnu.org/git/gperf.git", "v%s"),
    (r"/libcap-([\d.]+)\.tar", "https://git.kernel.org/pub/scm/libs/libcap/libcap.git", "libcap-%s"),
    (r"/util-linux-([\d.]+)\.tar", "https://github.com/util-linux/util-linux", "v%s"),
]


def upstream(spdx):
    """(repo URL, ref) of the port's source, or None"""
    for pkg in spdx["packages"]:
        loc = pkg.get("downloadLocation", "")
        m = re.match(r"git\+(https://[^@]+)@(.+)$", loc)
        if m and "Microsoft/vcpkg" not in m.group(1):
            return m.group(1), m.group(2)
        m = re.search(r"sqlite\.org/\d+/sqlite-autoconf-(\d)(\d\d)(\d\d)\d\d\.tar", loc)
        if m:  # sqlite.org tarball: the GitHub mirror tags each release
            return "https://github.com/sqlite/sqlite", "version-%d.%d.%d" % tuple(int(g) for g in m.groups())
        for pattern, repo, tag in TARBALLS:
            m = re.search(pattern, loc)
            if m:
                return repo, tag % m.group(1)
    return None


def commit(repo, ref):
    if re.fullmatch(r"[0-9a-f]{40}", ref):
        return ref
    out = subprocess.run(["git", "ls-remote", repo, "refs/tags/" + ref, "refs/tags/" + ref + "^{}"],
                         capture_output=True, text=True).stdout.split()
    # An annotated tag lists the tag object, then ^{} with the commit: take the last hash
    hashes = [w for w in out if re.fullmatch(r"[0-9a-f]{40}", w)]
    return hashes[-1] if hashes else None


def osv(sha):
    req = urllib.request.Request("https://api.osv.dev/v1/query", data=json.dumps({"commit": sha}).encode(),
                                 headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=60) as r:
        return [v["id"] for v in json.load(r).get("vulns", [])]


def ignored(path, today):
    """{(port, id): entry} of the ignore list; an entry past its review_by date no longer counts"""
    with open(path, encoding="utf-8") as fh:
        entries = json.load(fh)
    out = {}
    for e in entries:
        if not e["reason"].strip():
            sys.exit("%s: %s has no reason" % (path, e["port"]))
        if datetime.date.fromisoformat(e["review_by"]) < today:
            print("%-12s ignore entry expired on %s: review it again" % (e["port"], e["review_by"]))
            continue
        out.update({(e["port"], i): e for i in e["ids"]})
    return out


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    found, unchecked = False, False
    skip = ignored(IGNORE, datetime.date.today())
    ports = {}
    for f in glob.glob(os.path.join(sys.argv[1], "*", "share", "*", "vcpkg.spdx.json")):
        ports.setdefault(os.path.basename(os.path.dirname(f)), f)  # one triplet is enough
    for port in sorted(ports):
        if port.startswith("vcpkg-"):  # vcpkg's own helper ports carry no upstream code
            continue
        with open(ports[port], encoding="utf-8") as fh:
            src = upstream(json.load(fh))
        sha = commit(*src) if src else None
        try:
            vulns = osv(sha) if sha else None
        except OSError as e:  # URLError and HTTPError are OSErrors
            print("%-12s NOT CHECKED (OSV: %s)" % (port, e))
            unchecked = True
            continue
        if vulns is None:
            print("%-12s NOT CHECKED (no upstream commit: %s)" % (port, src))
            unchecked = True
            continue
        new = [v for v in vulns if (port, v) not in skip]
        status = ", ".join(new) or ("ok (%d ignored)" % len(vulns) if vulns else "ok")
        print("%-12s %s@%s %s %s" % (port, src[0], src[1], sha[:12], status))
        for v in vulns:
            if v not in new:
                e = skip[port, v]
                print("%-12s   ignored until %s: %s (%s)" % ("", e["review_by"], v, e["reason"]))
        found = found or bool(new)
    sys.exit(1 if found else 2 if unchecked else 0)


if __name__ == "__main__":
    main()
