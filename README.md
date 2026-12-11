# airpods2windows

Exploring audio switching between Windows 11 and an iPhone with AirPods Pro 3.

Read [the spike plan](spikePRD.md) for scope and acceptance checks, then
[the spike notes](spike-notes.md) for API research and the hardware run record.

The single-file [spike.cpp](spike.cpp) is a Windows-only C++20 console experiment.
The source compiles with MSVC on Windows, including the HFP-first experiment.
Repeatable five-second switching and remaining hardware acceptance checks are
pending. Hotkey binding and the production language decision follow the spike.

## Build on Windows

Install Visual Studio 2022 or newer Build Tools with **Desktop development with C++**
and a recent Windows 10/11 SDK including C++/WinRT headers. In the **x64 Native
Tools Command Prompt**, change to this repository and run:

```bat
cl /nologo /std:c++20 /EHsc /W4 /utf-8 spike.cpp /Fe:spike.exe
spike.exe list
```

The source was compiled through WSL using the installed Visual Studio 2026
Build Tools with these compiler flags. Library dependencies are declared in the
source with `#pragma comment`.
No third-party packages or project generator are needed.

### Desktop window

In the same x64 Native Tools Command Prompt, with `spike.exe` already built, run:

```bat
cl /nologo /std:c++20 /EHsc /W4 /utf-8 /DUNICODE /D_UNICODE airpods-ui.cpp /Fe:airpods-ui.exe /link /SUBSYSTEM:WINDOWS
airpods-ui.exe
```

Keep `airpods-ui.exe` and `spike.exe` in the same folder. Pair your AirPods in
Windows Settings, then choose them by name and Bluetooth address in the window.
Use **Connect to Windows** to pull them to the laptop and play audio to verify
the output. Use **Release from Windows**, then start playback on the iPhone.
The window shows the selected device's Windows playback state. It checks when
you choose a device and updates automatically when Windows reports an audio
endpoint change. If Windows notifications are unavailable, it checks every
two seconds while a device is selected. **Refresh** reloads the paired-device
list and checks the selected device again. The selection lasts for the current
session.

The window launches the spike with `CreateProcessW` on a worker thread. It reads
UTF-16 output through a pipe and updates the status as soon as the spike reports
the Windows playback endpoint active or inactive. The exit code controls error
reporting and when the controls are ready for the next command. The 30-second
command deadline also applies in the window. The hardware acceptance target for
pulling to the laptop remains five seconds.

### Console commands

Use the 12-digit Bluetooth address printed by `list` (replace the example):

```bat
spike.exe connect AABBCCDDEEFF
spike.exe connect-hfp-first AABBCCDDEEFF
spike.exe disconnect AABBCCDDEEFF
spike.exe status AABBCCDDEEFF
spike.exe toggle AABBCCDDEEFF
spike.exe endpoints AABBCCDDEEFF
```

`status` reports whether the selected device has an active Windows playback
endpoint. It reads state without sending a switch request. Connect and release
check state again and skip the driver request when it already matches.

`endpoints` lists every Windows audio endpoint matched to the selected Bluetooth
device's container: playback and microphone, including disabled, unplugged, and
not-present entries. It prints each endpoint's friendly name, ID, direction, and
state without sending a connect/disconnect request. These are Windows audio
endpoints, not an enumeration of every Bluetooth service or COM interface.

Colon-separated and hyphen-separated addresses also work. Pair the AirPods in
Windows Settings first. `toggle` disconnects if a matching render endpoint is
active, and otherwise requests reconnect. Start iPhone playback after releasing.

`connect-hfp-first` is an experimental comparison with `connect`. It enumerates
the same container's microphone endpoints and requests reconnect on each before
requesting playback, without waiting for microphone activation. Missing capture
endpoints or rejected capture requests are logged and playback is still attempted.
Only accepted render requests and observed render activation determine completion.
Each request prints its direction, endpoint ID, timing stages, and property HRESULT.
This may not trigger HFP in the same way as Windows' internal connection flow.
Follow the comparison procedure in [spike-notes.md](spike-notes.md#hfp-first-experiment).

Timing lines show total milliseconds since startup and milliseconds since the
previous line. Each stage is flushed immediately; copy the entire output when
investigating slow handoff. Endpoint requests are numbered and separate topology
lookup from the driver property call. These diagnostics do not change switching
behavior.

Standard output uses Windows UTF-16 text mode so Unicode device names print
correctly. Redirected output files are UTF-16 as well.

Exit codes: `0` means enumeration, a state check, or a switch succeeded; `1` means
an argument, pairing, mapping, or API error; `2` means the
30-second diagnostic deadline expired. The acceptance requirement remains five
seconds. Timeout terminates the CLI; it cannot cancel work
already accepted by the driver. An active endpoint does not prove audio routing:
run the manual checks in [spike-notes.md](spike-notes.md).

## Program explanation

- `Deadline` runs a watchdog thread. A condition variable lets normal completion
  stop it immediately; otherwise it terminates the process after 30 seconds,
  including when a driver or COM call blocks.
- `paired` enumerates remembered/authenticated classic Bluetooth devices without
  initiating discovery. It closes the enumeration handle on success and errors.
- `address` validates and converts the user's hexadecimal address into the
  numeric form used by the Bluetooth APIs.
- `container` resolves that address through C++/WinRT and reads its device
  container ID. This associates Bluetooth identity with Windows audio identity.
- `endpoints` enumerates render endpoints, including disconnected ones, and
  selects only those with the matching container GUID. It clears each property
  value after reading it.
- `active` checks whether any matched render endpoint is active.
- `request` follows the endpoint connector to the adapter topology and activates
  `IKsControl`. It submits the reconnect or disconnect property with the GET flag
  and no output payload. COM smart pointers release interfaces automatically;
  the topology's allocated device-ID string is freed explicitly.
- `requestEndpoints` labels each endpoint request and catches individual COM
  failures so subsequent endpoints can still be attempted. Capture acceptance
  does not count as render acceptance. The experimental command explicitly uses
  `eCapture` before submitting the usual `eRender` requests; polling stays render-only.
- `printError` formats COM errors consistently. `inspectEndpoints` makes endpoint
  inspection best effort, so diagnostic failures do not stop reconnect attempts.
- `requestCaptureFirst` contains capture lookup, inspection, and requests; it
  returns without waiting for microphone activation.
- `wmain` validates the command and address before initializing COM, confirms
  the address is paired, and reads its playback state. When a switch is needed,
  it submits requests and polls endpoint state every 100 ms. It prints HRESULT
  diagnostics on driver errors and elapsed time on an observed state. Explicit commands also
  allow testing each direction independently of the toggle heuristic.

The spike does not change the default audio destination or use the heavier
service-state fallback. Record routing failures and reconnect errors before
deciding whether either needs another experiment. Generated `.exe` and `.obj`
files are disposable local build outputs. No automated tests are configured.
