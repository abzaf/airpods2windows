# Changelog

Project changes and experimental evidence, with the latest observations first.
Migrated from the original spike notes on 2026-11-21. Historical entries retain
behavior, validation, and pending checks as recorded at that stage; later entries
supersede them. Entry order follows development sequence where exact dates were
not recorded. Dates inside entries identify the recorded validation runs.
See [README.md](README.md) for current commands and [spikePRD.md](spikePRD.md)
for the original audio-switching acceptance checks.

## Current status

- Two standalone Windows C++20 experiments exist: `spike.cpp` for audio/GATT
  diagnostics and `applePodsPro.cpp` for pairing, optional audio reconnect, and
  advertisement inspection. Builds use MSVC, Win32/COM, and C++/WinRT.
- Earlier contributor trials confirmed audio reconnect and automatic routing,
  but observed roughly 21–26-second endpoint activation, failing the five-second
  requirement. Complete release/reclamation cycles remain unverified.
- GATT maintenance has not reached `Active` in the recorded AirPods trials;
  service inventory returned `Unreachable`. Audio connectivity and readable
  broadcasts do not establish GATT connectivity.
- The contributor's latest logs confirm Classic discovery of the unpaired AirPods,
  successful custom pairing, fresh pairing verification, and supported proximity
  advertisement decoding.
- Supported earbud reports contain left/right battery and state plus relayed case
  information. Separate encrypted case-style reports remain undecoded and
  unassociated. Battery estimates and state interpretation still need comparison
  with the iPhone; BLE ownership/rotation resolution is not implemented.
- AAP listening-mode user-mode code and a bthecho-derived KMDF companion are now
  present; driver Debug/x64 builds, test signing, and catalog generation now pass.
  Driver installation, live mode notifications, and reconnect verification remain
  pending.
- Production language/layout and UI remain undecided. `brainstorm.txt` records
  human-maintained ideas and direction; those ideas are not implemented features.

## 2026-11-30 — Handoff for the next session

Continue from branch `feat/bluetooth-device-information`. Read `AGENTS.md`,
`brainstorm.txt`, `spikePRD.md`, the root README, and current status above first.
Human notes are included unchanged; agents must not edit `brainstorm.txt`.

Current implementation is a self-contained Windows C++20 CLI. `--discover`
accepts no address inputs, shows a live Classic unpaired-device list for 30
seconds, then asks for selection and pairs before the separate BLE scan.
Use `applePodsPro.exe 60 pods --discover` on Windows. The `60` controls only the
post-pairing BLE scan. Classic discovery updates come from Windows device events,
not arbitrary BLE advertisements. `--forget ADDRESS` trusts successful
`BluetoothRemoveDevice` completion; its watchdog covers only that call.

The selected Classic address is the parent identity for explicit, per-run BLE
membership mappings. Reporting-side bits label verified member addresses left or
right. Mapping ownership is not automatic, nothing is persisted, and encrypted
case-style advertisers remain unassociated. Previously observed BLE addresses can
rotate; do not hardcode them or label the Classic identity as a case hardware
address. The latest 30-second watcher build passed MSVC `/W4`; a live empty-list
run measured 30,088 ms. The contributor still needs to test live arrivals and
pairing through that latest picker. Earlier discovery/custom pairing, forget,
and audible audio reconnect were verified in contributor runs; detailed evidence
and limitations are recorded below. Temporary validation harnesses were in `/tmp`
and are not part of this checkpoint.

Latest discussion explored future work, not an implemented or automatically
authorized next feature: persist verified membership with provenance/timestamps;
investigate retrieving identity-resolving and encryption keys over an authenticated
AirPods control channel; resolve earbud address rotation with identity evidence;
and separately validate encrypted case decoding/association. Research starting
points: [LibrePods key handling](https://github.com/librepods-org/librepods/blob/main/linux/main.cpp)
and [AirPods BLE identity research](https://github.com/stuffz/airpods/blob/main/docs/ble.md#keys-and-device-identity).
These are reverse-engineered implementations, not proof on this Pro 3/Windows
setup. AAP transport is still unverified on hardware. The companion driver sources
are in `aap-driver/`; build/signing/package validation passed previously, but the
driver is not installed and Secure Boot blocks the current test-signing route.
No boot-policy, signing-policy, or driver-installation changes are authorized by
this handoff. Cloud work can inspect/edit source; compilation and actual Bluetooth
validation require a Windows environment and the physical AirPods/laptop.

## 2026-11-30 — Live Classic discovery for 30 seconds

At the contributor's request, replaced the blocking 10.24-second Classic Win32
inquiry with a Classic `DeviceInformation.CreateWatcher` and a fixed 30-second
observation window. The contributor clarified that the list should update live
and pairing should wait for user selection. Added/Updated/Removed handlers maintain
Windows endpoint objects under a shared-state mutex and reprint only changed
snapshots. Choices require unpaired, pairable, present, disconnected devices and
valid numeric addresses; ambiguous Windows identities for one address are excluded.
The exact selected Windows ID is retained for the existing fresh pairing check.

At window end, discovery updates are frozen, watcher shutdown is acknowledged
within a separate five-second wait, and the final list is printed for selection.
No pairing occurs during discovery. Auto-revokers, a stop scope guard, shared
callback state, and a 45-second startup/stop watchdog bound callback lifetimes and
blocked operations; no watchdog runs during the selection prompt. Early stops and
callback errors fail explicitly. BLE advertisements do not identify Classic
pairing candidates; the separate BLE scan still starts after selected-device
pairing. README documents timing, live snapshots, and final numbering.

Validation: MSVC x64 `/std:c++20 /EHsc /W4 /utf-8` build passed without warnings.
A live Windows run completed discovery at 30,088 ms (30.71 seconds including
process startup/shutdown), stopped cleanly, and printed the final empty list;
no pairable unpaired devices were available, so no pairing or scan started.
Paired-device listing and rejection of address lists with `--discover` passed.
Whitespace checks passed for affected files. Live device arrival/name/presence
updates, final selection/cancellation with nonempty results, and pairing through
the new watcher picker remain contributor hardware checks.

## 2026-11-30 — Discovery picker shows only new unpaired devices

Changed Classic inquiry to request unknown devices only, with authenticated,
remembered, and connected return flags disabled. The result picker also filters
those three flags explicitly, preventing cached paired entries from appearing.
The existing numbered prompt still requires the contributor to select a device
before pairing; `0`/end-of-input cancels. Empty results report no new unpaired
devices and return `1` without pairing or scanning. Existing paired-device listing
and the default paired picker remain available. README documents the new filter.

Validation: Windows MSVC x64 build passed with `/std:c++20 /EHsc /W4 /utf-8`
without warnings. Live discovery completed in 10,366 ms and displayed one unknown
device with remembered/authenticated/connected all false; the previously listed
saved pairings did not appear. Selecting `0` canceled before pairing/scanning.
`--list-devices` still passed. No device was paired or removed during validation.
Whitespace checks passed for the affected files. Selecting and pairing the
AirPods through this filtered picker remains a contributor hardware check.

## 2026-11-30 — Discovery accepts no address inputs

At the contributor's request, `--discover` now rejects positional BLE membership
lists and exact-address scan filters before inquiry, pairing, or scanning. It
continues to reject explicit `--device`/`--connect` targets. The intended initial
pairing command is `applePodsPro.exe 60 pods --discover`: choose the Classic
device, pair, then observe unknown BLE addresses and reporting sides. Supported
unfiltered modes are `pods`, `all`, and `apple`. Discovery output no longer
suggests supplying member addresses during discovery. Nearby BLE observations
remain candidates; no automatic ownership or case-address association is inferred.
Explicit membership/mapping remains available outside discovery mode.

Validation: MSVC x64 `/std:c++20 /EHsc /W4 /utf-8` build passed without warnings.
Windows CLI checks passed for rejected discovery member lists, exact-address
filters, and explicit Classic targets. `60 pods --discover` completed inquiry
and accepted selection cancellation, exiting `0` without pairing or scanning.
Whitespace checks passed for the affected files. No device pairing was changed.

## 2026-11-29 — Per-run Classic identity and earbud advertiser mapping

The selected Classic address is now stored as `PairState::classicAddress` and
shown as the parent AirPods set in the live merged output and final summary.
Only user-supplied BLE members can acquire observed left/right roles, based on
supported Pro 3 reports with consistent color. Two `std::map` containers keyed by
numeric BLE address store reporting-side flags and observation times. Unseen or
rejected members remain side unknown. An address reporting both sides is marked
conflicting and blocked from further merged-state updates for that run; earlier
accepted values retain their existing 15-second expiry. No persistence, automatic
ownership inference, address-rotation resolution, or case-advertiser mapping is
introduced. README includes the contributor's current addresses and hardware steps.

Validation: the interrupted Windows MSVC x64 build completed successfully with
`/std:c++20 /EHsc /W4 /utf-8` and no warnings. A temporary harness extracted the
actual decoder, merge logic, and formatting from `applePodsPro.cpp`; GCC
`-Wall -Wextra -Werror` with AddressSanitizer/UndefinedBehaviorSanitizer passed
checks for explicit membership, parent/side output, unseen members, model/color
rejection, direct-versus-relayed precedence, conflicting side rejection, freshness,
unsupported payload exclusion, and per-run isolation. Leak detection was disabled
for the sandbox environment. Live mapping with the AirPods remains a contributor
hardware check; no device pairing or removal was changed during this validation.

## 2026-11-29 — Contributor confirms discovery and initial pairing

Contributor ran `applePodsPro.exe 60 pods --discover` after forgetting the AirPods.
Classic inquiry completed in 10,375 ms and listed `F8D3F07868E6` with remembered,
authenticated, and connected all false. Selection 3 resolved the exact Windows
device ID, reporting `IsPaired=false; CanPair=true`. Custom ConfirmOnly pairing
returned `Paired (0)`, ceremony HRESULT `0x0`, and fresh pairing was verified at
1,782 ms into the pairing phase. This verifies the previously untested initial
pairing path. No audio reconnect was requested.

The scan received 258 packets with zero packet errors: 119 decoded reports
(64 at `6CD3E52D5AFA`, reporting right; 55 at `7C4F7ED0E65C`, reporting left)
and 139 unsupported reports (two `07 19 07` reports at the selected Classic
address and 137 encrypted case-style `07 11 06` reports at `FE26BCAD5096`).
The supported reports showed charging/in-ear transitions and relayed case battery
around 100% while available; case battery became unknown in right reports while
the earbuds were out. Some left reports relayed right in-ear=false while right
reports indicated in-ear=true, reinforcing direct-report precedence for merging.
Both final ear reports showed approximately 60% batteries, both charging/in-case,
lid open, and lid counter 7 (earlier 6).

The reporter-side field labels current BLE observations; it does not itself link
them to the selected Classic identity. The contributor proposes using these
observations for membership mappings. No mapping was implemented from this log.
`F8D3F07868E6` is the Classic pair identity, not an established case address;
`FE26BCAD5096` remains an unassociated encrypted advertiser. Physical ownership,
case-advertiser membership, and address rotation require explicit verification.

## 2026-11-29 — Report forget success without post-removal enumeration

The contributor's forget log showed `BluetoothRemoveDevice returned 0`, followed
by the old whole-function 30-second watchdog firing. Removal succeeded; the
post-removal verification phase did not finish before the deadline. The exact
blocked call was not instrumented.

Removed the fresh association-enumeration verification loop from
`forgetClassicDevice`. The watchdog now surrounds only `BluetoothRemoveDevice`
and is stopped before its result is printed/handled. Return `0` reports
"Windows pairing removed" and exits successfully; existing not-found/error
handling remains. No pairing or removal was performed during this change's
validation. MSVC x64 compilation with `/std:c++20 /EHsc /W4 /utf-8` passed
without warnings, and whitespace checks passed for the affected files. README
now describes the API-result-based success contract. Live removal with the
revised path remains to be checked by the contributor.

## 2026-11-29 — Classic discovery and Windows forget commands

Added `applePodsPro.exe [scan arguments] --discover`: a Win32 Classic inquiry
includes unknown and remembered devices, deduplicates by numeric address, and
prints name/address plus remembered/authenticated/connected flags. A numbered
selection feeds the existing fresh WinRT pairing check/custom pairing path before
BLE scanning. Inquiry is configured for 10.24 seconds with a 30-second process
watchdog; both search cleanup and the watchdog end before prompting. Cancellation
has no pairing/scan effects. This does not map Classic identity to BLE advertisers
or issue audio reconnect requests. Explicit address targets conflict with discovery.

Added standalone `--forget CLASSIC_ADDRESS`, using `BluetoothRemoveDevice` and
printing its direct Win32 return code. After success, fresh Windows association
queries verify no remaining paired entry for up to five seconds; a separate
30-second watchdog covers the whole operation. Not-found, API errors, and failed
verification return `1`; watchdog expiry returns `2`. Conflicting arguments are
rejected before removal. This removes the Windows association, not iPhone pairing
or an AirPods factory reset. README documents commands, API behavior, and checks.

Validation: Windows MSVC x64 build passed with `/std:c++20 /EHsc /W4 /utf-8`
without warnings. Sixteen invalid CLI cases passed (missing/malformed/duplicate
forget address, standalone conflicts, discovery conflicts/duplicates, invalid scan
duration and pair-membership mode), without entering pairing/audio/removal phases.
Paired-device listing passed. A live Classic inquiry completed in 10,318 ms,
listing three remembered devices including AirPods at `F8D3F07868E6`; selecting
`0` exited cleanly before pairing/scanning. These remembered results do not prove
new-device discovery. No actual device was forgotten during agent validation.
The contributor subsequently confirmed that `--forget` worked on hardware;
the exact output and timing were not supplied. New-device discovery and pairing,
empty discovery, end-of-input, repeated forget/not-found, and re-pairing still need
manual hardware checks.

### Contributor-provided audio and BLE observations

Two supplied runs measured playback activation after 6,449 ms and 3,064 ms of
audio preparation, respectively (initial pairing checks took about 184 ms and
43 ms separately). The contributor confirmed audible laptop routing for the
first run; audible timing was not measured, and routing for the second run was
not explicitly confirmed. The second run's endpoint activation met five seconds,
but this alone does not pass the audible switching acceptance check.

During the second run the contributor removed/reinserted earbuds. Address
`595C370CCF64` produced 48 supported reports: both in-ear in reports 1–22, left
out/right in for 23–36, left in/right out for 37–39, and both in for 40–48.
All reports identified the right reporting ear and included relayed left state;
batteries remained approximately left 80%/right 70%, case battery unknown. The
precise physical removal order and per-report latency were not recorded.
Seven unsupported encrypted case-style reports came from `E5EAEE8C708F`; ownership
remains unknown. Scan ended with zero packet errors. These observations do not
establish an automatic identity mapping, validated case fields, or full repeatable
audio release/reclamation cycles.

## 2026-11-24 — Installation preparation: Secure Boot blocks test-signing route

At the contributor's request to install the driver, rechecked the present AAP
service. Windows returned `AAP Server`, status `OK`, with instance
`BTHENUM\{74EC2172-0BAD-4D01-8F77-997B2BE0722A}_VID&0001004C_PID&2027\9&17E80901&0&F8D3F07868E6_C00000000`.
This confirms the expected AAP service identity for classic address
`F8D3F07868E6`; it does not yet confirm the live SDP PSM or mode notifications.

Read `HKLM\SYSTEM\CurrentControlSet\Control\SecureBoot\State`:
`UEFISecureBootEnabled=1`. The Windows process is not elevated. The normal
self-test-signed driver loading route requires resolving the Secure Boot/test-mode
prerequisite first; no firmware changes or restart were attempted.

Copied the four built package files to
`C:\Users\abdul\Downloads\AirPodsAap-20261124-19363` and verified each file
matches the workspace package by SHA-256. No certificate was imported, no package
was staged in the Windows Driver Store, and no device binding or boot policy
was changed. Installation and hardware AAP checks remain pending.

## 2026-11-24 — SDK/WDK setup complete; driver builds and packaging pass

Confirmed SDK `10.0.28000.0` headers (`um/windows.h`, `shared/sdkddkver.h`) and
`um/x64/kernel32.lib` are now installed alongside the WDK/KMDF files. The prior
installation blockers are resolved.

Built both Debug/x64 projects with Visual Studio 2026 Build Tools using
`/p:WindowsTargetPlatformVersion=10.0.28000.0 /p:WDKBuildFolder=10.0.28000.0`.
The common library and `AirPodsAap.sys` compiled successfully. Packaging on the
WSL UNC share failed when Inf2Cat looked for lowercased paths on its case-sensitive
filesystem. Repeated the same builds on a clean source copy in a unique Windows
Temp directory: both builds and packaging completed with exit `0`. Inf2Cat
reported no signability errors or warnings and generated `airpodsaap.cat`.
MSBuild automatically test-signed the `.sys` and catalog. No source changes
were needed. MSBuild emitted MSB8029 about using a temporary output directory;
these were clean validation builds rather than incremental-build validation.

Copied the generated `.sys`, `.inf`, `.cat`, and public test certificate to the
ignored `aap-driver/bthcli/sys/x64/Debug/windows-package/` directory. Driver build
instructions now include the explicit kit selection and Windows filesystem
requirement. No test certificate was installed as trusted, no driver was bound,
and no signing/security policy was changed by this check. Hardware AAP service/
PSM, mode notifications, reconnect behavior, and Driver Verifier remain pending.

## 2026-11-24 — Later recheck: full WDK present; matching SDK missing

Confirmed Visual Studio driver integration plus WDK `10.0.28000.0` contents:
`Include/10.0.28000.0/km/ntddk.h`, `km/bthddi.h`, WDF/KMDF include versions
through 1.35, and `build/10.0.28000.0` are now installed.

The unqualified common-library build still failed with missing `ntddk.h`.
Retried with both `/p:WindowsTargetPlatformVersion=10.0.28000.0` and
`/p:WDKBuildFolder=10.0.28000.0`; MSBuild then reported MSB8036: Windows SDK
version `10.0.28000.0` was not found. The 28000 kit has no SDK `um/windows.h`,
`shared/sdkddkver.h`, or `um/x64/kernel32.lib`; the full SDK include tree remains
26100. This confirms the WDK installation progressed, with a matching 28000 SDK
still required before building. No system settings or installed packages were
changed during this check. No successful driver build or hardware test is claimed.

## 2026-11-24 — WDK installation recheck: integration present, kit still missing

The Visual Studio 2026 Build Tools x64 platform-toolset directory now contains
`WindowsKernelModeDriver10.0/Toolset.props` and `Toolset.targets`. The previous
MSB8020 missing-toolset failure is resolved.

Retried the documented Debug/x64 common-library build in the Visual Studio
x64 environment. MSBuild reached `clisrv.c` and `connection.c`, but both failed
with C1083 at `common/inc/clisrv.h:26`: cannot open `ntddk.h`. The installed
Windows Kits include tree contains only version `10.0.26100.0`; its kernel-mode
`km` headers and the WDF/KMDF include directory are absent. The full WDK content
is still unavailable to the build despite the installed Visual Studio integration.
The dependent client-driver build was not run after the common-library failure.

No successful driver build, signing, installation, or AAP hardware test is
claimed. No system installation or signing settings were changed by this check.

## 2026-11-23 — AAP listening-mode client and companion driver source

Added a user-authorized Classic L2CAP experiment extending the original spike.
`applePodsPro.cpp --aap` locates the companion device interface under the selected
classic-address ancestor, checks the driver's identity/PSM/MTUs, posts an inbound
MTU-sized read, sends the supplied handshake/subscription as separate writes,
and parses only exact 11-byte listening-mode notifications. Modes 1–4 map to
Off, Noise Cancellation, Transparency, and Adaptive. Invalid/unrelated frames
leave state unchanged; disconnect clears current mode. The summary retains
per-session historical evidence, with separate NC/Transparency receipt flags.
`--aap-reconnect-after N` provides one deliberate reconnect; errors also retry.

Added `aap-driver/`, based on Microsoft's MS-PL bthecho client/common sources at
commit `d49bb7d72f3651952b2b6e4ad28d14fe2247eb69`; provenance, WDK commands,
signing/binding instructions, ABI, lifecycle, and pending checks are documented
there. It queries the AAP service's SDP, rejects PSMs other than `0x1001`, uses
basic `BRB_L2CA_OPEN_CHANNEL`, authenticated/encrypted flags and queue depth 10,
and exposes overlapped reads/writes plus connection information. File open/close
are connect/disconnect operations. The sample's parallel queue permits writes
with a pending read. Completion reports actual BRB byte counts; file cleanup
closes the channel, including process exit. Close clears the saved handle.

### Validation performed

- MSVC x64 / Visual Studio 2026 built the CLI with
  `/std:c++20 /EHsc /W4 /utf-8` without warnings.
- An extracted parser harness passed GCC `-Wall -Wextra -Werror` with AddressSanitizer
  and UndefinedBehaviorSanitizer: every truncated length, all 256 mode-byte values,
  each fixed-byte corruption, empty/null input, and concatenated notifications.
  Leak detection was disabled because LeakSanitizer cannot run under this sandbox's
  tracing; memory/bounds and undefined-behavior instrumentation remained enabled.
- Windows CLI rejected duplicate `--aap`, reconnect without `--aap`, and the
  `--list-devices --aap` combination before pairing/scanning.
- Windows paired-device enumeration returned the AirPods at `F8D3F07868E6`.
- `applePodsPro.exe 1 pods --device F8D3F07868E6 --aap` rechecked
  `IsPaired=true`, skipped pairing, and reported no installed AAP interface.
  Final summary: attempts 1, sessions 0, failures 1, mode unknown, NC/Transparency
  reconnect evidence not verified; exit `1`. BLE scan stopped cleanly with zero
  packet errors. Three unsupported `07 11 08` proximity packets were observed;
  they are not AAP or mode evidence and were not associated with the selected pair.

### Pending / limitations

The documented common-library MSBuild command failed with MSB8020:
`WindowsKernelModeDriver10.0` cannot be found. No WDK/KMDF headers or kernel
driver toolset are installed here. The driver has
**not been compiled, signed, installed, or hardware exercised**. No local evidence
yet confirms this Pro 3's AAP service UUID or PSM, a successful AAP open/handshake,
mode notifications, pending-read cleanup, or mode delivery after reconnect.
These remain required hardware checks, including Driver Verifier and power-off /
process-exit cases. No stem operation or successful switching is claimed.
The companion driver is necessary; the single-file user-mode CLI cannot submit
Bluetooth BRBs directly. Existing audio-switching/GATT acceptance status is unchanged.

## 2026-11-21 — Contributor advertisement results and documentation updates

### Observed

The contributor supplied two consecutive `applePodsPro.exe 30 pods` logs and
selected the AirPods from the paired-device picker in both. Windows enumerated
WH-1000XM4 (`88C9E8E9572C`), JBL Flip 6 (`F85C7EB64EF5`), and the AirPods
(`F8D3F07868E6`). Fresh AirPods information reported `IsPaired=true` and
`CanPair=false`; startup skipped the pairing request. This confirms an existing
Windows association, not that this program performed the original pairing.
Neither command used `--connect`; no audio reconnect or GATT request was made.

The first scan received four unsupported 19-byte `07 11 06` reports at
`FE662DA3E10A`, decoded zero supported reports, and recorded no packet/stop
errors. The second scan received 179 reports: 57 supported reports and 122
unsupported reports, again with zero packet errors and Bluetooth stop error `0`.
Watcher status was `3` (Stopped). Repeated reports are observations, not counts
of distinct devices.

| Current BLE address in second scan | Decoder interpretation | Reports | Last RSSI | Final report age |
| --- | --- | --- | --- | --- |
| `79647999BD16` | Left-reporting Pro 3 advertisement | 26 | -54 dBm | 1,857 ms |
| `79656F44078F` | Right-reporting Pro 3 advertisement | 31 | -59 dBm | 2,646 ms |
| `FE662DA3E10A` | Unsupported encrypted case-style format | 122 | Not supplied in summary | 8,667 ms |

Both supported sources decoded model `0x2027`, color `0`, left battery about
70%, right battery about 80%, both charging, and neither in ear. Their case
fields reported about 50% battery, not charging, both earbuds in case, lid open,
and lid counter `1`. These are decoder interpretations of the supplied logs,
not independently measured physical states or exact battery percentages.

### Interpretation and remaining limits

The case battery/state above came from fields within the supported earbud
advertisements (`07 19 01`), not from decrypting `FE662DA3E10A`. The latter's
`07 11 06` payload changed between scans and remained unsupported. Receiving
122 copies does not expose its encrypted fields or prove it is this pair's case.
The first scan therefore provided no decoded battery/state information; its
absence of supported reports does not establish the physical reason.

Earlier contributor logs used different left/right-reporting addresses:
`46D083A34F83` / `7A8C3C3B0E36`, followed by `490618AD944E` /
`7CBEA8DDB984`. The current logs use the two addresses in the table. These are
observed advertising addresses, not permanent verified earbud identities.
Address changes are consistent with private advertising addresses, but the
program has no identity-resolution keys or automatic cross-scan association.
Complementary side reports and matching fields alone do not prove pair ownership.
Selecting the paired classic device verifies registration; the `pods` scan still
accepts nearby Apple proximity packets without binding them to that selection.

### Documentation

Updated `AGENTS.md` to describe the current sources, Windows build workflow,
validation limits, and address distinctions. Added instructions to read
`brainstorm.txt` for progress/direction, guide ideas in conversation, and leave
its contents human-maintained unless the user explicitly requests edits.
Reorganized the experiment record into this changelog and updated repository
references. Historical evidence is retained below. No executable behavior changed
as part of this documentation update; no new hardware test was run.

## Earlier changes — latest first

The entries below preserve the original experiment narratives. Statements such
as "now", "current", and "pending" describe that entry's implementation stage,
not necessarily today's behavior. In particular, subsequent changes replaced
classic command dispatch, restored audio preparation, separated endpoint
inventory, and added pairing prerequisites to the scanner.

### Paired-device address discovery and selection

Added the requested missing-address workflow using `Windows.Devices.Enumeration`.
When neither `--device` nor `--connect` supplies an address, `applePodsPro` calls
`DeviceInformation.FindAllAsync` with
`BluetoothDevice.GetDeviceSelectorFromPairingState(true)`, requests
`System.Devices.Aep.DeviceAddress` and pairing state, and lists selectable paired
classic Bluetooth devices. Rows contain a number, name, validated numeric address,
and Windows device ID. Missing/invalid address entries are reported and skipped;
selection never relies on the display name. A 30-second enumeration watchdog
ends before prompting, leaving time for the user to read and select a row.

The number picker rejects nonnumeric/out-of-range input and supports `0` or end
of input as cancellation without pairing or BLE scanning. The selected address
and exact Windows ID are retained. `ensurePaired` reads fresh information for
that ID and runs the existing pairing prerequisite before starting the scan.
Explicit target options still bypass selection. `--list-devices` provides the
same enumeration as a standalone read-only command and exits without prompting,
pairing, audio requests, or advertisement scanning. Incompatible arguments are
rejected before enumeration. An empty standalone list exits normally; an empty
interactive candidate set fails with guidance. This lists paired devices only;
it does not discover unknown addresses of unpaired devices or assign random BLE
advertisers to a selected classic identity.

Validation:

- MSVC x64 compiled with `/std:c++20 /EHsc /W4 /utf-8` without warnings.
  `git diff --check` passed.
- `--list-devices` completed in 43 ms and exited `0`. Windows returned WH-1000XM4
  at `88C9E8E9572C` and JBL Flip 6 at `F85C7EB64EF5`. The AirPods were not in the
  paired snapshot, consistent with the preceding pairing-state probes.
- An interactive `1 all` run received `abc`, `9`, then `1` on stdin. It rejected
  the first two entries, selected the exact WH-1000XM4 address/ID, freshly observed
  `IsPaired=true, CanPair=false`, and skipped `PairAsync`. The one-second scan
  received/printed 12 advertisements with no packet/stop errors and exited `0`.
  No audio reconnect was requested. This verifies the earlier untested paired
  skip branch as well as picker-to-scan integration, using an existing paired
  device rather than claiming an AirPods pairing succeeded.
- Selecting `0` exited `0` before pairing or BLE scanning. Combining
  `--list-devices` with positional scan arguments exited `1` before enumeration.
- Reviewed the no-input and empty-list branches; those conditions were not
  present in the successful live selection run. Explicit target pairing and
  audio implementations are retained. Fresh AirPods pairing remains unverified.

Commands and selection/cancellation behavior are documented in README. API basis:
[Windows.Devices.Enumeration](https://learn.microsoft.com/en-us/uwp/api/windows.devices.enumeration)
and [paired-state selector](https://learn.microsoft.com/en-us/uwp/api/windows.devices.bluetooth.bluetoothdevice.getdeviceselectorfrompairingstate).

### Windows pairing before advertisement scanning

At contributor request, pairing is now a startup prerequisite in `applePodsPro`.
Select the classic Bluetooth target with `--device ADDRESS`, or let `--connect`
select it. Both flags together must use the same address. A missing target is
rejected; no device is chosen by name, RSSI, or random advertising address. The
target remains independent of the BLE scan filter and explicit grouping members.
This is application policy: the BLE protocol itself does not require pairing
to receive broadcasts.

`findPairingDevice` resolves a known Bluetooth device ID and uses a fresh
`Windows.Devices.Enumeration.DeviceInformation::CreateFromIdAsync` association
endpoint to read pairing state. A missing ID (including Windows' not-found
HRESULTs) or an unavailable/non-pairable entry falls back to an exact-address
`DeviceInformation::CreateWatcher` query for up to 30 seconds. Added, Updated,
Removed, and Stopped handlers manage shared discovery state. Ambiguous device
IDs, callback failure, early stop, and discovery timeout fail startup. A scope
guard stops discovery, auto-revokers detach handlers, and the returned device
object is re-created separately from callback mutation.

`ensurePaired` skips requests if `Pairing.IsPaired` is true. Otherwise it checks
`CanPair`, calls `Pairing.Custom.PairAsync(ConfirmOnly, Default)`, and prints the
named/numeric result and ceremony HRESULT. The `PairingRequested` handler accepts
only the ConfirmOnly ceremony, following Microsoft's sample; Windows still owns
desktop consent. PIN/password ceremonies are unsupported and not automatically
accepted. Only `Paired`/`AlreadyPaired`
followed by an observed fresh `IsPaired` value within a five-second verification
loop permits startup. A separate 120-second pairing watchdog covers lookup,
discovery, consent/API wait, and verification. Errors/cancellation return `1`
without constructing or starting the BLE advertisement watcher; watchdog expiry
returns `2`. Pairing operations accepted by Windows may still complete after an
abrupt process timeout. No unpair, service-state reset, or lower-protection retry
is added. Successful pairing precedes the optional capture-first reconnect phase.

Validation on 2026-11-20:

- MSVC x64 compiled the added enumeration/pairing flow with
  `/std:c++20 /EHsc /W4 /utf-8` without warnings. `git diff --check` passed.
- Missing target and mismatched `--device`/`--connect` values exited `1` before
  any discovery/pairing/audio/advertisement request.
- The AirPods target currently reported `IsPaired=false`, `CanPair=true`.
  A temporary read-only probe independently confirmed the same state through
  `BluetoothDevice.DeviceInformation` and fresh enumeration AEP information.
  This differs from earlier runs; no unpair operation was performed by this code.
- An initial full enumeration took about 30 seconds; it was replaced with the
  fast fresh-ID path. The initial basic-pairing target run reached `PairAsync` at 251 ms and
  received `Failed (19)` at 368 ms, then exited `1` without starting the BLE
  watcher. The underlying Windows failure reason is not supplied by this status;
  no successful new-device pairing is claimed. Actual device pairing mode and
  consent-dialog state were not observed.
- Follow-up research found that Microsoft lists basic
  `DeviceInformationPairing.PairAsync` as unsupported in desktop apps. Replaced
  it with `Pairing.Custom.PairAsync(ConfirmOnly, Default)` and the handler above,
  matching the documented desktop/sample ceremony. The final custom-pairing
  build passed without warnings. A target run reached the custom call at 30 ms
  and returned `AuthenticationNotAllowed (8)` at 582 ms, before any ceremony was
  delivered (`kind=-1`, no handler HRESULT error). It exited `1` and did not
  start advertisement scanning. This is a reported Windows authentication
  rejection, not a successful pairing or proof of the peer's current mode.
- A missing test target initially exposed a not-found HRESULT before discovery.
  The fallback now handles that condition. Retesting reached targeted device
  discovery and expired after 30 seconds with a clear not-discoverable/pairable
  message, exit `1`, and no BLE advertisement scan.

Fresh-pair success, consent/cancellation, access denial, already-paired skip,
post-pair verification and subsequent scan/reconnect still need interactive
Windows hardware observations. The code contains these branches, but the runs
above verify only the observed failure/validation paths. Put a new target into
Bluetooth pairing mode and complete Windows consent when running the documented
Developer Command Prompt commands. README includes the required target option,
the new startup order, timeout/exit semantics, and the distinction between OS
pairing and software grouping. Basis: Microsoft's
[pair-devices guide](https://learn.microsoft.com/en-us/windows/apps/develop/devices-sensors/pair-devices),
[desktop API restrictions](https://learn.microsoft.com/en-us/windows/apps/desktop/modernize/winrt-api-desktop-app-support),
and [custom pairing sample](https://github.com/microsoft/Windows-universal-samples/blob/main/Samples/DeviceEnumerationAndPairing/cppwinrt/Scenario9_CustomPairDevice.cpp).

### Objective and plan: capture-first reconnect in applePodsPro

Objective: use one standalone executable to request laptop audio for the paired
AirPods with the spike's capture-first reconnect experiment, observe playback
activation, and then display the existing advertisement/decode/group/merge output.
This transfers the working API sequence; it does not assert that a capture request
negotiates HFP, establish GATT, decrypt case payloads, or resolve rotating identities.
The original five-second audible-audio goal remains a separate hardware criterion.

Implementation plan and resulting behavior:

1. Add opt-in `--connect CLASSIC_ADDRESS` to the existing scanner arguments.
   Validate all arguments before any driver mutation. Scans without this option
   remain scan-only, including existing raw and explicit pair-membership modes.
2. Transfer the spike's COM topology/`IKsControl` helpers, device-container mapping,
   all-state endpoint enumeration, capture-first and playback request order,
   per-endpoint error handling, activation polling, timing, and watchdog into
   `applePodsPro.cpp`. Keep the standalone source self-contained. Require the
   classic audio target to be paired and identify it by numeric address/container.
3. Request capture reconnect best effort, request playback reconnect, then require
   an observed active render endpoint within a 30-second polling window. Do not
   wait for capture activation or treat an accepted capture call as audio success.
   Missing render endpoints or rejection of every render request fails audio.
4. Use a 60-second watchdog scoped to audio setup/requests/polling, including
   blocking driver calls. Ordinary connection errors still allow diagnostic BLE
   scanning. A blocked driver watchdog terminates with exit `2` before scanning.
5. Start the full selected scan duration after the audio phase. Report audio
   outcome separately from packet counts. Exit `1` if requested audio failed,
   even when scanning succeeded. Do not infer ownership from the classic address
   or disconnect classic audio when the CLI exits.
6. Document exact Developer Command Prompt commands, dependencies, helper roles,
   failure semantics, and address separation. Build with MSVC, exercise argument
   errors, reconnect-plus-scan and scan-only behavior, and record actual outcomes.

Software completion evidence must cover command routing and validation, retained
decoder behavior, capture-before-playback order, activation gating, independent
scan results, bounded waits, source compilation, and documented commands. Hardware
follow-up should separately record audible routing, active iPhone playback,
already-active endpoints, missing/failed capture, in-case and out-of-range errors,
and three full audio switching cycles. This addition implements reconnect only;
it does not add a release command or claim the original round-trip spike complete.

Validation of this addition:

- Final MSVC x64 build passed with `/std:c++20 /EHsc /W4 /utf-8`, without warnings.
  `git diff --check` passed. The actual pure parser/merge section was recompiled
  in its temporary C++20 harness; orientation, bounds, unknown-value, membership,
  conflict, direct/relayed precedence and freshness checks still passed.
- Missing `--connect` address, duplicate `--connect`, and invalid pair membership
  all exited `1` before any audio request. Option-before-positional validation
  and option-after-positional connection routing were exercised.
- Ran `applePodsPro.exe 3 pods --connect F8D3F07868E6`. Classic resolution and
  pairing checks passed. Both matching audio endpoints were initially unplugged.
  The capture reconnect request completed at 90 ms with HRESULT `0x0`, followed
  by playback at 91 ms with HRESULT `0x0`. Playback did not activate in the
  30,040-ms polling wait; total audio preparation was 30,132 ms. The program then
  ran the full three-second BLE scan, which stopped normally with zero matching
  reports and no scan errors. Final exit was `1`, with a separate audio failure
  summary. Trace order was checked against the requested sequence. Earbud case,
  range, iPhone playback, and audible routing were not observed during this run.
- Ran `applePodsPro.exe 2 all` without `--connect`. No audio preparation appeared;
  18 advertisements were received and printed, no packet/stop errors occurred,
  and exit was `0`. This confirms the original scan-only route still runs.

The software transfer, optional command routing, scan independence, build, and
available runtime failure-path checks are complete. The runtime test is not a
successful hardware reconnect: driver acceptance alone did not activate playback.
Successful fresh pull, audible routing, five-second timing, three cycles,
missing-capture fallback, closed-case/range conditions, blocked-driver watchdog,
and unpaired-target behavior remain hardware follow-up checks. Runtime logs and
the parser harness remain local `/tmp` artifacts rather than repository files.

### Proximity filtering, decoding, and explicit pair association

Extended the standalone scanner at contributor request. Default `pods` mode uses
`BluetoothLEAdvertisementFilter.BytePatterns` for AD type `0xFF`, offset zero,
prefix `4C 00 07`. The filter selects Apple proximity packets rather than every
Apple manufacturer packet. Raw modes remain available. Microsoft documents that
this filters individual packets, so unrelated packets from a matching advertiser
are not automatically included.

The decoder accepts only the established 27-byte `07 19 01` manufacturer payload
(company ID excluded). Byte offsets follow AirPodsDesktop's reverse-engineered
packet definition/decoder: model bytes 3–4, side/status byte 5, battery nibbles
6–7, charging bits 7, lid byte 8, color byte 9. Reporting-ear orientation maps
current/other fields to left/right. Battery estimates have 10-percent resolution;
values above 10 are unknown. Charging masks contradictory ear bits. Model `0x2027`
is named AirPods Pro 3. Real Pro 3 state accuracy still requires hardware comparison.
Pairing-mode and other proximity layouts are not decoded at these offsets.

Reports are grouped by current BLE address with count, last RSSI, latest state,
and age. An optional comma-separated address list in `pods` mode supplies verified
membership for one Pro 3 pair. Only selected addresses with matching model/color
enter the merged view. Fresh direct-ear observations outrank relayed observations;
relayed values can fill missing batteries. Unknown batteries retain known values
without refreshing their timestamps. Merged fields expire after 15 seconds.
Model/color/RSSI or opaque encrypted bytes are never used as an ownership ID.
No confirmed membership was available during this run, so no claim of identifying
or merging the contributor's actual pair is made. Address rotation requires new
verified membership; key-based identity resolution is not implemented.

MSVC x64 final build succeeded with `/std:c++20 /EHsc /W4 /utf-8` without warnings.
Compiled the actual pure parser/merge section in a temporary Linux C++20 harness
with `-Wall -Wextra -Werror`; tests passed for both side mappings, charging/ear
interaction, model endianness, missing battery nibbles, short/incorrect payloads,
pairing-mode rejection, the previously captured 19-byte packet, membership/model/
color rejection, direct versus relayed merging, missing-value preservation and
stale timestamps. The harness and captured scans are temporary `/tmp` artifacts.

A 30-second live `pods` scan exited `0`: four proximity reports from one random
address, no packet/stop errors. All were 19-byte `07 11 06` packets, so no supported
pod reports or battery values were decoded. Research from stuffz/airpods describes
that header as an encrypted case-style format. The scanner reports unavailable
fields and groups these packets by address; it neither decrypts them nor assigns
them to this pair. This validates the Windows prefix filter and format rejection,
not live battery accuracy or ownership association. A final five-second scan of
the final executable also exited `0` with no matching packets and no errors;
the corrected zero-decoded-report message was verified. Unsupported encrypted reports
do not cause a scan error; they are explicitly counted.

Build, invocation, field interpretation, association limits, and protocol source
links are documented in README. Relevant sources:
[Windows advertisement filter](https://learn.microsoft.com/en-us/uwp/api/windows.devices.bluetooth.advertisement.bluetoothleadvertisementfilter),
[packet definition](https://github.com/SpriteOvO/AirPodsDesktop/blob/master/Source/Core/AppleCP.h),
[decoder/model mapping](https://github.com/SpriteOvO/AirPodsDesktop/blob/master/Source/Core/AppleCP.cpp),
[mode distinction](https://github.com/fischejo/airpods-notify/blob/master/doc/proximity_protocol.md),
[encrypted case research](https://github.com/stuffz/airpods/blob/main/docs/ble.md).

### Standalone advertisement watcher

Created `applePodsPro.cpp` as a separate single-file program explicitly requested
by the contributor. It uses `BluetoothLEAdvertisementWatcher` in active scanning
mode with extended advertisements enabled, independently of all `spike.cpp`
connection logic. No GATT session or pairing is required. Default scan is 30
seconds across all nearby advertisers; optional filters select Apple manufacturer
data (`0x004C`) or an exact numeric address. Apple manufacturer data alone does
not identify the contributor's AirPods, and a paired address may differ from a
live/private LE advertising address.

Each matching event prints its timestamp, address and type, advertisement type,
RSSI, connectable/scannable/directed/scan-response/anonymous flags, optional
transmit power, PHY metadata if available, local name, flags, advertised UUIDs,
manufacturer IDs and bytes, and every raw advertisement data section. Repeated
packets are retained. Missing advertised fields are labeled rather than inferred;
this is watcher-exposed advertisement data, not a complete GATT attribute database.
Newer PHY properties have compile-time SDK and runtime OS availability checks.
Shared callback state and a mutex protect counters/output; automatic event
revokers and shared ownership avoid callbacks using destroyed stack variables.
The main thread waits for the duration or a watcher stop, requests stop if needed,
and allows five seconds for acknowledgment before reporting summary/exit status.

Validation on 2026-11-20: MSVC x64 / Visual Studio 2026 Build Tools compiled
`applePodsPro.cpp` using `/std:c++20 /EHsc /W4 /utf-8` without warnings.
Ran `applePodsPro.exe 3 all` through Windows `cmd.exe`; it exited `0`, receiving
and printing 41 advertisements with zero packet errors, watcher status `3`
(Stopped), and Bluetooth stop error `0` (Success). Output included address types,
connectability flags, scan responses, manufacturer/raw AD bytes, and PHY values.
The captured output was kept temporarily under `/tmp`, not added to the repository.
No packet was established to be the contributor's AirPods. Apple-only and exact
address filtering, stop-error paths, extended-advertisement reception, and
unavailable-PHY handling still need runtime observations. Build/run commands and
function explanations are in README; new `.exe`/`.obj` outputs are ignored.

### Independent audio and GATT inventory

Changed `endpoints ADDRESS` to print audio and GATT inventories independently at
contributor request. It lists all matched audio endpoint states first, then
queries GATT services, characteristics, and descriptors in cache-preferred mode
and again in live uncached mode. `printGattAttributes` is shared with `info`.
This inventory bypasses audio reconnect/activation and the maintained-session
wait; discovery itself may request an LE connection. Audio inventory failures
do not prevent GATT inspection. Cache-preferred results are explicitly labeled
as potentially stale and may fall back to the device when cache data is missing.
The summary reports unavailable sections, not an empty service list on failure.
The other commands retain the capture-first audio preparation before GATT.

Validation: MSVC x64 compiled with `/std:c++20 /EHsc /W4 /utf-8` without warnings;
`git diff --check` passed. The rebuilt `endpoints` executed successfully through
Windows `cmd.exe` (Device Guard did not block this run). Inventory returned:

| Audio endpoint | ID | State during this run |
| --- | --- | --- |
| Headphones (Abdullah ’s AirPods Pro - Find My), playback | `{0.0.0.00000000}.{b7d86015-6f46-44d8-a3fb-f308173ff0f8}` | Unplugged (`0x8`) |
| Headset (Abdullah ’s AirPods Pro - Find My), capture | `{0.0.1.00000000}.{99da5362-a27c-4632-b422-e4e092fec3ec}` | Unplugged (`0x8`) |

Audio inventory completed before GATT discovery. The supplied AirPods address
resolved as LE name "Abdullah ’s AirPods Pro". Cache-preferred service discovery
returned `Unreachable (1)` at 7,924 ms (7,783 ms query duration). Live uncached
service discovery returned `Unreachable (1)` at 15,680 ms (7,756 ms duration).
No GATT service or characteristic UUIDs were obtained. The command exited `1`
with audio enumerated and live GATT unavailable/incomplete. Earbud case/range and
iPhone state were not observed. Successful GATT hierarchy enumeration remains
unverified; no claim is made that the AirPods have zero services.

### Contributor trace: audio active, maintained GATT still inactive

The contributor supplied a combined-sequence trace with classic status connected
and both playback and capture endpoints already active before the requests.
Capture and playback `KsProperty` calls returned HRESULT `0x0`; playback polling
took 8 ms, with 423 ms total audio preparation. This is not a fresh audio
reconnect trial and does not demonstrate new HFP establishment.

GATT maintenance was requested at 1,101 ms. Its loop measured 45,103 ms without
observing `Active`, and reported failure at 46,230 ms. The entire command was
below the 120-second watchdog. Attribute discovery was not reached. This confirms
that the implemented sequence reached the GATT request; audio preparation did
not resolve LE reachability in this trial. No GATT protocol error or ATT response
was captured, so this trace does not establish the underlying transport cause.

The main unresolved assumption is that the cached LE endpoint at the supplied
classic address represents a currently accessible GATT server. Microsoft documents
that `FromBluetoothAddressAsync` can resolve a paired/cached device without
establishing a connection, and `MaintainConnection` waits for availability.
`CanMaintainConnection` is not evidence of a completed peer connection. Possible
causes still requiring evidence include no connectable advertisements in the
current device state, a different/current private LE address, peer restrictions,
and Windows adapter/stack issues. No claim is made that AirPods Pro 3 universally
lacks GATT support.

Next diagnostic evidence should include live advertisement address, address type,
RSSI, connectable advertisement flags/type, LE connection state, and
`GattSession.SessionStatusChanged` errors. Absence of a session-status event does
not identify a reason. A known accessible GATT peripheral provides a control for
the Windows API/adapter path; an LE-only control requires bypassing the combined
experiment's audio prerequisite. Increasing the timer alone does not resolve
these unknowns. Connection code was not changed during this diagnosis.

References: [address lookup/cache behavior](https://learn.microsoft.com/en-us/uwp/api/windows.devices.bluetooth.bluetoothledevice.frombluetoothaddressasync),
[GATT connection behavior](https://learn.microsoft.com/en-us/windows/apps/develop/devices-sensors/gatt-client),
[advertisement connectability](https://learn.microsoft.com/en-us/uwp/api/windows.devices.bluetooth.advertisement.bluetoothleadvertisementreceivedeventargs.isconnectable),
[session errors](https://learn.microsoft.com/en-us/uwp/api/windows.devices.bluetooth.genericattributeprofile.gattsessionstatuschangedeventargs.error).

### Capture-first audio preparation before GATT

At contributor request, reactivated the original audio request functions and
HFP-first helpers and added `connectAudioFirst`. The old standalone classic
command dispatch remains commented out. Connection branches of `runGattCommand`
now follow this sequence:

1. Resolve the LE device and create a GATT session; check maintenance support.
   No `MaintainConnection(true)` request has been made at this point.
2. Map the supplied address to its classic device container and find playback
   endpoints. Missing playback endpoints stop the sequence.
3. Use `requestCaptureFirst` to submit capture reconnect requests. As before,
   capture lookup/request failures are logged and playback still proceeds.
   Capture activation is not awaited; this does not prove HFP establishment.
4. Request reconnect through playback endpoints. All rejected playback requests
   stop the sequence before GATT maintenance.
5. Poll matched playback endpoints every 100 ms for up to 30 seconds. At least
   one must become `DEVICE_STATE_ACTIVE`; otherwise report failure and skip
   GATT maintenance. Print actual polling time and total audio preparation time.
6. Set `GattSession.MaintainConnection(true)` and retain the existing 45-second
   active-session wait and actual elapsed-time output. `info` then discovers
   attributes; `endpoints` prints audio endpoint details; connect commands report
   the observed session state.

The sequence applies to `connect`, `connect-hfp-first`, `info`, `endpoints`, and
the connect branch of `toggle`. `list` still enumerates LE devices. `disconnect`
and the release branch of `toggle` return before audio preparation, avoiding an
unintended reconnect. They release GATT maintenance only; they do not disconnect
classic audio. If GATT fails after audio preparation, audio may remain connected.
The supplied address must resolve both the LE device and classic audio container;
different addresses are not matched by name. Already-active playback is flagged
as an invalid fresh reconnect timing trial.

Raised the address-command watchdog to 120 seconds to accommodate audio setup,
the 30-second playback wait, the 45-second GATT wait, and discovery. `list`
retains 30 seconds. These diagnostic limits do not change the five-second audio
acceptance goal. Playback activation still requires separate audible-routing
verification.

Validation: MSVC x64 compilation with `/std:c++20 /EHsc /W4 /utf-8` succeeded
without warnings, and `git diff --check` passed. Reviewed the source order:
capture requests precede playback requests, playback observation gates
`MaintainConnection(true)`, and release commands bypass preparation. Attempted
`info` against the AirPods; Windows Device Guard blocked this executable
(exit 199), so no combined-sequence hardware results were obtained. Validate
capture/playback HRESULTs, actual activation time, audible routing, subsequent
GATT status/discovery, missing capture behavior, failed playback gating, and
release commands on hardware permitting execution. No successful GATT connection
is claimed for this build.

### BLE GATT as the shared command path

At contributor request, commented out the classic audio request implementation
(`IKsControl::KsProperty`), HFP-first helpers, and old classic command dispatch.
The historical code is retained in block comments for comparison. This explicitly
changes the current experiment from audio-profile switching to LE GATT connectivity.
All address-based commands now call `runGattCommand`; no active command invokes
the classic audio driver requests. Classic device information and audio endpoint
enumeration remain diagnostic only.

- `list` now enumerates LE association endpoints with address, name, ID, and
  reported connection state. It does not initiate a connection.
- `connect` requests a maintained session and waits up to 45 seconds for `Active`.
- `connect-hfp-first` reports that HFP-first is disabled and uses the same GATT
  connect path; no capture request is submitted.
- `info` retains best-effort classic information, then connects and discovers
  the GATT hierarchy using the shared session.
- `endpoints` first connects through GATT, then prints matching Windows audio
  endpoints while that session is held. Classic container lookup is still required
  for this diagnostic, so an LE-only device can lack a mapping.
- `disconnect` clears this process's maintenance request without requesting a
  connection. `toggle` selects this release branch if the session is already
  active, otherwise the connect branch. Neither uses render-endpoint state.

Commands remain one-shot: a successful connect observes an active session, then
releases its request on exit. There is no persistent process owning a connection
between CLI invocations. Release output explicitly says other apps or Windows
may keep the device connected; it does not report a forced disconnect or iPhone
reclamation. No BLE command establishes audio routing. All address commands now
use a 75-second watchdog; `list` retains 30 seconds. The 45-second loop still
prints its actual elapsed milliseconds.

Validation: final MSVC x64 build succeeded with `/std:c++20 /EHsc /W4 /utf-8`,
without warnings. Inspection of source with comments removed confirmed that no
`KsProperty`, reconnect property, capture-first, or endpoint request invocation
remains active, and address dispatch calls `runGattCommand`. `git diff --check`
passed. Attempted the rebuilt `list`; Windows Device Guard blocked execution
(exit 199). New LE enumeration and shared command runtime behavior therefore
remain unverified. Active-session success, release/toggle reporting, HFP alias,
endpoint lookup after LE activation, wait timing, and discovery still need
hardware checks in an environment permitting execution. Original audio acceptance
checks cannot validate this BLE-only experiment as an audio switcher.

### Longer GATT connection wait

Extended the maintained-session wait to 45 seconds at contributor request.
The loop measures its actual elapsed milliseconds using `steady_clock`, starting
immediately before the first session-status check and ending after the loop.
It prints this duration and the observed status on success or wait expiry;
startup and attribute discovery are excluded. Polling remains every 100 ms,
so scheduling and API time may cause a small overshoot. An already-active session
returns immediately and still prints its measured wait.

`Deadline` now accepts a duration: `info` uses a 75-second process watchdog to
allow the full connection wait and additional discovery time. Other commands
retain 30 seconds. Connection wait expiry still returns `1`, while the process
watchdog returns `2`.

Validation: MSVC x64 built successfully with `/std:c++20 /EHsc /W4 /utf-8`,
with no warnings, and `git diff --check` passed. Attempted `info` against the
AirPods, but Windows Device Guard blocked this rebuilt executable (exit 199).
The 45-second wait and elapsed-time output therefore remain unverified on
hardware; no connection timing was obtained for this build.

### Maintained GATT session experiment

Changed `info` to use
[`GattSession.MaintainConnection`](https://learn.microsoft.com/en-us/uwp/api/windows.devices.bluetooth.genericattributeprofile.gattsession.maintainconnection?view=winrt-28000)
as the initial LE connection request. The previous discovery-based connection
trigger is retained as commented code. The command creates a session with
`GattSession::FromDeviceIdAsync(bluetooth.BluetoothDeviceId())`, checks
`CanMaintainConnection`, sets `MaintainConnection(true)`, and polls `SessionStatus`
every 100 ms for up to 20 seconds. Only an observed `Active` session permits
attribute discovery. The setter itself does not confirm connection; Microsoft
documents that Windows can wait indefinitely for the device to become available.
The CLI deliberately bounds its wait and keeps the existing 30-second watchdog.
`MaintainedGattSession` resets the property and closes the session on normal or
exceptional scope exit. The separate classic audio commands retain their existing
driver-based reconnect/disconnect behavior.

Validation on 2026-11-20: MSVC x64 compiled with
`/std:c++20 /EHsc /W4 /utf-8`, with no warnings; `git diff --check` passed.
Ran `info` against the same AirPods address: classic status was disconnected;
LE resolution succeeded at 550 ms, session creation returned at 569 ms, and
`CanMaintainConnection` was true. The maintenance request was set at 572 ms.
The session did not become active within the 20-second wait, reported failure
at 20,657 ms, and the command exited `1`. Attribute discovery was correctly
skipped. Case/range and iPhone playback were not observed. This verifies the
bounded failure path, not a successful GATT connection. Successful activation,
subsequent attribute enumeration, unsupported-maintenance behavior, and cleanup
during API exceptions still require hardware validation.

### GATT client inspection

Extended `info ADDRESS` using the
[Windows GATT client guide](https://learn.microsoft.com/en-us/windows/apps/develop/devices-sensors/gatt-client).
This is an explicitly requested diagnostic extension to the original spike.
Windows acts as the LE GATT client and the peripheral must expose a GATT server.
`BluetoothLEDevice::FromBluetoothAddressAsync` resolves the exact supplied address;
uncached `GetGattServicesAsync`, `GetCharacteristicsAsync`, and `GetDescriptorsAsync`
discover the remote attribute hierarchy. Output shows UUIDs, attribute handles,
capability flags, communication status, and optional ATT error codes. Attribute
values are not read or written; no notification subscriptions are installed.
This does not implement an automatic listener for future Bluetooth connections.
Discovery can initiate an LE connection, which is separate from classic audio.

`info` now runs before the classic pairing-enumeration guard so it accepts LE-only
addresses. Classic inspection is best effort; the GATT result determines exit
status (`0` complete, `1` unavailable/incomplete, `2` watchdog timeout). Each service
failure permits subsequent services to be attempted. WinRT closers release the
device and visited service resources when their scopes end, including exceptions.
The existing 30-second watchdog limits the entire command and may truncate a large
discovery; it cannot cancel a connection already requested from Windows.

Validation on 2026-11-20:

- MSVC x64 / Visual Studio 2026 Build Tools compiled with
  `/std:c++20 /EHsc /W4 /utf-8`, with no warnings. `git diff --check` passed.
- The rebuilt executable ran through Windows `cmd.exe` from the WSL repository;
  the earlier Device Guard block did not recur. `list` completed in 4 ms.
- Ran `info` with the AirPods address obtained from `list` (record address locally).
  Classic information printed successfully at 225 ms: paired, disconnected,
  name "Abdullah ’s AirPods Pro - Find My", nine property entries.
- The same address resolved as an LE endpoint named "Abdullah ’s AirPods Pro"
  at 278 ms. Uncached service discovery returned at 8,062 ms, taking 7,783 ms,
  with `Unreachable (1)`. The command exited `1` as intended. No service,
  characteristic, descriptor, or battery data was obtained. Case/range and
  iPhone-playback conditions were not observed, so the reason is undetermined.

Remaining checks: repeat `info` with the AirPods awake, nearby, and connected to
Windows; retain the full output. Verify populated service/characteristic/descriptor
hierarchies against a known accessible LE GATT server; also check LE-only address,
zero-service success, access-denied/protocol-error diagnostics, and timeout output
as hardware permits. A classic pairing or connection is not proof that these
AirPods expose an accessible GATT server.

### DeviceInformation inspection

Added `spike.exe info ADDRESS` on `feat/bluetooth-device-information`. It resolves
the paired classic Bluetooth address, reads `BluetoothDevice.DeviceInformation()`
directly, prints its identity and pairing fields, and enumerates the returned
property map. `IPropertyValue.Type()` selects the matching getter for supported
scalar values and string arrays; unsupported types are labeled with their numeric
type. This inspection returns before audio mapping or driver requests.

Validation on 2026-11-19: MSVC x64 (Visual Studio 2026 Build Tools) compiled the
single file successfully with `/std:c++20 /EHsc /W4 /utf-8`, with no warnings.
`git diff --check` passed. Windows refused to run `spike.exe list` from the WSL
repository path: "was blocked by your organization's Device Guard policy"
(process exit 199). Consequently no live address, DeviceInformation output,
timing, or hardware behavior was obtained in this attempt. Runtime validation
remains pending in an environment where the executable is allowed to run.

### HFP-first experiment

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

### Results

First Windows build attempt: MSVC 14.52.37025 with `/std:c++17` failed with
STL1011 in `<experimental/coroutine>`, included through C++/WinRT. Updated the
build command to `/std:c++20` to select standard coroutine support. Rebuild
verification subsequently succeeded: the contributor ran `spike.exe list` and
observed three paired devices, then ran repeated connects to the AirPods.

#### Contributor-reported reconnect results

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

#### Timing diagnostic results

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

#### Endpoint inspection and additional pull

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

## Historical planning and reference material

Preserved from the initial spike record for context. Hardware/tooling blanks and
pending checks here reflect that original record; consult current status and
later evidence above before drawing conclusions. Original status was prepared
on 2026-11-15. The current build and API guide is [README.md](README.md).

### Status

Prepared on 2026-11-15. The agent has written the single-file `spike.cpp` using
C++20, Win32, COM, and C++/WinRT. Windows compilation, paired-device enumeration,
and repeated reconnects are confirmed by the contributor. Remaining hardware
checks are pending. This session
runs on Linux and cannot establish Windows driver or AirPods behavior.

Success means laptop audio plays through the selected AirPods within five
seconds of starting the program. A successful API return alone is insufficient.
Follow [spikePRD.md](spikePRD.md). The revised learning constraint permits agent
implementation and requires an explanation of the program; see
[README.md](README.md).

### Hardware and tooling record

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

### Paired-device enumeration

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

### Reconnect reference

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

#### Contributor explanation before running

Pending: write three or four sentences in your own words explaining the
endpoint mapping, topology traversal, request, and why its return value does
not prove audible playback. Be able to explain every line of your program.

### Fallback and release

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

### Manual run procedure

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

### Conclusions and language decision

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
