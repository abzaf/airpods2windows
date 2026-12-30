# Hardware validation

Use a Windows 11 PC, AirPods Pro 3 paired to the PC and an iPhone, and a
published x64 app build. Record the build commit, Windows and Bluetooth
hardware, timings, errors, observed audio routing, and open questions in
[spike notes](spike/spike-notes.md). Label each result as simulated or
physical. Before the physical checks, run the native CTest suite from the
[build guide](../README.md#tests).

## Switching acceptance checks

1. Launch from the published shortcut and open the app from the tray. Play
   audio on the iPhone through the AirPods. Select **Switch to AirPods** or
   **Connect to Windows** in the Windows app. Check that iPhone playback stops and the AirPods
   connect to Windows within five seconds.
2. Play audio on Windows and listen through the AirPods. Record endpoint
   activation and audible playback separately.
3. Select **Release from Windows**. Verify that Windows releases the link,
   then select the AirPods on the iPhone and check that iPhone audio plays.
4. Run three consecutive pull and release cycles without rebooting or
   re-pairing. Hide and reopen the app from the notification area between cycles.
5. Try connecting with the AirPods in the closed case and again while out of
   range. Check for a clear failure within a few seconds. For the normal
   in-range pull, record behavior with active iPhone playback and, if it
   fails, retry after pausing playback.
6. Confirm that an unpaired device only becomes available for selection after
   pairing in Windows and refreshing the list.

## Tray and playback checks

- Open the published app from File Explorer, hide it with **X**, and reopen
  it from the tray. Check **Quit** and verify that a shortcut with
  `--tray` in the per-user Startup folder shows the tray icon with the window
  hidden at a fresh Windows sign-in. Open the window from that icon.
- With the AirPods connected and a supported Windows media player playing,
  check whether **Release from Windows** pauses playback before disconnecting.
- For in-ear control, follow the app's **Verify** prompts. With fresh
  readings, remove one earbud and confirm that the playing media session
  pauses. Reinsert within 60 seconds and check that the same session resumes.
  Record stale readings, missed state changes, and latency.
- Observe a verified session over time and record whether readings expire or
  recover when advertiser addresses change. Record any audible playback
  interruption separately.

To trace guided verification, set `AIRPODS_VERIFICATION_LOG` to a writable
log file path before launching the app. Trace entries use candidate numbers
in place of Bluetooth addresses.

See the [original spike plan](history/spikePRD.md) and
[tray implementation checklist](history/tray-checklist.md) for historical context.
