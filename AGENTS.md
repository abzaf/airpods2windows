# Repository Guidelines

## Project Structure & Scope

This repository contains a Windows 11 app for switching AirPods Pro 3 audio
between Windows and an iPhone.

- `src/AirPods.Desktop/`: Avalonia window, view models, and assets.
- `design/README.md`: UI design specification; follow it for desktop UI changes.
- `design/refs/`: design-only references; do not package these in the app.
- `src/AirPods.Interop/`: C# wrappers and mock services.
- `src/AirPods.Native/`: C++ Bluetooth and audio DLL.
- `tests/native/`: native tests registered with CTest.
- `tools/diagnostics/` and `tools/legacy/`: standalone diagnostics and the Win32 prototype.
- `docs/spike/spikePRD.md`: scope, hardware constraints, acceptance checks, and the exploratory plan. Read it before contributing.
- `docs/spike/spike-notes.md`: hardware results and language decision.
- `changelog.md`: user-facing release changelog, with an `Unreleased` section.
- `docs/spike/experiment-history.md`: preserved pre-versioning experiment record.
- `Directory.Build.props`: central application version.
- `update.ps1`: Windows development updater and standard publish location.
- `docs/releases.md`: release preparation and tagging checklist.
- `brainstorm.txt`: user-maintained ideas and progress notes.

Read `brainstorm.txt` for context before contributing. Edit it only when the
user explicitly asks. Proposed ideas in it do not authorize implementation.

## Build, Test, and Development Commands

Use the CMake, .NET, and CTest commands in `README.md`. The root
`build/` directory holds local output and diagnostics. The desktop executable
is under `src/AirPods.Desktop/bin/Release/net11.0/`.

Useful repository checks:

- `git status --short`: review changed and untracked files.
- `git diff --check`: check tracked changes for whitespace errors.
- `git diff`: inspect tracked edits before committing; review new files separately.

Keep the build and run commands in `README.md` current. Hardware validation
requires the Windows 11 laptop, AirPods, and iPhone described in the spike plan.

## Coding Style & Naming Conventions

Keep Markdown concise, with descriptive headings, fenced command examples, and relative file references. Follow the existing documentation style.

Follow the surrounding C# and C++ conventions. Identify Bluetooth devices by
numeric address and Windows device ID. Treat Classic pairing and current BLE
addresses as separate identities. Require verified membership before merging
advertisements.

## Testing Guidelines

Use the manual pass/fail acceptance checks in `docs/spike/spikePRD.md`: pull to the laptop within five seconds, verify audio routing, release to the iPhone, report in-case failure, and complete three consecutive switching cycles. Also record out-of-range and active-iPhone-playback behavior.

Record timings, errors, hardware context, and unresolved questions in
`docs/spike/spike-notes.md`.

Report whether validation used real hardware or a build and simulated checks.
For decoder changes, check payload bounds, supported formats, left and right
mapping, missing values, and freshness. Verify audible playback separately
from endpoint activation. A GATT result of `Unreachable` leaves the device's
service inventory unknown.

## Commit & Pull Request Guidelines

Use concise, imperative commit subjects that describe the change.

Pull requests should explain the purpose, scope, validation performed, and remaining hardware limitations. Link relevant issues when available. Keep changes within the spike's explicit goals; propose scope expansions separately.

## Version Control and Release Standard

### Branching and review (GitHub Flow)

- `main` is the reviewed integration branch; do not commit feature work directly to it.
- Branch from the latest `main` for each task. Use `feat/` for features, `fix/`
  for bug fixes, `docs/` for documentation, `patch/` for small maintenance changes,
  and `release/` for release preparation. Do not introduce a separate `develop`
  branch unless the project later needs one.
- Keep commits focused, with concise imperative subjects (e.g. `feat: add global hotkey`).
  Do not rewrite shared history or force-push another contributor's branch.
- Open a pull request into `main`; include purpose, changes, validation evidence,
  and remaining limitations. Link issues and include screenshots for UI changes.
- Run relevant native CTest and managed desktop smoke checks; use Windows CI
  when available. Distinguish automated, simulated, and physical hardware results.
  Obtain review and passing required checks before merging. Do not claim unrun tests passed.
- Merge reviewed PRs into `main`. Several PRs may contribute to one release;
  a merge does not automatically require a new version, tag, or release.

### Application versioning (Semantic Versioning)

- Use `MAJOR.MINOR.PATCH` and optional prerelease identifiers (`-alpha.1`,
  `-beta.1`, `-rc.1`). Increment major for breaking stable releases, minor for
  backward-compatible features, and patch for backward-compatible bug fixes.
  Versions before `1.0.0` are pre-stable; document compatibility changes explicitly.
- Start with `0.1.0-alpha.1` for the existing desktop app after the versioning
  implementation is merged; progress to `0.1.0` after the agreed release checks.
  Do not retroactively assign tags to the old experiment history.
- Centralize the managed application version in `Directory.Build.props` rather
  than duplicating version literals across projects. Surface the version in the
  Windows title bar and build metadata; retain the full Git commit SHA for provenance.
- Treat Git commit SHAs as development-build identifiers, not substitutes for
  a released version. Do not reuse, move, or overwrite published release tags.

### Changelog and technical records

- Adopt the Keep a Changelog structure in `changelog.md`: `Unreleased` first,
  then released versions newest first (with release dates). Use relevant sections
  such as Added, Changed, Deprecated, Removed, Fixed, and Security; document known
  limitations where relevant.
- Each feature or fix PR adds a concise user-facing entry under `Unreleased`.
  Documentation-only or internal changes need an entry only if relevant to users.
- Before converting the existing changelog, preserve its complete historical
  experiment evidence in `docs/spike/experiment-history.md`; update links and keep
  `docs/spike/spike-notes.md` as the current technical/hardware validation record.
  Do not lose detailed test evidence or treat old observations as current behavior.
- At release preparation, move the appropriate `Unreleased` entries into the new
  version section, date the release, and retain a fresh `Unreleased` section.

### Release preparation and distribution

1. Prepare a release PR: update the central version and finalize the changelog.
2. Build and test the native Windows x64 DLL and desktop app; run automated checks
   and the appropriate physical acceptance checks. Document unresolved limitations.
3. After the release PR is reviewed and merged, tag its exact `main` commit using
   `vMAJOR.MINOR.PATCH` (or `v0.1.0-alpha.1` for the first prerelease).
4. Publish a matching GitHub Release with the changelog notes and tested Windows x64
   archive containing the app and compatible native DLL. Mark alpha/beta/RC builds
   as prereleases. Do not package design references, local secrets, or diagnostics.
5. Create tags and publish releases only when requested or approved by the maintainer.

### Local development updates

- Use `build/publish/win-x64` as the standard publish location for the shortcut;
  keep the entire published application together, including `AirPodsNative.dll`.
- The `update.ps1` script must safely check local Git changes, pull `main` without
  discarding work, build native and managed components, publish to the stable
  location, preserve the prior working build on failure, and launch only after
  successful validation. Do not forcibly terminate an active switching operation.
- Keep Git/build/publish instructions and any updater usage in `README.md` current.
  Once GitHub Releases are established, prefer versioned release packages for
  end-user installations rather than requiring Git or developer tooling.
- A version in source code is not a release until its tag and GitHub Release
  have been explicitly created. Do not claim they exist before verification.

## Agent Instructions

During the spike, agents may write the program and must explain the APIs and the program as well. Contributors should be able to explain every line, as required by `docs/spike/spikePRD.md`.
