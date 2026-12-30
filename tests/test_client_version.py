"""The client binary, and on macOS its bundle's Info.plist, carry the release version the build was given (ADR 0046).

Usage: test_client_version.py <bv2 binary> <version text>
Python 3, stdlib only.
"""
import pathlib
import plistlib
import re
import sys

binary, version = sys.argv[1], sys.argv[2]
folder = pathlib.Path(binary).parent
if folder.name == "MacOS":  # roboviolence.app/Contents/MacOS/roboviolence
    plist = folder.parent / "Info.plist"
    shown = plistlib.loads(plist.read_bytes())["CFBundleShortVersionString"]
    if shown != version:
        print(f"FAIL: {plist} shows {shown!r}, not {version!r}")
        sys.exit(1)
# g_releaseVersion is a NUL-terminated array. The byte before it may belong to the array the linker put
# in front (the app icon PNG on Linux, v0.0.8 tag run), so require only that it is not a digit or a dot:
# a bare suffix match would hit "127.0.0.1".
if re.search(rb"(?<![0-9.])" + re.escape(version.encode()) + rb"\0", open(binary, "rb").read()):
    print("ok: client_version")
    sys.exit(0)
print(f"FAIL: {binary} does not contain {version!r}")
sys.exit(1)
