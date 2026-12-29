# AirPods2Windows

Switch AirPods audio between a Windows 11 PC and an iPhone. Connect or release
paired devices and see estimated battery and in-ear status when the app
matches AirPods Pro 3 advertisements.

![AirPods2Windows in light mode with simulated battery readings](design/refs/switcher-light.png)

## Install from source

Pair your AirPods with Windows and your iPhone. On Windows, install Git,
the .NET 11 SDK, and Visual Studio 2026 or 2027 Build Tools with **Desktop
development with C++**, a Windows SDK with C++/WinRT headers, and CMake tools.

Run in Windows PowerShell:

~~~powershell
git clone https://github.com/abzaf/airpods2windows.git
cd airpods2windows
.\update.ps1 -CreateShortcut
~~~

The updater builds, tests, and installs the x64 app in
`build/publish/win-x64`. Keep the entire folder together. To update from
`main`, quit the app from the tray, commit or stash any local changes, and run
`.\update.ps1` from the repository. The updater retains the previous
installation and records the version and commit in `build-info.json`.

| Option | Purpose |
| --- | --- |
| `-Local` | Build the current clean checkout without fetching or switching branches. |
| `-Mock` | Publish a simulated build without the native DLL to `build/publish/mock-win-x64`. |
| `-NoLaunch` | Build, validate, and install without launching. |
| `-Tray` | Launch in the notification area. |
| `-CreateShortcut` | Create a desktop shortcut to the published executable. |

## Use the switcher

- Browse devices by swiping, pressing the arrow keys, or choosing a page dot.
  Select **Use this device** to change the switching target.
- Select **Switch to AirPods** to connect to Windows. To return to your iPhone,
  select **Release from Windows**, then select the AirPods on the iPhone.
- **X** hides the window. Reopen it from the notification-area icon, including
  the overflow area. Right-click the icon for **Quit**.
- For optional sign-in startup, put a shortcut in `shell:startup` with the
  published executable as its target and append `--tray`.

**Current output** marks an active Windows playback endpoint. Check audible
playback to confirm routing.

### Battery and in-ear playback

Battery estimates use 10-percent steps. The app hides missing or stale
readings. Case battery depends on what the earbuds relay.

If readings are unavailable, put both AirPods in the case, close the lid, and
select **Verify AirPods**. Follow the open, close, and reopen prompts. A
successful match applies to the current monitoring session.

With fresh readings and active Windows playback, two matching reports can
confirm ear removal and pause a supported player. Reinsert within 60 seconds to
allow the same session to resume. Playback or session changes can cancel
automatic resume. See the [pairing notes](docs/blockers/pairing-notes.md) for
hardware limitations.

## Build and run

For a local build and publish, run `.\update.ps1 -Local -NoLaunch` from a
clean checkout. For a manual build with Visual Studio 2026:

~~~powershell
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
& $cmake -S . -B build/native -G 'Visual Studio 18 2026' -A x64
& $cmake --build build/native --config Release
dotnet build src/AirPods.Desktop/AirPods.Desktop.csproj -c Release
& .\src\AirPods.Desktop\bin\Release\net11.0\AirPods.Desktop.exe
~~~

Use the corresponding generator for Visual Studio 2027. If an existing CMake
cache was created by a different generator, configure a fresh native build
directory and pass its Release output as `NativeBuildDirectory` to the
managed build.

To publish manually after the native Release build, run:

~~~powershell
dotnet publish src/AirPods.Desktop/AirPods.Desktop.csproj -c Release -r win-x64 --self-contained false -o build/publish/win-x64
~~~

The published app requires the .NET 11 x64 Runtime. Open
`AirPods.Desktop.exe` from that folder and keep `AirPodsNative.dll` alongside it.

### Tests

~~~powershell
& (Join-Path (Split-Path $cmake) 'ctest.exe') --test-dir build/native -C Release --output-on-failure
dotnet run --project tests/desktop-smoke -c Release -- build/desktop-smoke
.\tests\update\UpdateHelpers.Tests.ps1
~~~

The smoke test exercises the actual window with simulated devices and saves
screenshots. Use the [hardware acceptance checks](docs/hardware-validation.md)
for Windows tray behavior, audible routing, and iPhone switching.

## Project layout

- [Desktop](src/AirPods.Desktop) for the Avalonia window and tray icon.
- [Interop](src/AirPods.Interop) for managed native bindings and mock services.
- [Native](src/AirPods.Native) for Windows Bluetooth, audio, and BLE support.
- [Diagnostics](docs/spike/cli-reference.md) for standalone tool commands.
- [Design](design/README.md) for the UI specification and screenshots.
- [Hardware notes](docs/spike/spike-notes.md) and [history](docs/history) for
  validation results, earlier experiments, and archived plans.
- [Release workflow](docs/releases.md) and [changelog](changelog.md) for
  distribution and changes.

## License

AirPods2Windows is licensed under [GNU GPL version 3 only](LICENSE).
