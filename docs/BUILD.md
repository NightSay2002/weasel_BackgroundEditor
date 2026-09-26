# Build and Package

## Requirements

- Windows x64, Visual Studio 2022 C++ Build Tools with ATL/MFC and Windows SDK.
- xmake, Boost, and the librime dependencies described in upstream INSTALL.md.
- NSIS 3.12 for the self-contained installer.
- Microsoft's signed x86/x64 VC++ 2015-2022 redistributables under
  `deps/vcredist/vc_redist.x86.exe` and `vc_redist.x64.exe` (official download
  links and license notice: `installer/REDISTRIBUTABLES.md`). The builder checks
  Authenticode before bundling them; OpenMP's VCOMP140 dependency requires both.

The release uses x64 Server/Deployer and x86/x64 TSF clients. Keep their versions
in sync; a renderer/IPC change must not ship with stale client DLLs.

## Commands

```powershell
./scripts/build-local.ps1 -Arch x64 -Target WeaselServer -Rebuild
./scripts/build-local.ps1 -Arch x64 -Target WeaselDeployer -Rebuild
./scripts/build-local.ps1 -Arch x64 -Target WeaselTSF -Rebuild
./scripts/build-local.ps1 -Arch x86 -Target WeaselTSF -Rebuild
./scripts/build-local.ps1 -Arch x86 -Target WeaselSetup -Rebuild
./scripts/dev-preview.ps1
./scripts/build-release.ps1 -Version 0.1.0
./scripts/test-release.ps1
```

The build helper accepts toolchain paths as parameters. Prepare the upstream
shared dictionaries/OpenCC data before packaging; the release builder never
copies an AppData directory or personal word database into an installer.

Clone this repository with `--recursive`. The release engine is librime
`1c23358157934bd6e6d6981f0c0164f05393b497`; optional prediction modifications and
their pinned plugin source are in `custom/librime-predict.patch` and
`scripts/prepare-nextchar.ps1`. The local OpenCC/Marisa CMake integration change
is retained in `custom/opencc-marisa-cmake.patch`; apply it from
`librime/deps/opencc` when using that system-Marisa build configuration.
Source data and attribution for the optional prediction database are documented
in `custom/ATTRIBUTION.md`. The installer does not enable or copy this optional
personal schema configuration.

## Release Checks

Build both architectures, run renderer/configuration/IPC tests, verify clean
initial deployment, and inspect the installer payload and hash manifest.
`scripts/test-release.ps1` performs package checks, including the actual service
executable's message-window startup, without changing the installed input method.
Use full rebuilds for release binaries to avoid mixing stale objects.
Windows registration and host-app input remain integration checks;
an extraction/deployment test is not a claim of clean-VM installation coverage.

The release installer and source tag are published together. Keep LICENSE.txt,
third-party notices and corresponding source available alongside the binaries.
