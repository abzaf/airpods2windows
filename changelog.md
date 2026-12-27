# Changelog

User-facing changes are recorded here using the Keep a Changelog structure.
Versions follow Semantic Versioning. The original technical experiment record
is preserved in [experiment history](docs/spike/experiment-history.md).

## [Unreleased]

Planned first prerelease: `0.1.0-alpha.1`. No release tag or package has been
published yet.

### Added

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

- Compact light 380-DIP desktop design with a paired-device list, a playback-active
  marker and a single prominent switch action.

### Known limitations

- The playback-active marker does not verify the Windows default audio endpoint.
- Real AirPods/iPhone switching, native Windows scaling and further hardware
  reliability checks remain pending.
- Battery estimates require matched BLE reports; missing readings are hidden.
