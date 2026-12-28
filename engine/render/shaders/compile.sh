#!/bin/sh
# Compiles fixed.hlsl to shaders.inc: SPIR-V (Vulkan), DXIL (Direct3D 12) and MSL (Metal).
# Needs dxc (DirectX Shader Compiler, 1.8.2502 or newer signs DXIL on every system) and spirv-cross.
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for stage in vertex fragment; do
  case $stage in vertex) profile=vs_6_0 ;; fragment) profile=ps_6_0 ;; esac
  dxc -nologo -Wno-ignored-attributes -T $profile -E ${stage}Main -spirv -Fo "$tmp/${stage}Spirv" fixed.hlsl
  dxc -nologo -Wno-ignored-attributes -T $profile -E ${stage}Main -Qstrip_debug -Qstrip_reflect -Fo "$tmp/${stage}Dxil" fixed.hlsl
  spirv-cross --msl --msl-version 20100 "$tmp/${stage}Spirv" --output "$tmp/${stage}Msl"
done
python3 - "$tmp" > shaders.inc <<'PY'
import pathlib
import sys

print("// Made by compile.sh from fixed.hlsl\n// clang-format off")
for path in sorted(pathlib.Path(sys.argv[1]).iterdir()):
    data = path.read_bytes()
    print(f"const unsigned char {path.name}[] = {{")
    for i in range(0, len(data), 40):
        print("".join(f"{b}," for b in data[i:i + 40]))
    print("};")
PY
