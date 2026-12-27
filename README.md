# Sunslip 3D

A separate Vulkan edition of [Sunslip](https://github.com/Leanderlorenzo/violetos-sunslip) for VioletOS 22. It installs as `sun3d` with its own saves.

[Download the phone bundle](https://github.com/wonderdawg/violetos-sun3d/releases/download/v1.0.0/sun3d-aarch64.vbdl) or [view the release and checksums](https://github.com/wonderdawg/violetos-sun3d/releases/tag/v1.0.0).

Designed for Moto G Play 2024 with a compatible AArch64 GPU runtime and trusted games key. This edition passed bundle validation. Physical phone testing is pending. Mac Preview and Moto G Pure support are unverified.

## Build verification

The original GPU recording directories are separate build inputs and are not included in this repository. Run `python3 build.py /path/to/VioletOS /path/to/original/captures` with the original `record` and `check` folders. `tools/vulkan/game-kit/paths.py` documents local compiler, SDK, Vulkan headers and vendor path overrides. Both captured command streams are checked against the rebuilt recorder, original public GPU signature and device decoder. Changes to GPU commands require a fresh reviewed recording and authorized signature. No private keys are included.

## Credits

Original game by [Leanderlorenzo](https://github.com/Leanderlorenzo), published here with permission. The [tools license](tools/LICENSE) applies to the tools only. Preserve the original game and third-party notices.
