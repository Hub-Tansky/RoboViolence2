#!/usr/bin/env python3
"""Phase C step 4: tools/osv-vcpkg.py finds each port's upstream repository and tag and applies the ignore list (offline; no git, no OSV).

Usage: test_osv_vcpkg.py <scratch dir>
"""
import contextlib
import datetime
import importlib.util
import io
import json
import os
import sys
import urllib.error

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
spec = importlib.util.spec_from_file_location("osv_vcpkg", os.path.join(ROOT, "tools", "osv-vcpkg.py"))
osv_vcpkg = importlib.util.module_from_spec(spec)
spec.loader.exec_module(osv_vcpkg)

VCPKG = {"downloadLocation": "git+https://github.com/Microsoft/vcpkg@6bdd4c7007d6ef38cfd0de4a6a4c21556cbb3ac5"}
SHA = "f75e8d1cad7d90d72ef7a4661f1b994ef78b4e31"
# (case, SPDX packages, expected upstream)
CASES = [
    ("GitHub tag", [VCPKG, {"downloadLocation": "git+https://github.com/libsdl-org/SDL@release-3.4.16"}],
     ("https://github.com/libsdl-org/SDL", "release-3.4.16")),
    ("GitHub commit", [VCPKG, {"downloadLocation": "git+https://github.com/nothings/stb@" + SHA}],
     ("https://github.com/nothings/stb", SHA)),
    ("sqlite tarball", [VCPKG, {"downloadLocation": "https://sqlite.org/2026/sqlite-autoconf-3530400.tar.gz"}],
     ("https://github.com/sqlite/sqlite", "version-3.53.4")),
    ("GitLab tag", [VCPKG, {"downloadLocation": "git+https://gitlab.freedesktop.org/dbus/dbus@dbus-1.16.4"}],
     ("https://gitlab.freedesktop.org/dbus/dbus", "dbus-1.16.4")),
    ("gperf tarball", [VCPKG, {"downloadLocation": "https://ftpmirror.gnu.org/gnu/gperf/gperf-3.3.tar.gz"}],
     ("https://git.savannah.gnu.org/git/gperf.git", "v3.3")),
    ("libcap tarball", [VCPKG, {"downloadLocation": "https://www.kernel.org/pub/linux/libs/security/linux-privs/libcap2/libcap-2.78.tar.xz"}],
     ("https://git.kernel.org/pub/scm/libs/libcap/libcap.git", "libcap-2.78")),
    ("util-linux tarball", [VCPKG, {"downloadLocation": "https://mirrors.edge.kernel.org/pub/linux/utils/util-linux/v2.42/util-linux-2.42.4.tar.xz"}],
     ("https://github.com/util-linux/util-linux", "v2.42.4")),
    ("vcpkg only", [VCPKG], None),
]

failures = 0
for name, packages, want in CASES:
    got = osv_vcpkg.upstream({"packages": packages})
    if got != want:
        print("FAIL %s: %r, want %r" % (name, got, want))
        failures += 1
if osv_vcpkg.commit("https://example.invalid/x", SHA) != SHA:
    print("FAIL a commit ref is used as is")
    failures += 1
# main(): helper ports skipped; an OSV failure means "not checked" (exit 2), not "vulnerable" (exit 1)
tree = os.path.join(sys.argv[1], "osv-vcpkg") if len(sys.argv) > 1 else None
if tree:
    for port, loc in [("stb", "git+https://github.com/nothings/stb@" + SHA), ("vcpkg-cmake", "")]:
        os.makedirs(os.path.join(tree, "x64-linux", "share", port), exist_ok=True)
        with open(os.path.join(tree, "x64-linux", "share", port, "vcpkg.spdx.json"), "w") as fh:
            json.dump({"packages": [{"downloadLocation": loc}]}, fh)
    def unreachable(sha):
        raise urllib.error.URLError("offline")

    def run(osv, ignore):
        """(exit code, output) of main() with this OSV answer and ignore list"""
        osv_vcpkg.osv = osv
        osv_vcpkg.IGNORE = os.path.join(tree, "ignore.json")
        with open(osv_vcpkg.IGNORE, "w") as fh:
            json.dump(ignore, fh)
        sys.argv = ["osv-vcpkg.py", tree]
        out = io.StringIO()
        try:
            with contextlib.redirect_stdout(out):
                osv_vcpkg.main()
            return 0, out.getvalue()
        except SystemExit as e:
            return e.code, out.getvalue()

    today = datetime.date.today()
    entry = {"port": "stb", "ids": ["CVE-1"], "reason": "not compiled", "review_by": today.isoformat()}
    expired = dict(entry, review_by=(today - datetime.timedelta(days=1)).isoformat())
    for name, osv, ignore, want, text in [
        ("OSV unreachable", unreachable, [], 2, "NOT CHECKED"),
        ("finding", lambda sha: ["CVE-1"], [], 1, "CVE-1"),
        ("ignored finding is still printed", lambda sha: ["CVE-1"], [entry], 0, "CVE-1 (not compiled)"),
        ("ignored findings are counted", lambda sha: ["CVE-1"], [entry], 0, "ok (1 ignored)"),
        ("new finding next to an ignored one", lambda sha: ["CVE-1", "CVE-2"], [entry], 1, " CVE-2\n"),
        ("entry of another port", lambda sha: ["CVE-1"], [dict(entry, port="expat")], 1, "CVE-1"),
        ("expired entry", lambda sha: ["CVE-1"], [expired], 1, "expired"),
    ]:
        code, out = run(osv, ignore)
        if code != want or text not in out:
            print("FAIL %s: exit %r, want %r with %r in:\n%s" % (name, code, want, text, out))
            failures += 1

# The committed list parses, with a reason and a valid date in every entry
osv_vcpkg.ignored(os.path.join(ROOT, "tools", "osv-ignore.json"), datetime.date.min)

if not failures:
    print("ok: osv-vcpkg")
sys.exit(1 if failures else 0)
