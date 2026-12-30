# Changelog

User-facing changes are recorded here using the Keep a Changelog structure.
Versions follow Semantic Versioning. See [limitations](docs/limitations.md)
for current boundaries and results from earlier approaches.

## [Unreleased]

Planned first prerelease: `0.1.0-alpha.1`. No release tag or package has been
published yet.

### Added

- Velopack Windows installer with runtime prerequisite checks and background
  updates from public GitHub releases, including prereleases during the alpha.
  Downloaded updates are applied when you choose to restart from the tray menu.

- Windows x64 desktop switcher for previously paired AirPods and other Bluetooth devices.
- Live battery estimates, charging and in-ear status from matched BLE reports.
- Notification-area icon, hide/reopen behavior and optional tray-only launch.
- Best-effort media pause before releasing the Bluetooth audio connection.
- Automatic pause when two matched reports confirm an AirPod removal and
  resume of the same Windows media session when both earbuds are back in
  within 60 seconds.
- Mock mode and automated desktop smoke checks.
- Application version in the native window title and managed build metadata.
- PowerShell development updater with a consistent publish location, test checks,
  build provenance and a retained previous installation.

### Changed

- Browse paired Bluetooth devices in a full-width carousel in light or dark mode.
  Drag, use the arrow keys, or tap the page dots to browse. Choose **Use this
  device** to change the switching target.
- Show estimated AirPods battery levels in color-coded rings with separate left,
  right, and case readings when available.
- Group switching and verification in a capsule control bar and center status
  feedback. Respect Windows animation and transparency settings.

### Known limitations

- The playback-active marker does not verify the Windows default audio endpoint.
- Real AirPods/iPhone switching, native Windows scaling and further hardware
  reliability checks remain pending.
- Battery estimates require matched BLE reports; missing readings are hidden.
