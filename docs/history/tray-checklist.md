# Notification-area implementation checklist

> Archived implementation record. Use the [hardware validation guide](../hardware-validation.md) for current checks.

## 1. Open and quit the app from the tray

**Files** `src/AirPods.Desktop/App.axaml`, `src/AirPods.Desktop/App.axaml.cs`, `src/AirPods.Desktop/MainWindow.axaml.cs`, `src/AirPods.Desktop/AirPods.Desktop.csproj`, and the icon under `src/AirPods.Desktop/Assets/`.

- [x] Launch normally. The existing window and one tray icon appear. Left-click and **Open AirPods** both show and activate the same window, including when it is minimized.
- [x] Close with **X**, then reopen several times. The window hides, the tray stays available, and selection and live updates survive without creating another timer or watcher.
- [x] Quit from the visible and hidden windows. A separate mock check held a switch and a poll in flight, verified repeated Quit stopped polling, and confirmed the process waited for both tasks before exiting.

**Verification** Build the desktop project using the [README](../../README.md#build-and-run) and run these checks on Windows 11 with `--mock`.

## 2. Start in the tray

**Depends on** task 1. **Files** `src/AirPods.Desktop/App.axaml.cs` and the desktop entry point if needed.

- [x] Launch with `--tray --mock`. The icon appears and the main window stays hidden until opened from the tray.
- [x] Open, hide, and reopen the window. The first open loads devices and starts monitoring once. Quit also works before the first open.
- [x] Launch again with `--mock` alone and confirm that the window opens immediately.

**Verification** Repeat the normal and tray-only flows with the release executable. Open the menu from the taskbar overflow.

### Checkpoint

- [x] The desktop build passes. Normal and tray-only launches both pass the mock lifecycle checks.

## 3. Launch without PowerShell

**Depends on** task 2. **Files** `README.md`.

- [x] Use the README's native Release build, then publish the desktop project for `win-x64` with `dotnet publish`. Verify that the publish folder includes `AirPodsNative.dll` and keep the whole folder together.
- [x] Document and verify opening the published executable from File Explorer and a shortcut. Document the runtime requirement if publishing framework-dependent.
- [x] Document the optional per-user startup shortcut and how to remove it. A temporary shortcut opened in tray-only mock mode.
- [ ] Verify that a fresh Windows sign-in starts the app from the Startup shortcut and that the tray icon opens the window.

**Verification** Run the published executable, check that it enumerates paired devices, and test the sign-in shortcut on Windows 11.

## 4. Verify switching on hardware

**Depends on** task 3. **Files** [spike notes](../spike/spike-notes.md).

- [ ] Launch from the published shortcut, open from the tray, and run three pull-and-release cycles with AirPods Pro 3 and an iPhone. Check the five-second pull target, actual audible laptop playback, and iPhone reclamation. Hide and reopen between cycles.
- [ ] Check in-case failure, out-of-range behavior, and pulling while the iPhone is actively playing.
- [ ] Record timings, hardware context, audible routing, failures, and open questions in the spike notes. Identify which results came from mock checks and which came from hardware.

**Verification** Use the [current switching checks](../hardware-validation.md#switching-acceptance-checks), run the existing native CTest suite using the README, and run `git diff --check`.

### Checkpoint

- [ ] The published app opens without PowerShell. Sign-in, hide and reopen, and Quit behave as documented. Hardware results are recorded.
