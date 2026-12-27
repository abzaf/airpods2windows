# Bluetooth switching spike notes

## Compact design specification refinement

Implemented the 380-DIP light utility defined in [the design specification](../../design/README.md).
The headless Avalonia smoke check covers the current-output marker, Tab, Enter,
Space and arrow navigation, the content-width action, Bluetooth-only release,
long names, busy/empty/error states, bounded list overflow, hide/reopen,
and simulated 100% and 150% scaling. The current-output marker remains tied
to the selected pair’s Windows playback endpoint activation.
Physical Windows DPI, chrome, tray, audible routing and switching are pending.

## Compact light desktop UI

The .NET 11 Release desktop build and Avalonia headless smoke assertions
passed on Linux with simulated devices. The checks covered keyboard selection,
button activation, connect and release, the playback-active indication,
Bluetooth-only release, an out-of-range error, and hiding and reopening.
The test captures use the actual Avalonia window content, not Windows non-client
chrome. Windows tray controls, audible playback, reconnect latency and real
AirPods/iPhone switching were not retested.

## Notification-area verification

On Windows 11, the Release build and both native CTest checks passed. The mock
app opened from the tray overflow, restored from minimized, retained live
readings through three hide and reopen cycles, and completed both switch
actions. Quit worked before first open and with the window hidden or visible.
A separate mock check held a switch and a poll in flight. Repeated Quit
stopped polling and waited for both tasks.

File Explorer opened the published x64 app, which enumerated the paired
AirPods. A temporary shortcut opened the published mock in tray-only mode.
Fresh sign-in and physical switching cycles with audible laptop playback and
iPhone reclamation are pending.

## Status

Prepared on 2026-11-15. The agent has written the single-file `spike.cpp` using
C++20, Win32, COM, and C++/WinRT. Windows compilation, paired-device enumeration,
and repeated reconnects are confirmed by the contributor. Remaining hardware
checks are pending. This session
runs on Linux and cannot establish Windows driver or AirPods behavior.

Success means laptop audio plays through the selected AirPods within five
seconds of starting the program. A successful API return alone is insufficient.
Follow [spikePRD.md](spikePRD.md). The revised learning constraint permits agent
implementation and requires an explanation of the program; see
[README.md](README.md#program-explanation).

## Hardware and tooling record

| Item | Value |
| --- | --- |
| Windows 11 version/build | Pending |
| Laptop and Bluetooth adapter/driver version | Pending |
| AirPods model and firmware | AirPods Pro 3 per spec; verify firmware |
| iPhone model and iOS version | Pending |
| Paired to both devices | Pending confirmation |
| Target Bluetooth address | Record locally before testing |
| Windows compiler and SDK versions | Pending |
| Single-file source name | `spike.cpp` |
| Exact build and run commands | In README; Windows verification pending |

## Paired-device enumeration

Use Microsoft's [BluetoothFindFirstDevice documentation](https://learn.microsoft.com/en-us/windows/win32/api/bluetoothapis/nf-bluetoothapis-bluetoothfindfirstdevice)
as the starting point for classic Bluetooth enumeration. Initialize the size
fields of both the search parameters and device-info structures. Search paired
devices without starting an inquiry, print each name and address, and advance
with `BluetoothFindNextDevice`. Close the search using
`BluetoothFindDeviceClose`. Capture `GetLastError` immediately on failure;
distinguish an exhausted enumeration from another error.

Select the AirPods by address, never by display name. This enumeration API does
not discover LE devices; failure to find the target must be investigated rather
than treated as evidence that the AirPods are off.

## Reconnect reference

Inspected [AirPodsDesktop QuickConnect_win.cpp at commit 56b0400](https://github.com/SpriteOvO/AirPodsDesktop/blob/56b04001f75044dbd15507303a9438c71e93c6e4/Source/Core/QuickConnect_win.cpp),
especially `EnumerateAudioEndpoints` and `RequestEndpointReconnect`.

The reference joins paired devices to audio endpoints using container IDs. It
enumerates endpoints in all states, including disconnected ones. A Bluetooth
address therefore needs an explicit mapping to the selected device's container
and endpoints; an address is not an MMDevice endpoint ID.

Its reconnect path is:

1. Initialize COM and obtain the selected `IMMDevice`.
2. Activate `IDeviceTopology`, get connector zero, and follow `GetConnectedTo`.
3. Query `IPart`, obtain its topology, and resolve its device ID through the
   MMDevice enumerator.
4. Activate `IKsControl` on that connected device.
5. Send a `KSPROPERTY` with set `KSPROPSETID_BtAudio`, ID
   `KSPROPERTY_ONESHOT_RECONNECT`, and flag `KSPROPERTY_TYPE_GET` through
   `KsProperty`, with no output payload.

Preserve the GET flag despite the action-like property name. Record HRESULTs
at every stage and release COM resources and allocated strings. This is a
reference implementation, not proof of support on this hardware.

### Contributor explanation before running

Pending: write three or four sentences in your own words explaining the
endpoint mapping, topology traversal, request, and why its return value does
not prove audible playback. Be able to explain every line of your program.

## Fallback and release

The Windows media-session pause was verified with a muted local player. A
second request left the player paused. The simulated GUI completed both
switch actions. Pause and Bluetooth release together still need an AirPods
hardware check.

On the Windows 11 laptop with AirPods Pro 3, the audio-only release and a
Bluetooth-link-only release both allowed a quick reconnect. Releasing the
active audio endpoints before disconnecting the link returned in 321 ms. The
AirPods stayed paired and Windows logged no endpoint reactivation for 60
seconds. Repeating Release while disconnected succeeded. iPhone reclamation
was outside this test.

[BluetoothSetServiceState](https://learn.microsoft.com/en-us/windows/win32/api/bluetoothapis/nf-bluetoothapis-bluetoothsetservicestate)
enables or disables a device service. Microsoft documents that enabling installs
the corresponding driver and disabling removes it. Treat this as a separate,
heavier fallback experiment after recording why reconnect failed. Record its
returned status code directly; do not assume its error contract matches COM.

Microsoft's [disconnect property documentation](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-disconnect)
specifies a GET request with no property payload and warns that success only
indicates an attempt. The program uses this property through the same topology
path as reconnect. Verify that Windows releases the audio connection, then start iPhone
playback and observe reclamation. Do not claim a Windows-only forced return to
the iPhone. Any iOS Shortcut integration requires a separate scope decision.

## Manual run procedure

1. Confirm pairing to both devices and record hardware/tooling above.
2. Build using the README command, enumerate devices, select the target address,
   and verify its endpoint mapping. Record compiler errors before hardware tests.
3. Finish the contributor explanation before running reconnect.
4. Start iPhone music through the AirPods. Start a stopwatch when launching the
   program; record API return time separately from connection and audible audio.
5. Play a laptop YouTube video without manually changing its output destination.
   Record whether audio reaches the AirPods. A manual routing fix is diagnostic,
   not a pass for automatic routing.
6. Request release, start iPhone playback, and record whether it reclaims audio.
7. Repeat the pull/routing/release sequence for three consecutive cycles without
   rebooting or re-pairing.
8. Run the failure cases below. Record actual timeout behavior; a hung call or
   silent success is a failure. A polling deadline alone does not bound a
   synchronous driver call.

## Results

First Windows build attempt: MSVC 14.52.37025 with `/std:c++17` failed with
STL1011 in `<experimental/coroutine>`, included through C++/WinRT. Updated the
build command to `/std:c++20` to select standard coroutine support. Rebuild
verification subsequently succeeded: the contributor ran `spike.exe list` and
observed three paired devices, then ran repeated connects to the AirPods.

### Contributor-reported reconnect results

Five connects reported an active render endpoint after 23,505; 22,649; 22,703;
26,280; and 24,719 ms. All exceed the five-second limit: timing acceptance FAIL.
The contributor confirms audio routes through the AirPods without manually
changing the output: automatic routing PASS for these reported runs.

These are total program timings, not measurements of `KsProperty` alone. The
current source has a 30-second watchdog (changed locally from five seconds);
do not interpret that diagnostic allowance as a change to acceptance criteria.
The contributor confirms the iPhone was actively playing through the AirPods
before every pull and laptop audio also took roughly 23 seconds to become
available. This is an audible handoff delay, not just late reporting by the CLI.
Release/reclamation results remain unknown.
These runs do not establish three complete switching cycles.

Timing diagnostics now print cumulative milliseconds and the delta since the
previous trace point, flushing each line immediately. They cover COM startup,
paired-device enumeration, both WinRT lookups, audio endpoint lookup, each
endpoint's topology traversal and driver property call, and state polling. Each
endpoint request has an index so repeated driver calls can be distinguished.
The last begin marker identifies a blocking stage if the watchdog exits.
The diagnostic build's subsequent Windows results are recorded below.

### Timing diagnostic results

The diagnostic build subsequently compiled after correcting a duplicate local
`status` declaration. The contributor supplied these traces:

| Initial iPhone state | Property call begin / return | Endpoint active | Result |
| --- | --- | --- | --- |
| Playing through AirPods | 73 / 74 ms | 22,901 ms | FAIL: exceeds 5 s; audible audio at 22,901 ms |
| Connected, playback paused | 68 / 70 ms | 23,161 ms | FAIL: exceeds 5 s |
| Bluetooth disabled in Settings | 85 / 87 ms | 21,278 ms | FAIL: exceeds 5 s |

Each trace found one render endpoint. Lookup and topology traversal took less
than 100 ms; the driver request returned in 1–2 ms. Most elapsed time falls
between submitting the request and observing an active render endpoint. These
samples do not establish the underlying cause, but pausing playback or disabling
iPhone Bluetooth did not remove the long delay. Audible timing for the latter
two traces was not reported separately.

Next comparison: measure Windows Settings' Connect action under the same initial
conditions, starting with AirPods awake and disconnected from Windows. Record
time to audible laptop playback as well as the displayed connection state.

### Endpoint inspection and additional pull

The contributor reported another pull while the iPhone was playing through the
AirPods. The driver property call began at 80 ms and returned at 82 ms; the
render endpoint became active at 22,173 ms. Laptop audio played through the
AirPods: reconnect and routing confirmed, five-second timing acceptance FAIL.
The exact time to audible playback was not measured separately for this run.

Endpoint inspection before and after found two matching audio endpoints, but
stdout stopped partway through the first friendly name and both commands
returned to the prompt. No direction or state lines were available to compare.
The likely cause is wide-character output conversion failing on a non-ASCII
character in the friendly name under the default C locale. The source now sets
stdout to Windows UTF-16 text mode before printing. This affects diagnostics,
not the reconnect mechanism; rebuild and Windows output verification are pending.
Redirected stdout from this build is UTF-16 rather than plain ASCII/UTF-8.

Use PASS or FAIL only after observation. For every row, record elapsed time,
the failed API and error code if applicable, actual audio destination, and any
manual intervention. For range failures, record the observed duration since
the spec gives no exact numerical deadline beyond a few seconds.

| Check | Result | Timing / errors / observations |
| --- | --- | --- |
| Cycle 1: pull during iPhone playback within 5 s | NOT RUN | |
| Cycle 1: laptop audio routes to AirPods | NOT RUN | |
| Cycle 1: release and iPhone reclamation | NOT RUN | |
| Cycle 2: pull during iPhone playback within 5 s | NOT RUN | |
| Cycle 2: laptop audio routes to AirPods | NOT RUN | |
| Cycle 2: release and iPhone reclamation | NOT RUN | |
| Cycle 3: pull during iPhone playback within 5 s | NOT RUN | |
| Cycle 3: laptop audio routes to AirPods | NOT RUN | |
| Cycle 3: release and iPhone reclamation | NOT RUN | |
| Closed case: clear failure without hanging | NOT RUN | |
| Out of range: clear failure within a few seconds | NOT RUN | |
| iPhone paused: reconnect behavior | NOT RUN | |
| Not paired: clear instruction to pair first | NOT RUN | |

## HFP-first experiment

Implemented as `spike.exe connect-hfp-first ADDRESS`; hardware trials are NOT RUN.
The updated source compiled successfully on 2026-11-18 using the installed
Visual Studio 2026 Build Tools x64 environment with `/std:c++20 /EHsc /W4 /utf-8`;
MSVC reported no warnings. This confirms compilation, not hardware behavior.
The subsequent cleanup also compiled without warnings using the same flags.
It extracted capture-first requests, centralized COM error formatting, made
render/capture inspection best effort, and moved argument validation ahead of
COM initialization. Invalid-input runtime checks for that build were blocked by
Windows Device Guard; they have not been verified. Hardware checks remain pending.
The hypothesis is that requesting capture reconnect before playback may avoid
the observed 21–23-second delay. Capture lookup uses the selected Bluetooth
address's container ID and all endpoint states, just like render lookup.
The program sends the same topology-based reconnect property through capture
endpoints, then immediately through render endpoints, without waiting for capture
activation. A capture failure does not prevent playback requests; capture success
alone cannot complete the command. The existing 30-second watchdog still applies.

This tests a proxy for HFP initiation, not proof that Windows sent an HFP request.
The [related report](https://community.intel.com/t/bt-headset-20-seconds-connection-delay-in-intel-bluetooth-24-40-11-1-on-ax211/143583/1)
used a hook in Windows' connection flow, which is different from this experiment.
The inspected RFCOMM device reports healthy, but that does not establish that HFP
was requested. Record the Bluetooth radio's own driver/version separately.

1. Build with the README command. Run `endpoints ADDRESS` and retain its output.
2. Before each pull, confirm AirPods are awake, disconnected from Windows, and
   playing from the iPhone. An already-active render endpoint invalidates a trial.
3. Alternate `connect ADDRESS` and `connect-hfp-first ADDRESS` for three trials
   each. Start timing at process launch and retain the complete trace.
4. Record each capture/render request's duration and HRESULT, time until render
   activation, and separately time until laptop audio is audible. Use consistent
   laptop playback and do not manually change the output destination.
5. After each pull, verify stereo playback; then test microphone operation so
   opening a recording application cannot influence the initial connection timing.
6. Run `disconnect ADDRESS`, start iPhone playback, and verify reclamation before
   the next trial. Record any intervention, reboot, or re-pairing.
7. Require three consecutive experimental cycles with audible laptop playback
   within five seconds and successful release/reclamation. Repeat closed-case,
   out-of-range, and paused-iPhone checks; retain their errors and timings.

| Trial | Command | Capture requests / HRESULTs | Render requests / HRESULTs | Render active ms | Audible ms | Stereo / mic | Release / iPhone |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1–3 each | Baseline / HFP-first | NOT RUN | NOT RUN | | | | |

Missing capture endpoints or rejected capture requests mean the proposed mechanism
was not successfully exercised. Accepted requests with the same long delay do
not validate the workaround and do not disprove the broader HFP hypothesis.
Record radio/driver versions and investigate HFP initialization before adding
another workaround. No Bluetooth settings or driver changes are part of this test.

## Conclusions and language decision

- Reconnect support on this hardware: observed in five contributor-reported
  runs, but all reported endpoint timings exceed five seconds.
- Reliability during active iPhone playback: five successful reported pulls,
  with roughly 23 seconds of audible delay; five-second acceptance fails.
- Automatic Windows audio routing: confirmed by contributor for reported runs.
- Release and iPhone reclamation: unknown.
- Fallback needed: unknown; not attempted.
- Production language: deferred until a working spike can be explained.
- C++ is the initial reference-reading candidate, not an established choice.
- Source implementation compiles and runs on Windows per contributor report.
- Exit criteria remain unmet: timing requirement fails; contributor understanding,
  complete switching cycles, and failure-case observations remain pending.

## Guided verification and playback on AirPods Pro 3

On the Windows laptop, the desktop Verify AirPods flow accepted two candidates
at each of the open, close, and reopen steps and verified both for the session.
With YouTube playing through the AirPods, the contributor confirmed that
removing the right earbud paused playback and reinserting it resumed playback.
Removal and reinsertion latency was not recorded. This run did not establish
how long a verified session remains usable after its advertisers change.
