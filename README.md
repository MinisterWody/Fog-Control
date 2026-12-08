# Fog Control

Fog Control is a native F4SE plugin for **Fallout 4** that provides configurable control over Bethesda's resolved distance and height fog while preserving the game's own weather, lighting, and transition logic.

Bethesda resolves the active fog first. Fog Control then transforms only the supported scalar fog values, so the mod works with the game's authored weather/interior variation rather than replacing it with one fixed fog state.

## Features

- Separate **Exterior Fog** and **Interior Fog** profiles
- **Fog Start** additive near-distance adjustment
- **Fog End** additive far-end adjustment
- **Fog Distance** relative scaling of Bethesda's authored Near-Far span
- **Fog Buildup** control over Bethesda's resolved fog Power
- **Midrange Fog Cap** control over Clamp
- **Vertical Fog Effect** control over High Density Scale
- Independent near/far **Height Center** and **Height Width** shaping
- Exterior **weather-class filtering**
- Configurable policy for **sky-lit interiors**
- Live MCM settings reload
- Optional **Off / Errors / Verbose** diagnostics
- One native DLL for supported **OG, NG, and AE** runtime families

## Requirements

The installed mod requires matching versions of:

| Requirement | Purpose |
| --- | --- |
| Fallout 4 | Supported game runtime |
| F4SE | Native plugin loader/runtime interface |
| Address Library for F4SE Plugins | Runtime address resolution |
| Mod Configuration Menu | In-game configuration |

Address Library is a **runtime dependency**, not a build dependency.

## Main Fog Controls

Fog Control starts from Bethesda's resolved `Near` and `Far` values.

```text
Near' = Near + Fog Start
Far'  = Near' + (Far - Near) × Fog Distance + Fog End
```

This gives the main controls distinct roles:

- **Fog Start** moves the beginning of the fog ramp.
- **Fog End** quickly adjusts only the resulting far endpoint.
- **Fog Distance** proportionally scales Bethesda's authored fog span, keeping behavior predictable across different weather and interior records.
- **Fog Buildup** reshapes how fog develops through that interval by scaling Bethesda's resolved Power.

`Fog End = 0` is neutral and preserves the established relative Fog Distance behavior.

Fog Buildup uses a centered control:

```text
-100 -> 0.25× Bethesda Power
   0 -> 1.00× Bethesda Power
+100 -> 4.00× Bethesda Power
```

## Advanced Fog Controls

Fog Control exposes the remaining supported non-color scalar controls from the resolved Sky fog state:

| Fog Control setting | Resolved Fallout 4 value | Behavior |
| --- | --- | --- |
| Midrange Fog Cap | Clamp | Scales the native clamp around neutral `1` |
| Vertical Fog Effect | High Density Scale | Scales vertical density strength around neutral `1` |
| Near Height Center | Near Height Mid | Additive offset |
| Near Height Width | Near Height Range | Multiplicative width |
| Far Height Center | Far Height Mid | Additive offset |
| Far Height Width | Far Height Range | Multiplicative width |

Exact `0/0` height-ramp pairs are preserved as Bethesda's disabled-ramp sentinel.

## Environment Selection

The active profile is selected from the player's physical CELL rather than treating `Sky::mode` as an interior/exterior switch.

- Ordinary interiors use the **Interior Fog** profile.
- Exteriors use the **Exterior Fog** profile when weather filtering allows it.
- Sky-lit interiors follow the configurable MCM policy: **Bypass**, **Exterior Profile**, or **Interior Profile**.

Weather class filtering applies to the Exterior profile only. During weather transitions, outgoing/incoming selection follows Bethesda's transition percentage.

## Scope

Fog Control modifies only these nine resolved Sky fog scalars:

- Near
- Far
- Near Height Mid
- Near Height Range
- Far Height Mid
- Far Height Range
- Power
- Clamp
- High Density Scale

Fog Control deliberately does **not** modify:

- WaterNear / WaterFar
- `Sky::fogHeight`
- fog colors
- god rays
- particles
- water/underwater fog
- shader or image-space systems

## Runtime Compatibility

Fog Control selects one ABI family from the running Fallout 4 version:

- **OG:** Fallout 4 1.10.x before 1.10.980
- **NG:** Fallout 4 1.10.980 and later 1.10.x
- **AE:** Fallout 4 1.11.x

Exact patch addresses are resolved from the matching Address Library database. Unsupported major/minor runtime families are rejected without installing the hook.

The resolver entry hook overwrites exactly six bytes and uses the F4SE branch trampoline. Bethesda's original fog resolver always executes first.

AE uses startup compatibility checks before activation. OG/NG additionally perform a live resolved-Sky semantic qualification before Fog Control is allowed to modify fog state. The live qualification uses bounded `ReadProcessMemory` probes and performs no `VirtualQuery` call on the resolver hook path.

If a required runtime contract fails, Fog Control fails closed rather than guessing.

### 1.0 validation status

- **AE 1.11.240:** runtime smoke-tested during development.
- **OG 1.10.163:** statically validated against executable + Address Library data; guarded by live semantic qualification at runtime.
- **NG 1.10.980 / 1.10.984:** statically validated against executable + Address Library data; guarded by live semantic qualification at runtime.
- Additional AE corpus builds validated: **1.11.137, 1.11.191, 1.11.221, 1.11.240**.

## Diagnostics

Fog Control writes its optional diagnostic log to:

```text
Documents\My Games\Fallout4\F4SE\FogControl.log
```

**Debug Log** is controlled from MCM:

- **Off** — no diagnostic lines
- **Errors** — startup/capability/qualification/failure information
- **Verbose** — Errors plus normal settings snapshots

Fresh-install default: **Errors**.

## Building from Source

The native plugin is intentionally self-contained for compilation.

### Build requirements

- 64-bit Windows-compatible development environment
- `clang-cl`
- `lld-link`

The plugin does **not** require CommonLib, the F4SE SDK, F4SE headers, Address Library files, or Windows SDK import libraries in order to compile and link. The required Fallout 4 / F4SE ABI declarations and linker import definitions are included in the repository.

Production compilation uses `/W4 /WX`; warnings are build failures. Reproducible compilation/linking uses `/Brepro` and `/timestamp:0`.

From the repository root:

```bat
Plugin\build_plugin.cmd
```

Or from inside `Plugin/`:

```bat
build_plugin.cmd
```

The build writes:

```text
Plugin\Built\FogControl.dll
```

See [Plugin/README.txt](Plugin/README.txt) for detailed build and runtime-architecture documentation.

## Release Packaging

After building the plugin, create the installable archive directly from the repository contents with:

```bash
python package_release.py
```

The packager requires **Python 3.9 or newer** and writes a deterministic ZIP containing only:

```text
Data\F4SE\Plugins\FogControl.dll
Data\MCM\Config\FogControl\config.json
Data\MCM\Config\FogControl\settings.ini
```

## Validation

Self-contained validation scripts are retained under `Validation/` for the stable behavior contract, source invariants, MCM structure, diagnostics, and DLL surface. The runtime-profile corpus test automatically skips when the private executable/Address Library corpus is not present.

See [Validation/README.md](Validation/README.md) for commands and requirements.

## Repository Layout

| Path | Contents |
| --- | --- |
| `Plugin/` | Native F4SE plugin source, build support, build scripts, and current DLL |
| `MCM/` | MCM configuration and default settings |
| `Validation/` | Behavior/source/binary validation scripts |
| `package_release.py` | Deterministic release-ZIP packager |
| `SHA256SUMS.txt` | SHA-256 checksums for repository files, excluding the manifest itself |

## Checksums

`SHA256SUMS.txt` contains SHA-256 hashes for the files distributed in this repository.

On systems with `sha256sum` available:

```bash
sha256sum -c SHA256SUMS.txt
```

## Third-Party Material

Fallout 4 and related game assets are property of Bethesda Softworks.

F4SE, Address Library, Mod Configuration Menu, and other third-party software remain subject to their respective licenses and permissions.
