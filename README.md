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
list. Use **Connect to Windows** to pull audio, then play something to verify the
output. Use **Release from Windows**, then start playback on the iPhone.

## Live battery and ear status

The app selects your AirPods automatically when there is one paired entry
named AirPods. If there are several, choose the pair you want. The live status
panel starts automatically.

Battery estimates use 10-percent steps. Case battery appears when relayed by a
supported earbud advertisement. The DLL accepts reports associated with the
selected Windows device container or sent from the pair's matching public
address. If Windows cannot associate a private advertiser, choose **Identify my
AirPods** and follow the on-screen steps using your left earbud. Keep the case
closed during the check. When exactly one advertiser follows the sequence,
its reports fill the panel. If that BLE address rotates and Windows cannot
resolve the new one, run the check again.

Unsupported packets and readings older than 15 seconds show as unknown.
The app updates the display while the window is open and stops monitoring
the old pair when you change devices.

Run the decoder checks after the native build with:

~~~powershell
& (Join-Path (Split-Path $cmake) 'ctest.exe') --test-dir build/native -C Release --output-on-failure
~~~

## AAP hardware verification

The standalone `applePodsPro.exe` can open an AAP channel through the companion
Windows driver after a trusted package is bound to the selected AirPods'
**AAP Server** service. Windows must expose interface
`{46935d44-55bb-4da5-a8ac-317b65229011}`. The probe matches the service's remote
Classic address and checks that address again using the driver's connection
information.

The companion driver source is in `aap-driver/` at commit `efd9cff` in the
separate WSL checkout. An exploratory build signed with the WDK test
certificate requires a Windows test environment configured to trust it.
Verify a live AAP session and its notification data before using AAP as the
source of case and in-ear status in Avalonia.

## Components

- **AirPods.Native** builds the x64 DLL. It maps a paired Bluetooth address to
  its Windows audio endpoints, checks playback state, and skips switch requests
  when state already matches. Reconnect requests capture before playback and
  waits only for playback activation. A timeout limits asynchronous lookups
  and endpoint polling. A synchronous driver call can take longer.
- **AirPods.Interop** wraps the native C exports, owns the BLE watcher handle,
  and provides simulated devices and BLE readings for UI testing.
- **AirPods.Desktop** is the Avalonia 12 window. It checks selected-device state
  every two seconds when the window is open and no switch is running.
- **applePodsPro.cpp** is the standalone BLE discovery and diagnostics program
  imported from commit `efd9cff`. It shares its advertisement decoder and pair
  aggregation with the DLL. The native build also produces
  `build/native/Release/applePodsPro.exe`.

The original CLI and Win32 window are available at Git commit `ce94d96`.
See [the spike notes](spike-notes.md) for earlier results. The five-second
switching target, audible playback, and iPhone reclamation require hardware
checks.
