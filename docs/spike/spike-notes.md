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

See the [historical results](../history/experiment-history.md#results) for contributor
reconnect results, timing diagnostics, and endpoint inspection. The archive
also records the [HFP-first experiment](../history/experiment-history.md#hfp-first-experiment)
and the [original setup and run procedure](../history/experiment-history.md#historical-planning-and-reference-material).
Use the [hardware acceptance checks](../hardware-validation.md#switching-acceptance-checks)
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

## Earlier case verification and playback probes

On December 24, 2026, the contributor played YouTube using the PR #7 local
Windows x64 build (`0.1.0-alpha.1`, `5fa20b9`) and tried both AirPods in, one
out, and the case open or closed. Playback did not pause automatically. No
app button was pressed. Ear and case state do not call the pause routine, so
this trial exercised the expected behavior for a build without automatic
pause. In later read-only checks, Windows returned one paused media session
with pause disabled in 36–37 ms. End-to-end pause on Release remains unverified.

A later isolated C++ probe used the Windows x64 native DLL on the laptop
with AirPods Pro 3 and YouTube. Windows accepted the first standalone pause
request. A second request returned no pause. The guided earbud check matched
one advertiser in about 16.4 seconds and both earbuds reported in-ear when
the removal test armed. The probe observed no in-ear to out-of-ear transition
within 30 seconds. The contributor reported trying right-only removal and
then left-only removal without an audible pause. The matched advertiser's
post-match readings still need investigation.

A follow-up probe gave each guided step its own 60-second window. The first
both-in report arrived 1.50 seconds after calibration started. The first
left-out report arrived 16.56 seconds after the removal prompt, and the first
both-in report after reinsertion arrived 27.22 seconds after its prompt.
Calibration matched one advertiser. In the armed test, the first right-out
report arrived 5.77 seconds after the removal prompt, and Windows accepted
pause 6.14 seconds after that prompt. The contributor confirmed YouTube
visibly paused. These timings use the probe prompts and include reaction
time. Only the standalone diagnostic used the per-step deadline.

In the right-AirPod-only probe, the first calibration received the right-out
state after 4.20 seconds from a different advertiser than the both-in state
and timed out. The retry calibrated with one left-reporting advertiser.
It reported right-out after 7.16 seconds and both-in after reinsertion in
28.20 seconds, measured from each prompt. During the armed YouTube test,
all 19 reports from the matched advertiser indicated both-in over 30 seconds.
The contributor confirmed removing only the right AirPod and that YouTube
kept playing. The probe made no pause request.

The standalone case probe checked the selected Classic device was paired
and filtered decoded Pro 3 advertisements during a user-guided open, close,
and reopen sequence. One run saw new advertiser addresses on reopening.
A later run matched one left- and one right-reporting advertiser for the
diagnostic session. Both reported counter 2 when open and closed and
counter 3 after reopening. Both initially reported out of ear while in
the case. This validates the lid sequence for that run. Persistence through
address changes during playback and automatic pause remain unverified for
this matching method.

The local desktop build added an opt-in native case check while retaining
the existing decoder and window. On the final hardware attempt, the app
detected the initial open and close. The contributor confirmed reopening
the lid with both earbuds in the case, but the native check timed out
without verifying a reopen report. The app showed an active Windows
playback endpoint afterward, with no live ear readings. The native
case-check tests and desktop smoke tests passed.

The local app was retested with the standalone probe's scan settings and a
native case timer. The app accepted one right and one left advertiser
through all three prompts. Both reported counter 1 before and during the
close step and counter 2 after reopening. The diagnostic log recorded
rejections for other models and for packets with the wrong lid state.
After matching, the app displayed live ear readings.

In a 20-minute observation, the case probe matched two advertisers and
monitored their packets and the merged in-ear readings. The probe started
before Windows audio was connected. Windows then connected the paired
AirPods through the existing native function, and the contributor confirmed
YouTube was audible through them. At 10 minutes 54 seconds from the probe
start, an unverified Pro 3 advertiser appeared. Both matched ear readings
expired about 13 seconds later, briefly recovered, then expired again for
the rest of the run. Neither ownership of the new advertiser nor playback
continuity at the moment of expiry was verified.

The standalone two-advertisement pause probe matched both advertisers with
the case sequence and armed with both earbuds in. On right-ear removal,
the first accepted count of one arrived 7.42 seconds after the prompt.
The second arrived 0.56 seconds later and confirmed the drop. Windows
accepted the pause request 8.02 seconds after the prompt, and the
contributor confirmed that YouTube visibly paused. Simulated checks
covered a one-packet glitch and reset on stale or unknown readings.

The standalone pause-and-resume probe confirmed right-ear removal and
paused the Windows media session. During reinsertion the right reading
briefly expired, then two fresh accepted reports restored the count to
two. The confirming reports were 0.19 seconds apart. Windows accepted
resume for the same session 17.69 seconds after pause, and the contributor
confirmed YouTube paused and resumed without manual controls. Simulated
checks covered the 60-second timeout, manual playback status changes,
and pending state reset on unknown readings.
