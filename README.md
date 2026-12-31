# AirPods2Windows

AirPods2Windows is a Windows 11 tray app to switch AirPods Pro 3 between
your iPhone and Windows PC. Connect them to your PC from the notification
area, see battery levels, then release them so your iPhone can pick them
back up.

![AirPods2Windows in light mode with simulated paired devices](design/refs/switcher-light.png)
![AirPods2Windows in dark mode with simulated paired devices](design/refs/switcher-dark.png)

AirPods2Windows is an independent project and is not affiliated with Apple.

## Features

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

- AirPods Pro 3 is the only supported model. Other paired AirPods models and
  Bluetooth devices show up in the app but are untested.
- BLE advertisements report battery in 10% steps. Case battery appears when
  the earbuds relay it. Missing or stale readings are hidden, and changes in
  advertising address can interrupt a verified session due to needing a signed certificate
  on Windows to read the AAP payload emitted from the Pros 3 which turns off Secure Boot.
- **Current output** reflects Windows playback endpoint activation. Listen
  through the AirPods to confirm audio routing.

## Install

Download and run the Windows x64 `Setup.exe` from [GitHub Releases](https://github.com/abzaf/airpods2windows/releases).
The installer checks for the required runtimes and installs them if needed.
The installer is unsigned, so Windows SmartScreen may warn when you open it.
If you downloaded it from the project's Releases page, click **More info**,
then **Run anyway**.

The installed app checks for updates at startup and downloads available
updates in the background. When a download is ready, choose **Update ready,
restart to apply** in the tray menu. During the alpha, the app also checks public GitHub
prereleases.

### Start in the tray at sign-in

1. Press **Win+R**, enter `shell:startup`, and press **Enter**.
2. In the Startup folder, right-click an empty spot and choose **New > Shortcut**.
3. Enter this target, with `--tray` outside the quotes:

   ~~~text
   "%LOCALAPPDATA%\AirPods2Windows\current\AirPods.Desktop.exe" --tray
   ~~~

4. Name the shortcut **AirPods2Windows**. Quit the app from the tray, then
   double-click the shortcut to check that it opens in the notification area.

To uninstall, open **Windows Settings > Apps > Installed apps**, find
**AirPods2Windows**, and select **Uninstall**. Delete the shortcut from
`shell:startup` if you created one.

## Use AirPods2Windows

1. Pair your AirPods Pro 3 with Windows and your iPhone. Open AirPods2Windows.
2. Browse to your AirPods and choose **Use this device** if they aren't
   already selected. Choose **Switch to AirPods** to connect to your PC.
3. To listen on your iPhone again, choose **Release from Windows**, then
   select the AirPods on your iPhone.

## Build and run

Use Windows 11 x64 with Git, the .NET 11 SDK, and Visual Studio 2026 Build
Tools. Install the **Desktop development with C++** workload with CMake tools
and a Windows SDK that includes C++/WinRT headers.

In Windows PowerShell, clone and build the app:

~~~powershell
git clone https://github.com/abzaf/airpods2windows.git
cd airpods2windows
.\update.ps1 -Local -CreateShortcut
~~~

The updater builds, tests, and publishes the app to `build/publish/win-x64`.
Keep the publish folder together. Quit the app and use a clean checkout when
rebuilding. Run [the updater](update.ps1) without `-Local` to update from
`main`.

To build manually with Visual Studio 2026, run these commands from the repo root:

~~~powershell
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
& $cmake -S . -B build/native -G 'Visual Studio 18 2026' -A x64
& $cmake --build build/native --config Release
dotnet build src/AirPods.Desktop/AirPods.Desktop.csproj -c Release
& .\src\AirPods.Desktop\bin\Release\net11.0\AirPods.Desktop.exe
~~~

If an existing CMake cache was created by a different generator, configure
a fresh native build directory and pass its Release output as
`NativeBuildDirectory` to the managed build.

To publish manually after the native Release build, run:

~~~powershell
dotnet publish src/AirPods.Desktop/AirPods.Desktop.csproj -c Release -r win-x64 --self-contained false -o build/publish/win-x64
~~~

The published app requires the .NET 11 x64 Runtime. Open
`AirPods.Desktop.exe` from that folder and keep `AirPodsNative.dll` alongside it.

### Tests

From the root of a clean checkout, run the native CTest suite and desktop
smoke test through the updater. Then run the updater helper tests:

~~~powershell
.\update.ps1 -Local -NoLaunch
.\tests\update\UpdateHelpers.Tests.ps1
~~~

The desktop smoke test uses simulated devices and saves screenshots. Use the
[hardware acceptance checks](docs/hardware-validation.md) for Windows tray
behavior, audible routing, and iPhone hand-back.

## Contributing

Report bugs on the [Issues page](https://github.com/abzaf/airpods2windows/issues).
See the [changelog](changelog.md) for release changes.

See the [repository guidelines](AGENTS.md) for architecture and the PR workflow.
Use the [hardware validation checklist](docs/hardware-validation.md) for
physical tests. See [limitations](docs/limitations.md) for supported behavior
and results from earlier approaches.

## License

AirPods2Windows is licensed under [GNU GPL version 3 only](LICENSE).

## FAQ

**Does it work with AirPods Pro 2, AirPods Max, or other models?**
AirPods Pro 3 is the only supported and tested model. Other paired devices
appear in the app but are untested.

**Why is battery or in-ear status sometimes missing?**
Readings show only when the app can match Bluetooth Low Energy
advertisements to your AirPods. If it can't match confidently, it hides the
reading instead of guessing.

**Does it auto-switch like Apple devices?**
No. You connect and release manually from the tray. After release, your
iPhone may reclaim them on its own if it was previously connected.

**Why does Windows SmartScreen warn on install?**
The installer isn't code-signed yet. If you downloaded it from this repo's
Releases page, click **More info**, then **Run anyway**.

**How is this different from Windows Bluetooth settings?**
One tray click instead of digging through Settings, plus battery and in-ear
status when available.
