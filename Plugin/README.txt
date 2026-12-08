Fog Control native plugin source
================================

Version: 1.0
Target: Fallout 4 OG/NG/AE desktop runtime families with matching F4SE and
Address Library


Build Characteristics
---------------------

- CRT-free clang-cl/lld-link build.
- No CRT/STL/CommonLib binary dependency is linked.
- No F4SE SDK, F4SE headers, Windows SDK import libraries, or Address Library
  files are required to compile or link.
- Required Fallout 4 / F4SE ABI declarations are defined directly in the plugin
  source.
- Linker import definitions for the small Win32 API surface are included in
  BuildSupport/.
- Production compilation uses /W4 /WX; warnings are build failures.
- Reproducible compilation/linking uses /Brepro and /timestamp:0.

Canonical 1.0 production toolchain:

- clang-cl 17.0.0, target x86_64-pc-windows-msvc
- LLD 17.0.0

Other LLVM versions may compile the source successfully. Byte-for-byte
reproduction of the committed 1.0 DLL requires the canonical toolchain above.


Build
-----

Use a 64-bit Windows-compatible development environment with clang-cl and
lld-link available on PATH.

From the repository root, run:

    Plugin\build_plugin.cmd

Or from inside Plugin/, run:

    build_plugin.cmd

A shell build script with the same compiler/linker flags is also included for
environments that provide clang-cl and lld-link through a POSIX shell.

The build writes compiler and linker intermediates under:

    Plugin\build\

and writes the canonical production DLL to:

    Plugin\Built\FogControl.dll

Plugin/build/ is intentionally excluded from the repository.


Runtime Dependencies
--------------------

The installed mod requires matching versions of:

- Fallout 4
- F4SE
- Address Library for F4SE Plugins
- Mod Configuration Menu

Address Library is a runtime dependency, not a build dependency. Fog Control
opens the database matching the running Fallout 4 version from the F4SE plugin
directory.


Runtime Family Selection
------------------------

Fog Control selects one ABI family from the packed Fallout 4 runtime version:

- Fallout 4 1.10.x before 1.10.980 -> OG
- Fallout 4 1.10.980 and later 1.10.x -> NG
- Fallout 4 1.11.x -> AE

Other major/minor runtime families are rejected without installing the hook.
Exact patch versions are resolved through the matching Address Library database.


Fog Architecture
----------------

Bethesda's Sky fog resolver always runs first. Fog Control then transforms only
these nine resolved Sky fog values:

    Near
    Far
    Near Height Mid
    Near Height Range
    Far Height Mid
    Far Height Range
    Power
    Clamp
    High Density Scale

The main distance controls are applied as:

    Near' = Near + Fog Start
    Far'  = Near' + (Far - Near) * Fog Distance + Fog End

Fog End is applied after the relative Fog Distance transform. A Fog End value of
0 is neutral and preserves the established relative-distance behavior.

Fog Buildup scales Bethesda's resolved Power through a centered control:

    -100 -> 0.25x Power
       0 -> 1.00x Power
    +100 -> 4.00x Power

Midrange Fog Cap scales Clamp around a neutral value of 1. Vertical Fog Effect
scales High Density Scale around a neutral value of 1. Height Center controls are
additive; Height Width controls are multiplicative.

Exact 0/0 height-ramp pairs are preserved as Bethesda's disabled-ramp sentinel.


Environment Selection
---------------------

The active Interior/Exterior profile is selected from the player's physical CELL,
not from Sky::mode alone.

- Ordinary interiors use the Interior profile.
- Exteriors use the Exterior profile when weather filtering allows it.
- Sky-lit interiors follow the configurable MCM policy: Bypass, Exterior Profile,
  or Interior Profile.

Weather class filtering applies to the Exterior profile only. During weather
transitions, outgoing/incoming selection is blended with Bethesda's
currentWeatherPct.


Compatibility and Safety
------------------------

Startup follows this dependency chain:

    runtime -> ABI family -> Address Library IDs -> structural contracts ->
    resolver hook installation

The resolver entry hook overwrites exactly six bytes and uses the F4SE branch
trampoline. Bethesda's original resolver executes before Fog Control.

AE uses startup compatibility checks before activation. OG/NG additionally use a
live resolved-Sky semantic qualification before Fog Control is permitted to write
fog state. That live qualification uses bounded ReadProcessMemory probes and makes
no VirtualQuery call on the resolver hook path.

Unsupported runtime families, failed structural checks, or failed qualification
leave Fog Control inactive rather than guessing.

Fog Control deliberately does not modify:

- WaterNear / WaterFar
- Sky::fogHeight
- fog colors
- god rays
- particles
- water/underwater fog
- shader or image-space systems


Settings and Diagnostics
------------------------

The canonical configuration is:

    Data\MCM\Config\FogControl\settings.ini

MCM writes user overrides under its normal settings directory. Fog Control watches
Data\MCM for changes away from the fog hot path and publishes cached settings to
the resolver hook.

The diagnostic log is written to:

    Documents\My Games\Fallout4\F4SE\FogControl.log

Debug Log levels:

    Off
    Errors
    Verbose

Fresh-install default is Errors. Off suppresses diagnostic lines; Errors records
startup/capability/qualification/failure information; Verbose additionally records
settings snapshots.
