# ROBO-379: Use the system libsodium when vcpkg's package is missing

- Status: Accepted
- Date: 2026-12-24
- Affects: `cmake/RV2Sodium.cmake`; ROBO-379, ROBO-052 (Flathub); amends [ADR 0014](0014-libsodium-hmac-for-credentials.md)

## Context
- Flathub builds from listed sources with no network and no vcpkg. Libsodium itself ships no CMake package; `unofficial-sodium` is vcpkg's own name.
- Cloud builds without vcpkg needed a hand-written `unofficial-sodium` stand-in.

## Decision
- CMake asks for vcpkg's package first and falls back to `sodium.h` and the library on the system. A status line names the library the fallback took.
- Preset builds, so every package on GitHub Releases, keep vcpkg's static libsodium.

## Consequences
- A build without vcpkg usually links libsodium as a shared library, and its version is the distribution's.
- Rejected: the stand-in file (every packager writes it again); pkg-config (one more tool to require, for one include path and one library).
