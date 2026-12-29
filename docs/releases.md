# Release workflow

Follow [AGENTS.md](../AGENTS.md). The initial development version is
`0.1.0-alpha.1`; it is not a published release until its Git tag and GitHub
Release exist. The native DLL API version is independent of application SemVer.

## Develop and test

1. Branch from the latest reviewed `main` with a task prefix.
2. Make focused changes and add user-facing entries under
   [Unreleased](../changelog.md#unreleased).
3. Build and test the branch. Windows CI runs the native tests, desktop smoke
   checks, updater helper tests and a staged x64 publish; physical AirPods
   validation remains manual.
4. Open a PR summarizing evidence and limitations; merge after review.

Use `.\update.ps1 -Local -NoLaunch` from Windows to validate and publish the
current clean branch. Use `-Mock` for a separate simulated build if the C++
toolchain is unavailable.

## Prepare and publish an approved release

- Update `VersionPrefix` and `VersionSuffix` in
  [Directory.Build.props](../Directory.Build.props). Clear the suffix for a
  stable release. The SDK stamps the assembly and Windows file properties.
- Move relevant Unreleased items to a dated version heading in
  `changelog.md`; leave a fresh Unreleased heading.
- Verify native build, CTest, managed smoke checks and the hardware acceptance
  checks in [hardware validation](hardware-validation.md). For a prerelease, document any
  explicitly accepted outstanding hardware checks.
- Merge the reviewed release PR. Verify that the selected commit is on `main`
  and its version matches the intended release tag.
- From the exact clean merged commit, use `.\update.ps1 -Local -NoLaunch` on Windows.
  Verify `build/publish/win-x64/build-info.json`, the executable, and the native
  DLL. Archive the whole publish directory (not the design or diagnostics).
- With maintainer approval, create an annotated Git tag for that exact commit.
  For the first prerelease, for example:

  ~~~powershell
  git tag -a v0.1.0-alpha.1 <verified-main-commit> -m 'AirPods2Windows 0.1.0-alpha.1'
  git push origin v0.1.0-alpha.1
  ~~~

  Replace the placeholder with the verified commit; do not move or reuse tags.
- Create the matching GitHub Release, mark it as a prerelease when appropriate,
  include release notes and attach the tested Windows x64 archive. Do not
  claim physical Windows validation based only on CI or mock tests.

The development updater always targets the latest reviewed `main` by default.
It is not an end-user updater from published release assets; that is future
work. Versioned GitHub Release archives are the eventual end-user install path.
