# No-Install Development Mode

Test appearance without installing binaries, restarting the input service,
typing into other applications, or using desktop automation.

## Run

From the repository root after preparing the C++ toolchain:

```powershell
./scripts/dev-preview.ps1
./scripts/dev-preview.ps1 -Watch
./scripts/dev-preview.ps1 -SkipBuild
```

`-Watch` rebuilds when source changes and rerenders edited configuration/assets.
`-SkipBuild` is for configuration-only changes. Ctrl+C stops the watcher.
`-RefreshSnapshot` explicitly imports the current installed appearance again,
backing up the previous editable configuration first. `-InstalledDir` and
`-SourceUserDir` override the installed runtime and Rime data directory.

## Edit and Inspect

All development state is isolated under `build/dev-mode/`:

- `preview.yaml`: editable snapshot of compiled appearance settings.
- `scenarios.yaml`: real input sequences and synthetic long-text fixtures.
- `user/backgrounds/`, `user/fonts/`: copied artwork and fonts.
- `results/index.html`: local auto-refreshing gallery at native pixel size.
- `results/*.png`: native renderer output with transparency preserved.
- `results/report.json`, `summary.json`: per-case geometry and PASS/FAIL.
- `results/isolation.json`: checks live config, installed files and service state.

The tool uses the production handler, schema loading, IPC serialization/parser,
DirectWrite layout and renderer in process. The invisible graphics host is not
desktop automation. Personal learned-word databases are not copied; development
learning remains in the sandbox. No live input-service connection is made.

```yaml
cases:
  - name: input
    keys: h h
    expect_candidates: true
  - name: cancel
    keys: h h Escape
    expect_empty: true
  - name: layout
    preedit: "\u7af9\u65e5"
    candidates: ["\u9999", "\u767d"]
```

ASCII keys and `BackSpace`, `Escape`, `Space`, `Return`, `Down`, `Up` are supported.
Synthetic fixtures may include legacy `comments` to check that neither mode
renders or reserves space for annotations. Test data is never committed into
the user's active application.

## Verification Boundary

Notification changes can be checked independently with:

```powershell
./scripts/test-notifications.ps1
```

This fully rebuilds the tested targets, checks the actual server executable with
`/check-startup` (a message-only window without a live pipe or input sessions),
tests the production tray queue without showing Windows notifications,
checks operation-specific success/failure messages, and runs the real deployer
against valid, unchanged and invalid isolated configurations. Results are saved
under `build/dev-mode/notification-tests/results.json`. It does not install or
restart the live service. Close settings first because the deployer uses a
single-instance lock. Windows toast appearance itself is not visually tested.

The default six scenarios cover input, Backspace, Escape and short/long/short
rendering. Regression groups cover image/skin, horizontal/vertical geometry,
96/144 DPI, fixed skin origins, extension, alpha preservation and IPC. Shortening
restores identical pixels and dimensions. Failed expectations return a nonzero
exit code. Watch reruns and failure reporting have been verified.

These checks do not replace targeted tests of TSF registration, host-app focus
or caret handling, native dialog mouse interaction, or mixed-monitor DPI.
The release package tests also remain separate from actual Windows installation.
