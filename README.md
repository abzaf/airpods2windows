# AirPods2Windows

A Windows 11 desktop app for switching AirPods playback between a PC and an
iPhone. Pair the AirPods with both devices first.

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
dotnet build AirPods.Desktop/AirPods.Desktop.csproj -c Release
& .\AirPods.Desktop\bin\Release\net11.0\AirPods.Desktop.exe
~~~

The managed build copies the native DLL alongside the application when the DLL
has been built. To try the interface with simulated hardware, run:

~~~powershell
& .\AirPods.Desktop\bin\Release\net11.0\AirPods.Desktop.exe --mock
~~~

Choose the AirPods by name and Bluetooth address. The window checks playback
state while a device is selected. **Refresh** also reloads the paired-device
list. **Connect to Windows** is available when Windows playback is inactive.
**Release from Windows** is available while Windows playback or Bluetooth is
connected. Release asks Windows to pause its current playing media session
before disconnecting the audio endpoints and Bluetooth link. Disconnect
continues if the media app cannot be paused. To switch back, select the AirPods
on your iPhone.

## Live battery and ear status

The app selects your AirPods automatically when there is one paired entry
named AirPods. If there are several, choose the pair you want. The app follows
the Windows light or dark theme and shows the pair's Windows playback
connection while it waits for a matching BLE report.

Battery estimates use 10-percent steps. Case battery appears when relayed by a
supported earbud advertisement. The DLL accepts reports associated with the
selected Windows device container or sent from the pair's matching public
address. The DLL can also recognize address changes if it has an identity key
saved for that pair from an earlier version.

Battery and in-ear status appear automatically when the app receives matching
readings. The app hides missing readings and readings older than 15 seconds.
Changing devices clears the previous pair's readings.

See [pairing notes](docs/blockers/pairing-notes.md) for the retrieval options
and hardware blockers.

Run the decoder checks after the native build with:

~~~powershell
& (Join-Path (Split-Path $cmake) 'ctest.exe') --test-dir build/native -C Release --output-on-failure
~~~

## Components

- **AirPods.Native** builds the x64 DLL. It maps a paired Bluetooth address to
  its Windows audio endpoints and checks playback state. Reconnect requests
  capture before playback and waits only for playback activation. Release
  asks active audio endpoints to disconnect, then verifies that the selected
  device's Bluetooth link is down. Timeouts limit asynchronous lookups and
  polling. A synchronous driver call can take longer.
- **AirPods.Interop** wraps the native C exports, owns the BLE watcher handle,
  and provides simulated devices and BLE readings for UI testing.
- **AirPods.Desktop** is the Avalonia 12 window. It checks selected-device state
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
