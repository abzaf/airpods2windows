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

## Earlier switching experiments

See the [historical results](experiment-history.md#results) for contributor
reconnect results, timing diagnostics, and endpoint inspection. The archive
also records the [HFP-first experiment](experiment-history.md#hfp-first-experiment)
and the [original setup and run procedure](experiment-history.md#historical-planning-and-reference-material).
Use the [hardware acceptance checks](spikePRD.md#acceptance-checks-run-by-hand-passfail)
for current switching validation.

## Windows media pause and Bluetooth release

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

## Guided verification and playback on AirPods Pro 3

On the Windows laptop, the desktop Verify AirPods flow accepted two candidates
at each of the open, close, and reopen steps and verified both for the session.
With YouTube playing through the AirPods, the contributor confirmed that
removing the right earbud paused playback and reinserting it resumed playback.
Removal and reinsertion latency was not recorded. This run did not establish
how long a verified session remains usable after its advertisers change.
