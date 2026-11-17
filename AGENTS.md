# Repository Guidelines

## Project Structure & Scope

This repository is currently a documentation-only starting point for switching AirPods Pro 3 audio between Windows 11 and an iPhone.

- `README.md`: brief project introduction.
- `spikePRD.md`: current scope, hardware constraints, acceptance checks, and exploratory spike plan. Read it before contributing.
- `spike-notes.md`: planned record of spike results and the subsequent language decision; it does not exist yet.

There are no source, test, or asset directories yet. Keep the exploratory program to a single file as specified in the spike plan. Choose the production language and layout after recording the spike results.

## Build, Test, and Development Commands

No build system, dependency manifest, runnable application, formatter, or automated test suite is configured. Do not assume commands such as `npm test` or `make build` exist.

Useful repository checks:

- `git status --short`: review changed and untracked files.
- `git diff --check`: check tracked changes for whitespace errors.
- `git diff`: inspect tracked edits before committing; review new files separately.

When tooling is introduced, document the exact build and run commands in `README.md`. Hardware validation requires the Windows 11 laptop, AirPods, and iPhone described in the spike plan.

## Coding Style & Naming Conventions

Keep Markdown concise, with descriptive headings, fenced command examples, and relative file references. Follow the existing documentation style.

No language-specific indentation or naming standard has been selected. Once the spike establishes a language, document its conventions and formatting tools alongside the first maintained implementation. Identify Bluetooth devices by address rather than display name.

## Testing Guidelines

Use the manual pass/fail acceptance checks in `spikePRD.md`: pull to the laptop within five seconds, verify audio routing, release to the iPhone, report in-case failure, and complete three consecutive switching cycles. Also record out-of-range and active-iPhone-playback behavior.

Record timings, errors, hardware context, and unresolved questions in `spike-notes.md`. There is no automated coverage threshold or test naming convention yet.

## Commit & Pull Request Guidelines

Git history contains only `Initial commit`, so no established commit convention exists. Use concise, imperative subjects describing the change.

Pull requests should explain the purpose, scope, validation performed, and remaining hardware limitations. Link relevant issues when available. Keep changes within the spike's explicit goals; propose scope expansions separately.

The branch should precede with feat/, docs/, patch/, fix/ depending on the task being worked. branch creation goes by task and if creation of a branch is relevant.
## Agent Instructions

During the spike, agents may write the program and must explain the APIs and the program as well. Contributors should be able to explain every line, as required by `spikePRD.md`.
