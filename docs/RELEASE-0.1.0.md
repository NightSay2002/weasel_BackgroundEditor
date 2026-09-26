# 0.1.0-beta.1

## Release Plan

Publish the current background editor as a self-contained Windows x64 installer,
retain upstream fixes, replace the upstream landing README with a short feature
summary, and exclude machine-local history and personal appearance data.

## Included

- Image crop/opacity preview and transparent, extendable PNG skins.
- Separate horizontal/vertical image and skin profiles, direct layout handles,
  fitted code/list text boxes, colors, fonts and named appearance presets.
- Annotation-free candidate layout and isolated production-renderer testing.
- Windows x64 application with x86/x64 TSF modules and signed Microsoft runtime
  dependencies. No network download is required during installation.
- Program and system-DLL rollback copies for an upgrade; user data is not replaced.
- This fork's update command opens its GitHub Releases instead of upstream feeds.

## Verified

- x64 Server/Deployer, x64/x86 TSF and x86 Setup compile with VS 2022.
- Six engine/render scenarios and three grouped regression targets pass.
- The packed EXE extracts and verifies its complete checksum manifest without
  elevation or installation via `/VERIFYONLY`.
- Clean isolated deployment creates default/style configuration and a compiled
  Pinyin schema/dictionary; the live input service and user configuration remain
  unchanged during the test.
- Bundled Microsoft x86/x64 runtime signatures are valid. Binary dependency
  inspection identified VCOMP140 and the required redistributables are included.
- The installer does not package AppData, learned-word databases, personal
  images/fonts/presets, debug symbols or the machine-local development history.

## Not Yet Verified

Complete first installation/uninstallation in a fresh Windows VM, elevation
under every local security policy, and Windows-host typing after this packaged
installer. Publish as a prerelease, not a claim of full clean-machine coverage.

The application installer is unsigned. Do not disable antivirus or system
security controls; use the release's SHA-256 to verify the download.
