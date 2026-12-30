# AirPods2Windows

AirPods2Windows is a Windows 11 tray app for switching AirPods Pro 3 audio
between your PC and iPhone.

![AirPods2Windows in light mode with simulated paired devices](design/refs/switcher-light.png)
![AirPods2Windows in dark mode with simulated paired devices](design/refs/switcher-dark.png)

AirPods2Windows is an independent project and is not affiliated with Apple.

## Features

- Choose **Use this device** to select a paired device. Choose **Switch to
  AirPods** or **Connect to Windows** to connect to the PC. To switch back,
  choose **Release from Windows**, then select the AirPods on your iPhone.
- Open the switcher from the Windows notification area. **X** hides the
  window, and **Quit** on the tray menu exits the app.
- Battery and in-ear readings appear only when the app matches Bluetooth Low
  Energy (BLE) advertisements to your selected AirPods Pro 3. If readings are
  unavailable, put both earbuds in the case, close the lid, select **Verify**,
  and follow the open, close, and reopen prompts. Guided verification applies
  to the current monitoring session.
- With fresh in-ear readings and a supported Windows media player, removing an
  earbud can pause playback. Reinserting it within 60 seconds can resume the
  same media session.

## Known limits

- AirPods Pro 3 is the only supported AirPods model. Pair the earbuds in
  Windows and on the iPhone before using the app.
- BLE advertisements report battery in 10% steps. Case battery appears when
  the earbuds relay it. Missing or stale readings are hidden, and changes in
  advertising address can interrupt a verified session.
- **Current output** reflects Windows playback endpoint activation. Listen
  through the AirPods to confirm audio routing. Switching latency and iPhone
  reclamation still need repeatable hardware validation.

## Install

Download and run the Windows x64 `Setup.exe` from [GitHub Releases](https://github.com/abzaf/airpods2windows/releases).
The installer checks for the required runtimes and installs them if needed.
Windows SmartScreen may warn when you open Setup because the installer is unsigned.

The installed app checks for updates at startup and downloads available
updates in the background. When a download is ready, choose **Update ready,
restart to apply** in the tray menu. During the alpha, the app also checks public GitHub
prereleases.

### Install from source

Use Windows 11 x64 with Git, the .NET 11 SDK, and Visual Studio 2026 or 2027
Build Tools. Install the **Desktop development with C++** workload with CMake
tools and a Windows SDK that includes C++/WinRT headers.

Clone the repository once:

~~~powershell
git clone https://github.com/abzaf/airpods2windows.git
cd airpods2windows
~~~

From the checkout, this one command builds and tests the app, publishes it,
and creates a desktop shortcut:

~~~powershell
.\update.ps1 -CreateShortcut
~~~

Run the command in native Windows PowerShell. The framework-dependent x64 app
is published to `build/publish/win-x64` and uses the .NET 11 x64 Runtime.
Keep the publish folder together. To update from `main`, quit the app, commit
or stash local changes, then run [the updater](update.ps1) again.

To start in the tray at sign-in, put a shortcut to the published app in
`shell:startup` and append `--tray` to the shortcut target.

## Build and run

With the prerequisites above, run `.\update.ps1 -Local -NoLaunch` from a
clean checkout to build, test, and publish that revision. To build manually
with Visual Studio 2026:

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

## Contributing

See the [repository guidelines](AGENTS.md) for architecture and the PR workflow.
Use the [hardware validation checklist](docs/hardware-validation.md) for
physical tests. See [limitations](docs/limitations.md) for supported behavior
and results from earlier approaches.

## License

AirPods2Windows is licensed under [GNU GPL version 3 only](LICENSE).
