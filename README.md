# airpods2windows

Exploring AirPods Pro 3 connectivity between Windows 11 and an iPhone.
Read [the spike plan](spikePRD.md) for the original audio-switching goals and
[the changelog](changelog.md) for experiments and hardware results.

The single-file [spike.cpp](spike.cpp) currently requests capture reconnect, requests
playback reconnect, observes playback endpoint activation, and then requests a
maintained BLE GATT session. Audio request functions and HFP-first helpers are
active again; the previous standalone classic command dispatch remains commented
out for comparison. Audio routing and five-second switching still need hardware
verification; an active endpoint does not prove audible playback.

## Build on Windows

Install Visual Studio 2022 or newer Build Tools with **Desktop development with C++**
and a recent Windows 10/11 SDK including C++/WinRT headers. In the **x64 Native
Tools Command Prompt**, change to this repository and run:

```bat
cl /nologo /std:c++20 /EHsc /W4 /utf-8 spike.cpp /Fe:spike.exe
spike.exe list
```

The source has been compiled through WSL using Visual Studio 2026 Build Tools.
Library dependencies are declared in the source with `#pragma comment`.
No third-party packages or project generator are needed.

## Standalone BLE advertisement inspector

[`applePodsPro.cpp`](applePodsPro.cpp) is a separate, single-file diagnostic using
[`BluetoothLEAdvertisementWatcher`](https://learn.microsoft.com/en-us/uwp/api/windows.devices.bluetooth.advertisement.bluetoothleadvertisementwatcher?view=winrt-28000).
The BLE protocol permits unpaired advertisement reception, but this application
now verifies/pairs an explicitly selected Windows device before starting its
advertisement watcher. No GATT session is required.
Use Windows 11 and the same C++ tooling described above. In **x64 Native Tools
Command Prompt for Visual Studio**, change to the repository directory and run:

```bat
cl /nologo /std:c++20 /EHsc /W4 /utf-8 applePodsPro.cpp /Fe:applePodsPro.exe
applePodsPro.exe
```

If you do not know the address, omit `--device`/`--connect`:

```bat
applePodsPro.exe 30 pods
```

The program uses `DeviceInformation.FindAllAsync` with
`BluetoothDevice.GetDeviceSelectorFromPairingState(true)` and requests
`System.Devices.Aep.DeviceAddress`. It displays paired classic Bluetooth devices
with numbered names, addresses, and Windows IDs. Enter the desired number, or
`0` to cancel. Even a single result requires selection; the name is only a display
label. Devices lacking valid addresses are reported but cannot be selected.
The selected numeric address and exact Windows device ID feed the existing fresh
pairing check before scanning. The enumeration watchdog ends before the prompt,
so it does not terminate the app while you choose a device.

To list paired devices without selection, pairing, audio requests, or BLE scanning:

```bat
applePodsPro.exe --list-devices
```

`--list-devices` is a standalone mode; it cannot be combined with other arguments.
An empty list is reported normally. The interactive scan command fails if there
are no selectable paired devices, and stops without scanning on cancel/end of
input. This picker lists already paired devices; discovering unknown addresses
of unpaired devices is a different workflow. Explicit `--device`/`--connect`
continues to support attempting pairing of a known unpaired target.

### Discover a Classic device or forget its Windows pairing

To find a Classic address before pairing, put the AirPods into Bluetooth pairing
mode, then run:

```bat
applePodsPro.exe --discover
applePodsPro.exe 60 pods --discover
```

`--discover` runs a **30-second live Classic discovery window** using
`DeviceInformation.CreateWatcher` with
`BluetoothDevice.GetDeviceSelectorFromPairingState(false)`. `Added`, `Updated`, and
`Removed` events refresh the displayed list while discovery is running. The
previous synchronous Win32 inquiry could only print results after it returned;
the watcher provides live changes. Only unpaired, pairable devices that Windows
reports present and not connected are selectable. Already paired devices belong
in `--list-devices` or the default paired picker.

Each changed snapshot shows numbered names, numeric Classic addresses, and exact
Windows IDs. Missing names get a placeholder; missing/invalid addresses are not
selectable. Duplicate addresses are listed once; conflicting Windows IDs for one
address are excluded as ambiguous. Names are display labels, not identity keys.
After 30 seconds, callbacks stop changing the choices, the watcher is stopped,
and a final numbered list is printed. Numbers can change during discovery; make
your selection from the final list. Stopping has a separate five-second wait,
and a 45-second process watchdog bounds startup/stop failures. The watchdog and
watcher end before the selection prompt, which has no time limit.

Select a number to use the existing fresh Windows pairing check/custom pairing
flow, then start the BLE scan. Enter `0` or end input to cancel without pairing or
scanning. An empty result or API failure returns `1`. The default scan lasts 30
seconds; duration, `pods|all|apple` scan modes, and `--aap` remain supported.
Discovery accepts no address filter or BLE member-address list: its purpose is
to observe addresses that are not yet known. For initial pairing, use
`applePodsPro.exe 60 pods --discover` without any address arguments. Supported
reports display their current BLE address and reporting side; unsupported reports
show their addresses and raw payloads. These are nearby candidates until verified.
`--discover` cannot
be combined with `--device`, `--connect`, `--list-devices`, or `--forget`.
Discovery does not issue audio reconnect requests. After pairing, use the displayed
Classic address with `--connect ADDRESS` for a separate reconnect run. Neither
Classic discovery nor pairing automatically maps the earbuds' BLE advertisers.
The live pairing list follows Classic discovery events, not arbitrary BLE
advertisements. BLE scanning begins after selection and successful pairing; its
duration is independent of the fixed 30-second Classic discovery window.

To remove an existing Windows pairing, use the **Classic** address from
`--list-devices` (this command acts immediately on the supplied address):

```bat
applePodsPro.exe --forget F8D3F07868E6
```

`--forget ADDRESS` is standalone: combining it with any other option or positional
argument is rejected before removal. `BluetoothRemoveDevice` removes authentication
and cached service information for that Windows device. Its returned Win32 status
is printed directly; an unknown/not-remembered device returns `1` without claiming
removal. API success (`ERROR_SUCCESS`, or `0`) prints "Windows pairing removed"
and exits `0` without a post-removal enumeration query. API failure returns `1`.
A 30-second watchdog covers only `BluetoothRemoveDevice` and stops when that call
returns; timeout returns `2`, and a Windows operation may still complete afterward.

Forget exits without pairing, audio requests, AAP, or BLE scanning. It affects the
Windows association, not iPhone pairing or an AirPods factory reset. Pair with
Windows again before reconnecting audio. These helpers use `Bthprops.lib`, declared
in the source, so the existing single-file build command is unchanged.

Manual validation: discover with the AirPods in pairing mode, confirm the selected
numeric address, complete Windows consent, and check `--list-devices`. On a device
you intend to unpair, run `--forget ADDRESS`, confirm it is no longer paired in
Windows Settings and `--list-devices`, then discover and pair again. Also check
cancel/end-of-input, no discoverable devices, and an already-forgotten address.

If using this WSL checkout from the Windows command prompt, enter its directory
first (replace the distro/path if your checkout differs):

```bat
pushd \\wsl.localhost\Ubuntu-24.04\home\abdullah\prj\airpods2windows
```

Default: scan Apple proximity-pairing reports for 30 seconds (`pods` mode).
Command format:
`applePodsPro.exe [seconds:1-3600] [pods|all|apple|ADDRESS] [PAIR_ADDRESS,...] [--device CLASSIC_ADDRESS | --connect CLASSIC_ADDRESS]`.
Discovery uses `applePodsPro.exe [seconds:1-3600] [pods|all|apple] --discover`:

```bat
applePodsPro.exe 30 pods --device F8D3F07868E6
applePodsPro.exe 30 all --device F8D3F07868E6
applePodsPro.exe 30 apple --device F8D3F07868E6
applePodsPro.exe 30 F8D3F07868E6 --device F8D3F07868E6
applePodsPro.exe 30 apple --device F8D3F07868E6 > advertisements.txt
```

Before listening, the app uses [Windows.Devices.Enumeration pairing](https://learn.microsoft.com/en-us/windows/apps/develop/devices-sensors/pair-devices)
for the target selected interactively, by `--device`, or by `--connect`. It resolves a known classic
Bluetooth device ID and reads a fresh `DeviceInformation` association endpoint.
If necessary, a `DeviceInformation.CreateWatcher` query discovers that exact
address for up to 30 seconds. Put a new device into Bluetooth pairing mode before
running the command. The app matches numeric address/device ID, never a name.

`DeviceInformation.Pairing.IsPaired` skips pairing when Windows already has the
association. Otherwise `CanPair` is checked and `Pairing.Custom.PairAsync()`
requests `ConfirmOnly` pairing at the default protection level. Its handler
acknowledges that ceremony; Windows still handles the desktop consent dialog.
PIN/password ceremonies are not silently accepted or implemented. Basic
`DeviceInformationPairing.PairAsync` is
[unsupported in desktop apps](https://learn.microsoft.com/en-us/windows/apps/desktop/modernize/winrt-api-desktop-app-support),
so this console program uses the custom path from Microsoft's pairing sample.
The result status and any ceremony HRESULT are printed by name/number.
Only `Paired` or `AlreadyPaired` followed by a fresh `IsPaired` check
permits the BLE watcher to start. Pairing errors, cancellation, missing targets,
or ambiguous discovery stop startup instead of silently scanning. A 120-second
watchdog bounds discovery/pairing/verification, including blocked calls or consent.
A timed-out Windows pairing operation may still finish after the process exits.

If neither target option is given, the paired-device picker is used. Supplying
both options with different addresses is rejected before discovery. Use the classic Bluetooth identity for the
AirPods audio device, not the rotating left/right/case advertisement addresses.
Windows pairing creates a system association; the comma-separated BLE pair-member
list only controls software grouping and is not passed to the pairing API.
`--device` by itself does not issue capture/playback reconnect requests. The scan
filter can still collect other advertisers once the selected target is paired;
pairing does not prove ownership of a random-address broadcast.

To request capture-first audio reconnect before scanning, add
`--connect CLASSIC_ADDRESS` (the option can appear before or after the positional
arguments). For the paired AirPods audio address used in this spike:

```bat
applePodsPro.exe 30 pods --connect F8D3F07868E6
applePodsPro.exe --connect F8D3F07868E6 30 apple
```

The objective is one command that requests laptop audio using the spike's
capture-first experiment, observes playback activation, and then displays BLE
advertisements. `--connect` uses the paired classic Bluetooth address. The scan
filter and optional pair-member list still use current BLE advertising addresses;
the audio target is not used to identify or merge advertisers.

The audio helpers transferred from `spike.cpp` resolve the classic device container,
find matching audio endpoints (including inactive entries), request microphone
reconnect first, and then request playback reconnect without waiting for microphone
activation. Requests traverse the audio topology to `IKsControl` and submit
`KSPROPERTY_ONESHOT_RECONNECT` on `KSPROPSETID_BtAudio`. Capture errors are logged
and playback is still attempted; missing playback endpoints or rejection of every
playback request fails the audio phase. The Windows pairing stage must succeed
before the audio phase. No service enable/disable, default-output change, or
GATT connection is part of this standalone path.

Playback state is polled every 100 ms for up to 30 seconds. A matching active
render endpoint confirms endpoint state, not audible routing or HFP negotiation.
The logs show per-endpoint HRESULTs, actual playback wait, total audio preparation
time, and an already-active warning where appropriate. The original five-second
audio acceptance target remains unchanged. A 60-second watchdog covers the entire
audio phase, including blocked driver calls; it exits the process with `2` if
expired. It cannot cancel requests already accepted by the driver.

The full selected scan duration starts after the audio phase, so a 30-second scan
can take longer overall when reconnect is requested. A normal audio error/activation
timeout still permits scanning for diagnostics and makes the final exit code `1`;
the final summary reports audio and scan results separately. The audio watchdog
does not run during scanning. Scanning without `--connect` sends no audio requests.
The program does not disconnect audio on exit, and successful advertisement
reception does not count as audio success. Keep the earbuds awake/out of a closed
case for pull-to-laptop trials; test case/range failures separately.

In `pods` mode, the Windows
[`BluetoothLEAdvertisementFilter`](https://learn.microsoft.com/en-us/uwp/api/windows.devices.bluetooth.advertisement.bluetoothleadvertisementfilter?view=winrt-28000)
uses a byte pattern for manufacturer AD type `0xFF`, offset `0`, prefix
`4C 00 07` (Apple company ID followed by proximity-pairing type). This filter
applies to individual packets, so unrelated packets and scan responses from the
same device may not appear. Software checks the complete 27-byte manufacturer
payload (`07 19 01 ...`, excluding the company ID) before decoding. Pairing mode
uses a different layout and is rejected. Other proximity
variants, including `07 11`, print raw bytes as unsupported and are not decoded
with guessed offsets. Unsupported/encrypted reports are also counted and grouped
by current address. Raw `all`, `apple`, and address modes remain available.

Research on the [encrypted case format](https://github.com/stuffz/airpods/blob/main/docs/ble.md)
describes `07 11 06` as a case-style header followed by a 16-byte encrypted block.
This program recognizes that shape but has no decryption key and cannot recover
model/battery/state from its ciphertext or prove ownership. It prints these
fields as unavailable. It does not obtain pairing keys or implement decryption.

Supported reports show model name/ID, reporting ear, estimated left/right/case
battery in 10-percent steps, charging flags, ear state, case/lid state and color.
Battery nibbles outside 0–10 mean unknown. The reporting-side bit determines
which battery/charging/ear bits belong to left and right; charging suppresses
contradictory in-ear bits. Fields use the reverse-engineered layout documented
in AirPodsDesktop's [packet definition](https://github.com/SpriteOvO/AirPodsDesktop/blob/master/Source/Core/AppleCP.h)
and [decoder](https://github.com/SpriteOvO/AirPodsDesktop/blob/master/Source/Core/AppleCP.cpp).
That reference maps model `0x2027` to AirPods Pro 3. The layout is not an Apple
public API, and real Pro 3 values still need comparison with the iPhone display.

Observations are grouped by current BLE address with report count, last RSSI,
latest decoded state, and age. To merge reports from addresses you have verified
belong to your Pro 3 pair, supply a comma-separated list (replace examples):

```bat
applePodsPro.exe 30 pods AABBCCDDEEFF,112233445566 --device F8D3F07868E6
```

The merged output now shows the selected Classic address as the parent AirPods
set, with supplied BLE members labeled from each accepted report's reporting-side
bit. List order does not determine left/right. Using the contributor's verified
addresses from the latest discovery run:

```bat
applePodsPro.exe 60 pods 6CD3E52D5AFA,7C4F7ED0E65C --device F8D3F07868E6
```

After both members have supplied accepted reports, the mapping includes:

```text
AirPods set: classic address=f8d3f07868e6 (user-supplied BLE membership; current run only)
  BLE 6cd3e52d5afa: right, last seen ... ms ago
  BLE 7c4f7ed0e65c: left, last seen ... ms ago
```

Each supplied address remains `side unknown; no accepted report` until observed
with a supported Pro 3 model and consistent color. If one address reports both
sides, it is marked `conflicting left/right reports` and subsequent reports from
it cannot update the merged state for that run. Previously accepted battery/state
values keep their original freshness limits. A side label is a historical
observation for this run, with age shown, not a permanent hardware address.

The mapping uses `std::map` keyed by numeric BLE address for reporting-side flags
and last-seen times; the selected `classicAddress` is stored separately. Membership
is supplied explicitly, not learned from shared model, signal strength, or pairing
timing. No mapping file is saved. Addresses from previous runs can rotate; if the
supplied addresses are unseen, run without the list and verify the new candidates
before supplying them. Unsupported encrypted case-style packets are not assigned
to this set. The parent Classic address is not labeled as a case hardware address.

For a hardware check, start with both earbuds in the open case, then remove/wear
the right earbud and repeat for the left. Confirm the reported side labels and
merged charging/in-ear changes match your actions, then return both to the case.
Case battery may be relayed by either earbud and can become unavailable. Use
`--connect F8D3F07868E6` in place of `--device` if you also want audio reconnect.

One report can already contain both earbuds' state. The merged view accepts only
the supplied addresses with Pro 3 model `0x2027` and consistent color; conflicts
are reported. Fresh direct ear reports take priority over relayed ear reports.
Unknown batteries retain earlier known values with their original timestamps;
missing values can be filled by a relayed report. Merged battery and status fields
expire after 15 seconds. The per-address summary remains a historical latest
report with its age rather than claiming stale values are current.

Broadcasts do not establish ownership or expose a usable stable pair ID here.
The scanner therefore does not merge unrelated addresses based on shared model,
color, signal strength, or encrypted payload bytes. Without supplied membership,
it prints unassociated candidates, not "your AirPods." Addresses can rotate;
verify new membership before adding it. Even explicit membership is user-supplied,
not cryptographically authenticated. The earlier observed `07 11` packet is not
evidence of a supported Pro 3 report.

`apple` prints packets containing Apple manufacturer ID `0x004C`, including other
Apple devices; it does not establish that a packet came from your AirPods.
An exact address filter may miss AirPods using another/private LE address. Start
with `all` or `apple`. Keep the AirPods nearby and compare earbud/case states.
The active scanner requests scan responses and enables extended advertisements;
radio/driver support determines which packets Windows can deliver.

In raw modes, each received packet prints timestamp (UTC and WinRT ticks), address/address type,
advertisement type, RSSI, connectable/scannable/directed/scan-response/anonymous
flags, optional transmit power, PHY metadata where supported by the SDK and OS,
local name, advertisement flags, advertised service UUIDs, manufacturer IDs and
payload bytes, and every raw AD data section with its type and bytes. Raw sections
intentionally overlap the decoded fields so unknown service/vendor data remains
visible. It prints every matching event, including repeats, rather than merging
packets or hiding changed values. These are fields available through the watcher,
not a radio packet capture or the device's complete GATT database.

Names, UUIDs, and transmit power may be absent from a packet. No advertised UUIDs
does not mean the device has no GATT services. Raw modes do not interpret Apple
payload bytes; `pods` decodes supported reports without automatically identifying ownership.
It leaves `spike.cpp` connection behavior unchanged.

The scanner stops after the selected duration or an early watcher stop/error,
waits up to five seconds for stop acknowledgment, and prints received/printed
counts plus any packet or watcher errors. Exit `0` means the scan stopped cleanly,
even if no packets matched; `1` means invalid arguments, an API/packet error, or
failure to acknowledge stopping. Output and redirected files use UTF-16.
Pairing/discovery failure or cancellation returns `1` before scanning. A blocked
pairing phase returns `2` after 120 seconds. With `--connect`, an audio failure
also produces exit `1`, and its separate 60-second watchdog returns `2`.

Code explanation: `parseAddress` validates a numeric device filter; the type
helpers label enums; `printBytes` uses `DataReader` to dump buffer bytes;
`printAdvertisement` formats all available packet fields. `printPhy` checks both
SDK and runtime support for newer PHY getters. `ScanState` shares counters and a
stop signal between callbacks and the main thread. `Received` formats each packet
and serializes output under a mutex. `Stopped` records the Bluetooth error and
wakes the timed wait. Automatic event revokers detach callbacks on scope exit;
callbacks capture shared state so an in-flight callback cannot access destroyed
stack variables. `wmain` validates arguments, initializes WinRT, configures and
starts the watcher, waits, stops it, and reports the result. `decodePods` validates
payload boundaries and explicitly extracts byte/nibble/bit fields without casting
to a packed structure. `PairState::merge` applies membership, model/color checks,
direct/relayed precedence and timestamp retention. `printReport` prints one
decoded observation; `printPair` applies freshness checks to the aggregate.
The transferred `Trace`/`Deadline`, `container`, `endpoints`, `request`,
`requestEndpoints`, `requestCaptureFirst`, and `connectAudioFirst` implement and
bound the audio phase just as in the spike, with a pairing check and scan-specific
messages. `findPairingDevice` uses a fresh association-endpoint lookup or bounded
device enumeration. `ensurePaired` checks pairing, awaits the custom Windows pairing
operation, and verifies registration again. Discovery handlers use shared state,
mutex-protected updates, auto-revokers, and a scope guard that stops discovery.
`Deadline` instances are scoped to pairing and audio separately, before BLE scanning.
`enumeratePairedDevices` obtains the paired classic snapshot, validates address
properties and displays choices. `choosePairedDevice` validates the numbered
selection and supports cancellation without side effects. The selected Windows
ID is retained for fresh verification rather than selecting a device by name.


## AAP listening-mode experiment

`applePodsPro.cpp` now has an opt-in `--aap` monitor for Off, Noise Cancellation,
Transparency, and Adaptive. It uses a separate Bluetooth Classic L2CAP channel;
BLE proximity advertisements are not used to infer listening mode. This requires
building, signing, and binding the companion [KMDF driver](aap-driver/README.md)
first. The CLI still builds with the existing single-file `cl` command.

The driver starts from Microsoft's
[bthecho client](https://github.com/microsoft/Windows-driver-samples/tree/d49bb7d72f3651952b2b6e4ad28d14fe2247eb69/bluetooth/bthecho).
It retrieves the selected service's SDP record and requires PSM `0x1001` before
opening an authenticated, encrypted L2CAP channel with incoming queue depth 10.
Published [AAP service observations](https://github.com/mahdi-salmanzade/BeatsBar/blob/main/research/PROTOCOL.md)
identify UUID `74ec2172-0bad-4d01-8f77-997b2be0722a`; the actual Pro 3 service/PSM
has not yet been confirmed here. The driver selects that service UUID; the app
selects its interface by classic-address ancestry and verifies the address again.

After installing the signed driver, use the paired **classic** address from
`--list-devices` (example from this laptop):

```bat
cl /nologo /std:c++20 /EHsc /W4 /utf-8 applePodsPro.cpp /Fe:applePodsPro.exe
applePodsPro.exe 120 pods --device F8D3F07868E6 --aap
applePodsPro.exe 120 pods --device F8D3F07868E6 --aap --aap-reconnect-after 45
```

Omitting `--device` uses the existing paired-device picker. `--aap` can also be
combined with `--connect ADDRESS` or raw scan filters. It is incompatible with
`--list-devices`. `--aap-reconnect-after N` requires `--aap` and accepts 1–3600
seconds; once during the first sufficiently long connected session, it closes
the channel after N seconds and reopens it after two seconds. Choose a scan
long enough for both observation windows. Other connection failures also retry
after two seconds. Pairing is still verified before any AAP attempt.

The app posts a read sized to the negotiated inbound MTU, then sends these as
two separate outbound ACL transfers, in order:

```text
00 00 04 00 01 00 02 00 00 00 00 00 00 00 00 00
04 00 04 00 0F 00 FF FF FE FF
```

The user-supplied reverse-engineered notification format is exactly 11 bytes:

```text
04 00 04 00 09 00 0D [mode] 00 00 00
```

Values `01`, `02`, `03`, and `04` map to Off, Noise Cancellation, Transparency,
and Adaptive. The parser checks the complete length/header/trailer before using
byte 7. Unknown values, unrelated frames, truncated frames, and oversized frames
are ignored. The [LibrePods protocol notes](https://github.com/librepods-org/librepods/blob/main/docs/AAP%20Definitions.md)
provide further reverse-engineering context; these are not Apple API guarantees.
Each driver completion preserves the actual `brb->BufferSize`; user mode reposts
the next read and keeps the mode unknown until a valid notification arrives.

Live output prints each valid mode and its exact frame. The final **AAP summary**
shows connection attempts/failures and per-session frame counts, last observed
mode, and whether NC and Transparency notifications arrived in at least two
sessions. Those are historical observations: disconnect clears the current mode
to unknown. The summary keeps the selected classic identity separate from all
BLE per-address summaries. With no driver or no valid mode notifications,
`--aap` reports unavailable/unknown and returns `1`. Without `--aap`, normal BLE
behavior continues and the summary says listening mode was not requested.
Shutdown cancels/drains pending I/O, closes the channel, and clears the current
mode; each reopen repeats the handshake/subscription. Driver/stack connection
or cancellation waits can extend execution beyond the BLE scan duration.

### Manual listening-mode check

1. Build/sign/install the driver using [its instructions](aap-driver/README.md).
   Confirm the service belongs to the paired classic address. Run the second
   command above with `--aap-reconnect-after 45`.
2. Wait for a session line reporting SDP-confirmed PSM `0x1001` and negotiated
   MTUs. Long-press the stem to select Noise Cancellation and Transparency.
   Confirm these exact received frames:

   ```text
   04 00 04 00 09 00 0D 02 00 00 00
   04 00 04 00 09 00 0D 03 00 00 00
   ```

3. After the deliberate reconnect, confirm a new session and repeated handshake
   and subscription. Long-press through both modes again. Confirm the same two
   frames and both sessions' summary results. Separately test Off and Adaptive
   when enabled on the AirPods.
4. Record firmware, timestamps, MTUs, frames, errors, and audible/iPhone mode
   comparison in `changelog.md`. If silent or unavailable, retain unknown; no
   switching success follows from a channel opening alone.

Validation so far: MSVC `/W4` CLI build, malformed-frame/parser checks, CLI option
checks, paired-device enumeration, and the missing-driver failure summary. The
Debug/x64 driver builds, automatic test signing, and catalog generation now pass
with matching SDK/WDK 28000 on a Windows filesystem copy. Driver installation and
live PSM/mode/stem/reconnect checks remain pending; see the driver README for the
validated commands and WSL packaging limitation.

## Commands

Use the LE address printed by `list` (replace the example). Colon-separated,
hyphen-separated, and 12-digit hexadecimal addresses work.

```bat
spike.exe connect AABBCCDDEEFF
spike.exe info AABBCCDDEEFF
spike.exe disconnect AABBCCDDEEFF
spike.exe toggle AABBCCDDEEFF
spike.exe endpoints AABBCCDDEEFF
```

| Command | Current behavior |
| --- | --- |
| `list` | Enumerates Bluetooth LE association endpoints and prints address, name, ID, and reported connection status. Does not request a connection. |
| `connect ADDRESS` | Requests capture reconnect, requests playback reconnect, waits for playback activation, then requests a maintained GATT session and waits for `Active`. Releases GATT maintenance on exit. |
| `info ADDRESS` | Prints classic device information best effort, runs the audio-then-GATT sequence, then discovers services, characteristics, and descriptors. |
| `disconnect ADDRESS` | Opens the GATT session and clears this process's maintenance request without requesting connection. Does not force a device disconnect. |
| `toggle ADDRESS` | Clears maintenance if the GATT session is already active; otherwise follows the audio-then-GATT connection sequence. |
| `endpoints ADDRESS` | Independently lists all matching audio endpoints, then cache-preferred and live GATT services, characteristics, and descriptors. Reports partial failures. |
| `connect-hfp-first ADDRESS` | Alias for the same capture-first audio preparation followed by GATT used by `connect`. |

Connection and release commands share `runGattCommand`. Connection branches call
`connectAudioFirst` before setting GATT maintenance. `disconnect` and the release
branch of `toggle` bypass audio preparation, so they never initiate audio reconnect.
Windows must already know the supplied LE address through
pairing or discovery. The address is never selected by display name. Classic
pairing and audio connectivity do not prove an accessible LE GATT server exists.
The address must also resolve to the classic device's audio container for this
combined experiment. An LE-only device or different LE/classic addresses may
fail audio mapping; the program does not guess a match by name.

These are one-shot commands. `connect` confirms an active session during the
process lifetime, then clears its request and closes the session. It does not
persist a connection owner for a later CLI invocation. `disconnect` and the
release branch of `toggle` cannot release another process's request or guarantee
physical disconnection; their output explicitly states this limitation. They also
do not disconnect the classic audio connection created by the preparation stage.
Audio may remain connected even when GATT subsequently fails.

## Audio preparation

`connectAudioFirst` maps the supplied address to its classic device container and
finds matching playback endpoints. It uses the earlier HFP-first helper to request
reconnect through each capture endpoint, then immediately requests reconnect
through playback endpoints. Capture lookup/request failures are logged and do
not prevent playback attempts. Missing playback endpoints or failure of every
playback request stops the sequence before GATT maintenance is requested.

Each request traverses the audio endpoint topology to obtain `IKsControl` and
submits `KSPROPERTY_ONESHOT_RECONNECT` in `KSPROPSETID_BtAudio`. This requests an
attempt, not proof of connection or HFP establishment. Playback state is polled
every 100 ms for up to 30 seconds; only observed `DEVICE_STATE_ACTIVE` permits
the GATT maintenance request. Output includes request HRESULTs, actual playback
wait duration, and total audio preparation duration. An already-active endpoint
is reported and is not a valid fresh reconnect timing trial.

## GATT connection and diagnostics

The implementation follows Microsoft's [GATT client guide](https://learn.microsoft.com/en-us/windows/apps/develop/devices-sensors/gatt-client).
`BluetoothLEDevice::FromBluetoothAddressAsync` resolves the exact LE address.
`GattSession::FromDeviceIdAsync(bluetooth.BluetoothDeviceId())` creates the session.
Connection branches check `CanMaintainConnection`, complete audio preparation, set
[`MaintainConnection(true)`](https://learn.microsoft.com/en-us/uwp/api/windows.devices.bluetooth.genericattributeprofile.gattsession.maintainconnection?view=winrt-28000),
and poll `SessionStatus` every 100 ms for up to 45 seconds until `Active`.
The setter requests a connection; it does not confirm completion. The previous
uncached-discovery connection trigger remains commented out.

The connection loop prints actual elapsed milliseconds on success or failure,
using a monotonic clock. Startup and subsequent discovery are excluded. Polling
and API calls can make the measured duration exceed the nominal 45-second limit.
A process watchdog covers blocking API calls: 120 seconds for address-based
commands, 30 seconds for `list`. It exits the process without normal scope cleanup.

`info` queries uncached services, characteristics, and descriptors only after
observing an active session. It prints UUIDs, attribute handles, characteristic
capability flags, communication status, and optional ATT errors. It does not read
characteristic values, write attributes, or subscribe to notifications. Classic
information comes from `BluetoothDevice.DeviceInformation()`; its property bag is
a snapshot, not every possible Windows property. Property values are printed
according to their boxed types, with explicit labels for unsupported types.

`endpoints` is an independent inventory command. It first prints all matching
playback and microphone endpoint IDs, names, direction, and state, including
inactive entries. It then queries the GATT hierarchy twice, clearly labeling
cache-preferred and live uncached results. Cache-preferred GATT queries may
contact the device if Windows has no cached data; cached results can be stale.
See [`BluetoothCacheMode`](https://learn.microsoft.com/en-us/uwp/api/windows.devices.bluetooth.bluetoothcachemode).
No audio reconnect is requested and neither audio activation nor the 45-second
maintained-session wait gates this inventory. GATT discovery itself can request
an LE connection. Audio failures do not prevent GATT inspection, and GATT failures
do not hide audio output. Exit `1` means one or more required live sections were
unavailable/incomplete, not that the device has no endpoints or services.
`CloseOnExit` closes LE devices and visited GATT services. `MaintainedGattSession`
clears maintenance and closes the session on normal or exceptional scope exit.

Protected services may require pairing or access consent. Packaged Windows apps
using these APIs must declare the `bluetooth` capability; this spike is an
unpackaged console application.

Timing lines show total milliseconds since startup and the previous stage's
elapsed time. Standard output uses Windows UTF-16 text mode, including redirected
files, to support Unicode device names.

Exit codes: `0` means the requested enumeration, active-session observation, or
maintenance release completed; `1` means invalid input, unavailable device,
connection wait expiry, or API/discovery failure; `2` means the watchdog expired.
Maintenance release success does not mean the device disconnected.

No automated test suite is configured. Record hardware context, timing, failures,
and unresolved questions in [changelog.md](changelog.md). Original audio
acceptance checks and successful GATT activation remain pending. Production
language selection follows the spike.
