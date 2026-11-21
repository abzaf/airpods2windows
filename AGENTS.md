# Repository Guidelines

## Project Structure & Scope

This repository contains exploratory Windows CLI programs for switching AirPods Pro 3 audio between Windows 11 and an iPhone, and inspecting Bluetooth device information and BLE advertisements. It is not yet a production application.

- `README.md`: current build/run commands, CLI behavior, API explanations, and limitations.
- `spikePRD.md`: original audio-switching scope, hardware constraints, acceptance checks, and spike plan. Read it before contributing; later user-authorized experiments extend that original scope.
- `changelog.md`: experiment history, timings, hardware results, failures, unresolved questions, and language decision status.
- `spike.cpp`: standalone C++ audio reconnect, device information, audio endpoint inventory, and BLE GATT experiments.
- `applePodsPro.cpp`: standalone C++ device enumeration/pairing and BLE advertisement inspector, with optional capture-first audio reconnect and supported Apple proximity-packet decoding.
- `brainstorm.txt`: human-owned progress and direction notes; see the ownership rules below.

Keep each exploratory program self-contained in its existing single source file. There is no production source layout or UI yet. The experiments use C++20, Win32/COM, and C++/WinRT; production language and architecture remain subject to the spike results and user direction.

## Human Notes: brainstorm.txt

Read `brainstorm.txt` before planning or contributing so you understand the human's current view of progress, open questions, and intended direction. It is a human-only writing space: the human maintains its contents. Agents may discuss ideas, guide the brainstorming, and suggest notes in conversation, but must not edit, rewrite, organize, or append to this file unless the user explicitly asks them to.

Treat these notes as project context and proposed direction, not automatic authorization to implement every idea. Distinguish ideas in this file from implemented behavior and verified results in the source, `README.md`, and `changelog.md`.

## Build, Test, and Development Commands

Build on Windows using the x64 Native Tools Command Prompt for Visual Studio, with Desktop development with C++ and a recent Windows SDK including C++/WinRT headers:

```bat
cl /nologo /std:c++20 /EHsc /W4 /utf-8 spike.cpp /Fe:spike.exe
cl /nologo /std:c++20 /EHsc /W4 /utf-8 applePodsPro.cpp /Fe:applePodsPro.exe
spike.exe list
applePodsPro.exe --list-devices
```

See `README.md` for WSL checkout access and scan/connection commands. The programs use Windows APIs and require Windows for compilation and hardware execution. There is no project generator, third-party dependency manifest, configured formatter, or automated test suite. Do not assume commands such as `npm test` or `make build` exist. Generated `.exe` and `.obj` files are ignored; do not commit them.

Useful repository checks:

- `git status --short`: review changed and untracked files.
- `git diff --check`: check tracked changes for whitespace errors.
- `git diff`: inspect tracked edits before committing; review new files separately.

Keep exact build/run commands and changed CLI behavior documented in `README.md`. Hardware validation requires the Windows 11 laptop, AirPods, and iPhone described in the spike plan. State clearly when a change has only been reviewed or compiled, rather than exercised on hardware.

## Coding Style & Naming Conventions

Keep Markdown concise, with descriptive headings, fenced command examples, and relative file references. Follow the existing documentation style.

Follow the existing C++ style: four-space indentation, descriptive helpers, and explicit API/error handling. Keep callback lifetimes, event revocation, timeouts, and cleanup understandable. Explain the APIs and important byte/bit layouts rather than introducing unnecessary architecture.

Identify Bluetooth devices by numeric address and Windows device ID rather than display name. Keep the paired classic audio identity separate from current BLE advertising addresses; selecting a paired device does not establish ownership of nearby advertisements. Merge observations only through explicit verified membership, not shared model, RSSI, or similar payloads.

## Testing Guidelines

Use the manual pass/fail acceptance checks in `spikePRD.md`: pull to the laptop within five seconds, verify audio routing, release to the iPhone, report in-case failure, and complete three consecutive switching cycles. Also record out-of-range and active-iPhone-playback behavior.

Record timings, errors, hardware context, and unresolved questions in `changelog.md`. There is no automated coverage threshold or test naming convention yet.

Compile the affected program with the documented warning flags and run appropriate CLI/hardware checks when available. For decoder changes, verify payload bounds, supported format checks, reporting-side mapping, unknown values, and freshness behavior. Do not infer audio routing from an active endpoint, GATT availability from classic pairing/audio connectivity, or an empty GATT database from an `Unreachable` result.

Advertisement decoding uses a reverse-engineered layout. Supported earbud reports include relayed case information; unsupported encrypted case-style reports remain unavailable. Do not claim decryption, stable advertiser identity, or successful switching without evidence. Original audio acceptance checks and successful GATT activation remain unverified; consult the latest results before changing that status.

## Commit & Pull Request Guidelines

Use concise, imperative commit subjects describing the change.

Pull requests should explain the purpose, scope, validation performed, and remaining hardware limitations. Link relevant issues when available. Keep changes within the spike's explicit goals; propose scope expansions separately.

Use task-appropriate branch prefixes: `feat/`, `docs/`, `patch/`, or `fix/`. Reuse the current task branch when appropriate and preserve unrelated work already in the checkout.

## Agent Instructions

During the spike, agents may write the program and must explain the APIs and the program as well. Contributors should be able to explain every line, as required by `spikePRD.md`.
