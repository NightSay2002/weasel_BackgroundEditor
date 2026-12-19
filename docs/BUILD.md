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

Before the build-release step, prepare the engine as described below.

```powershell
./scripts/build-local.ps1 -Arch x64 -Target WeaselServer -Rebuild
./scripts/build-local.ps1 -Arch x64 -Target WeaselDeployer -Rebuild
./scripts/build-local.ps1 -Arch x64 -Target WeaselTSF -Rebuild
./scripts/build-local.ps1 -Arch x86 -Target WeaselTSF -Rebuild
./scripts/build-local.ps1 -Arch x86 -Target WeaselSetup -Rebuild
./scripts/dev-preview.ps1
./scripts/build-release.ps1 -Version 0.2.0
./scripts/test-release.ps1
```

The build helper accepts toolchain paths as parameters. Prepare the upstream
shared dictionaries/OpenCC data before packaging; the release builder never
copies an AppData directory or personal word database into an installer.

## Quick5 release data

Clone with `--recursive`. Use the [official librime 1.13.1 Windows MSVC x64 archive](https://github.com/rime/librime/releases/download/1.13.1/rime-1c23358-Windows-msvc-x64.7z).
After the native targets are built, before running build-release.ps1, extract
`dist/lib/rime.dll` into `output/rime.dll`. The packaging script checks the exact
DLL that was tested with both Lua and prediction. A plugin-free build with the
same version number cannot run these defaults.

```powershell
$archive = 'rime-1c23358-Windows-msvc-x64.7z'
if ((Get-FileHash $archive).Hash -ne '05FCF8CC2D058A0186DD9F04D6E021AD41687DB50DC81E85CF655DFABFDF0009') {
  throw 'Unexpected librime archive'
}
New-Item -ItemType Directory -Force build/quick-engine | Out-Null
tar.exe -xf $archive -C build/quick-engine dist/lib/rime.dll
if ($LASTEXITCODE) { throw 'Extraction failed' }
Copy-Item build/quick-engine/dist/lib/rime.dll output/rime.dll -Force
```

The release builder calls `scripts/stage-quick5.ps1` on a disposable copy of
the shared data. It installs the Quick5 dictionaries, the Hong Kong database,
the supplementary character table, the two Lua modules and the approved
cropped image. It loads the shared presets before the user's own patches.
A user-provided quick5.custom.yaml takes priority over the shared file.
Do not point the staging script at a live user folder.

For a local test build, run `./scripts/stage-quick5.ps1 -DataDir output/data`
after preparing the upstream shared data. Recreate that data from clean inputs
before release packaging. The historical plugin patch and build scripts are
for source experiments only. See [data sources](../custom/ATTRIBUTION.md).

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
