#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

command -v clang-cl >/dev/null 2>&1 || { echo "ERROR: clang-cl not found on PATH" >&2; exit 1; }
command -v lld-link >/dev/null 2>&1 || { echo "ERROR: lld-link not found on PATH" >&2; exit 1; }

rm -rf build
mkdir -p build Built

lld-link /lib /machine:x64 /def:BuildSupport/kernel32.def /out:build/kernel32.lib
lld-link /lib /machine:x64 /def:BuildSupport/shell32.def /out:build/shell32.lib
clang-cl /nologo /c /O2 /GS- /Zl /EHsc- /GR- /W4 /WX /Brepro /Fo:build/FogControl.obj src/FogControl.cpp
lld-link /dll /machine:x64 /nodefaultlib /entry:DllMain /subsystem:windows /timestamp:0 /def:BuildSupport/FogControl.def /implib:build/FogControl.lib /out:Built/FogControl.dll build/FogControl.obj build/kernel32.lib build/shell32.lib
