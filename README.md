# AirPods2Windows

A Windows 11 desktop app for switching AirPods playback between a PC and an
iPhone. Pair the AirPods with both devices first.

## Update an existing installation

Run from the local repository in native Windows PowerShell. Quit the existing
app from its notification-area menu first (X hides it).

~~~powershell
git switch main
git pull --ff-only origin main
.\update.ps1 -CreateShortcut
~~~

After the first update, use `.\update.ps1` to fetch and fast-forward `main`,
build and test the native and managed components, publish the validated app to
`build/publish/win-x64`, and launch it. The desktop shortcut points to that
stable directory. The updater refuses dirty checkouts or a running switcher,
never force-resets Git, and retains the previous installation as a
`win-x64.previous-*` directory. Delete obsolete backups manually when no longer needed.
`-CreateShortcut` is optional; it will not overwrite a shortcut pointing elsewhere.

| Option | Purpose |
| --- | --- |
| `-Local` | Build the current clean checkout without fetching or switching branches. Useful for PR testing. |
| `-Mock` | Skip the C++ build and publish simulated UI to the separate `build/publish/mock-win-x64` folder. |
| `-NoLaunch` | Build and validate without starting the app. |
| `-Tray` | Start in the notification area rather than opening the window. |
| `-CreateShortcut` | Create a Windows desktop shortcut to the corresponding publish directory. |

The updater requires .NET 11, Git and (for real Bluetooth) Visual Studio C++
Build Tools. It supports the Visual Studio 2026 and 2027 generators; if an
existing CMake cache uses a different generator, configure a fresh native
build directory before retrying. The full commit and version are recorded in
`build-info.json` next to the executable.

See [release workflow](docs/releases.md) for versioning and release preparation.

## Build and run

Use Windows PowerShell from the repository root. Install .NET 11 and Visual
Studio 2026 Build Tools with Desktop development with C++, a Windows SDK with
C++/WinRT headers, and the CMake tools for Windows.

~~~powershell
$vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
& $cmake -S . -B build/native -G 'Visual Studio 18 2026' -A x64
& $cmake --build build/native --config Release
dotnet build src/AirPods.Desktop/AirPods.Desktop.csproj -c Release
& .\src\AirPods.Desktop\bin\Release\net11.0\AirPods.Desktop.exe
~~~

The managed build copies the native DLL alongside the application when the DLL
has been built. To try the interface with simulated hardware, run:

~~~powershell
& .\src\AirPods.Desktop\bin\Release\net11.0\AirPods.Desktop.exe --mock
~~~

Click the AirPods icon in the Windows notification area to open the window.
Look under the taskbar chevron if Windows puts it in the overflow. **X** hides
the window. Right-click the icon for **Open AirPods** or **Quit**.

### Verify AirPods for in-ear playback control

Select the paired AirPods Pro 3 in the desktop app. Put both earbuds in the
case, close the lid, and click **Verify AirPods**. Follow the prompts to open,
close, and reopen the case. A successful match applies to the current monitor
session. If verification fails or the ear readings stop updating, close the
case and use the button to verify again.

With fresh readings for both earbuds, play audio through the AirPods, remove
one earbud, and reinsert it within 60 seconds to check pause and resume.

To capture the lid steps and candidate decisions, launch with a log path in
an existing writable directory. The trace uses candidate numbers in place of
Bluetooth addresses.

~~~powershell
$env:AIRPODS_VERIFICATION_LOG = Join-Path (Get-Location).Path 'build/verify-airpods.log'
& .\src\AirPods.Desktop\bin\Release\net11.0\AirPods.Desktop.exe
~~~

### Publish and launch from File Explorer

After the native Release build above, publish to a folder you can keep in place.
This framework-dependent build requires the .NET 11 x64 Runtime.

~~~powershell
dotnet publish src/AirPods.Desktop/AirPods.Desktop.csproj -c Release -r win-x64 --self-contained false -o build/publish/win-x64
Get-Item build/publish/win-x64/AirPods.Desktop.exe, build/publish/win-x64/AirPodsNative.dll
~~~

Keep the entire publish folder together. Double-click `AirPods.Desktop.exe` in
File Explorer or create a shortcut to it.

To start in the notification area at sign-in, open `shell:startup` from File
Explorer's address bar and place a shortcut there. In the shortcut's
**Target** field, use the full quoted executable path followed by `--tray`,
for example `"C:\Apps\AirPods2Windows\AirPods.Desktop.exe" --tray`. Delete that
shortcut to turn off startup. For a simulated tray-only launch, use
`--tray --mock`.

Choose the AirPods by name and Bluetooth address. The window checks playback
state while a device is selected. **Refresh** also reloads the paired-device
list. The primary switch action is **Switch to AirPods** (or **Connect to
Windows** for another device) when playback is inactive and **Release from
Windows** when playback is active. If Bluetooth
is connected but playback is inactive, **Release from Windows** is also
available as a secondary action. Release asks Windows to pause its current playing media session
before disconnecting the audio endpoints and Bluetooth link. Disconnect
continues if the media app cannot be paused. To switch back, select the AirPods
on your iPhone.

## Live battery and ear status

The app selects your AirPods automatically when there is one paired entry
named AirPods. If there are several, choose the pair you want. The compact
light window marks the selected pair as **Current output** when its Windows
playback endpoint is active (this does not prove it is the default audio output).
It shows live battery and ear status when it receives a matching BLE report.

Battery estimates use 10-percent steps. Case battery appears when relayed by a
supported earbud advertisement. The DLL accepts reports associated with the
selected Windows device container or sent from the pair's matching public
address. The DLL can also recognize address changes if it has an identity key
saved for that pair from an earlier version.

Battery and in-ear status appear automatically when the app receives matching
readings. The app hides missing readings and readings older than 15 seconds.
Changing devices clears the previous pair's readings.

While the selected AirPods' Windows playback endpoint is active, two accepted
advertisements showing a drop from both earbuds in ask Windows to pause its
current media session. Two reports showing both earbuds in again can resume
the same session within 60 seconds of a successful automatic pause. Playback
or session changes reported by Windows cancel automatic resume. Missing or
stale ear readings clear a pending confirmation. Both actions require a
player that supports Windows media controls and leave Bluetooth connected.

See [pairing notes](docs/blockers/pairing-notes.md) for the retrieval options
and hardware blockers.

Run the decoder checks after the native build with:

~~~powershell
& (Join-Path (Split-Path $cmake) 'ctest.exe') --test-dir build/native -C Release --output-on-failure
~~~

## Desktop smoke check

Run the Avalonia headless check from the repository root with .NET 11:

~~~powershell
dotnet run --project tests/desktop-smoke -c Release -- build/desktop-smoke
~~~

It exercises the actual window with simulated paired devices, keyboard
selection (Tab and arrows), activation (Enter and Space), connect/release
(including Bluetooth-only release), busy/empty/error states, long names,
list overflow and hide/reopen. PNG frames at 100% and 150% simulated scaling
are saved in the specified directory. Native Windows chrome and DPI,
tray behavior and real audio routing still require Windows checks.

See the [desktop design specification](design/README.md) for UI tokens and
the design-only references.

## Components

- [AirPods.Native](src/AirPods.Native) builds the x64 DLL. It maps a paired Bluetooth address to
  its Windows audio endpoints and checks playback state. Reconnect requests
  capture before playback and waits only for playback activation. Release
  asks active audio endpoints to disconnect, then verifies that the selected
  device's Bluetooth link is down. Timeouts limit asynchronous lookups and
  polling. A synchronous driver call can take longer.
- [AirPods.Interop](src/AirPods.Interop) wraps the native C exports, owns the BLE watcher handle,
  and provides simulated devices and BLE readings for UI testing.
- [AirPods.Desktop](src/AirPods.Desktop) is the Avalonia 12 window. It checks selected-device state
  every two seconds when the window is open and no switch is running.
- [tools/diagnostics](tools/diagnostics) contains the standalone BLE diagnostics
  source. It shares its decoder with the DLL and builds to
  `build/native/Release/applePodsPro.exe`.
- [tools/legacy](tools/legacy) contains the earlier Win32 prototype. Its
  Windows CLI includes the standalone audio and GATT experiments from
  [the experiment changelog](changelog.md).
- [tests/native](tests/native) contains the CTest programs.
- [docs/spike](docs/spike) contains the original requirements and test results.
  The five-second switching target, audible playback, and iPhone reclamation
  require hardware checks.

See the [CLI reference](docs/spike/cli-reference.md) for standalone diagnostics
and their build and run commands.
