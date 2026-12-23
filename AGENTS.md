# Repository Guidelines

## Project Structure & Scope

This repository contains a Windows 11 app for switching AirPods Pro 3 audio
between Windows and an iPhone.

- `AirPods.Desktop/`: Avalonia window, view models, and assets.
- `design/README.md`: UI design specification; follow it for desktop UI changes.
- `design/refs/`: design-only references; do not package these in the app.
- `AirPods.Interop/`: C# wrappers and mock services.
- `AirPods.Native/`: C++ Bluetooth and audio DLL.
- `tests/native/`: native tests registered with CTest.
- `tools/diagnostics/` and `tools/legacy/`: standalone diagnostics and the Win32 prototype.
- `docs/spike/spikePRD.md`: scope, hardware constraints, acceptance checks, and the exploratory plan. Read it before contributing.
- `docs/spike/spike-notes.md`: hardware results and language decision.
- `changelog.md`: upstream experiment history and hardware results.
- `brainstorm.txt`: user-maintained ideas and progress notes.

Read `brainstorm.txt` for context before contributing. Edit it only when the
user explicitly asks. Proposed ideas in it do not authorize implementation.

## Build, Test, and Development Commands

Use the CMake, .NET, and CTest commands in `README.md`. The root
`build/` directory holds local output and diagnostics. The desktop executable
is under `AirPods.Desktop/bin/Release/net11.0/`.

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

The branch should precede with feat/, docs/, patch/, fix/ depending on the task being worked. branch creation goes by task and if creation of a branch is relevant.
## Agent Instructions

During the spike, agents may write the program and must explain the APIs and the program as well. Contributors should be able to explain every line, as required by `docs/spike/spikePRD.md`.
