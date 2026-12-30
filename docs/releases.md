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
- From the exact clean merged commit, follow [the installer build and test
  procedure](#build-and-test-the-installer) before tagging.
- With maintainer approval, create an annotated Git tag for that exact commit.
  For the first prerelease, for example:

  ~~~powershell
  git tag -a v0.1.0-alpha.1 <verified-main-commit> -m 'AirPods2Windows 0.1.0-alpha.1'
  git push origin v0.1.0-alpha.1
  ~~~

  Replace the placeholder with the verified commit; do not move or reuse tags.
- Create the matching GitHub Release manually with the release notes and the
  tested Velopack Setup executable, `releases.win.json`, and all generated
  `.nupkg` update packages from the same build. Keep the asset names intact.
  Mark prereleases accordingly. Alpha builds check public GitHub releases
  and prereleases. Before shipping a stable build, set the GitHub source
  in `UpdateService` to exclude prereleases.
- Keep the Windows channel and pack ID consistent across releases. Use a
  version higher than the previous release and package from the exact tagged
  commit. The PowerShell updater remains the source-build path.

## Build and test the installer

In native Windows PowerShell, install the matching packaging tool once with
`dotnet tool install --global vpk --version 1.2.161`. Use a clean checkout,
quit the running app, and run:

~~~powershell
.\update.ps1 -Local -NoLaunch

vpk pack --packId AirPods2Windows --packVersion 0.1.0-alpha.1 `
  --packDir .\build\publish\win-x64 --mainExe AirPods.Desktop.exe `
  --framework net11.0-x64-runtime,vcredist145-x64 --outputDir .\build\velopack
~~~

Replace the example version with the value from
[Directory.Build.props](../Directory.Build.props), including any suffix.
Verify the publish directory contains the executable, `AirPodsNative.dll`,
and `build-info.json` for the intended commit.

Run the generated Setup executable from `build/velopack` on Windows 11 x64.
Setup checks for the .NET 11 x64 Runtime and Visual C++ 2026 x64
Redistributable and installs missing prerequisites. Open the installed app,
confirm it lists
the expected devices, and check that hiding, reopening, and quitting from
the tray still work. Confirm the app opens offline and has no update entry
on a fresh install with no staged update.

To validate the upgrade path, use an older installed build and a higher
version listed in the public GitHub release feed. Verify the tray entry appears only
after the download finishes. Quit and reopen without selecting the entry
and confirm the old version still runs. Then choose **Update ready, restart
to apply** and verify the new version launches with working tray controls.
Record which checks used real AirPods and which used simulation.
