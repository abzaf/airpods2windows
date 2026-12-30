# AirPods2Windows limitations

## Model support and verification

- AirPods Pro 3 is the only supported AirPods model. Pair the earbuds with
  Windows and the iPhone before switching. Windows audio switching uses the
  paired device and works independently of live telemetry.
- Battery, charging, and in-ear status require supported Bluetooth Low Energy
  (BLE) reports matched to the selected pair. Pairing alone does not identify
  a nearby advertiser. If Windows cannot associate the reports automatically,
  use **Verify** with both earbuds in the case and follow the open, close,
  and reopen prompts. Guided verification lasts for the monitoring session.
- Battery readings are estimates in 10% steps. Case battery depends on
  reports relayed by the earbuds. Unsupported case packets, missed reports,
  and rotating advertiser addresses can leave readings unavailable. The
  app hides stale readings. Rotation can require verification again.
- Automatic pause and resume require fresh in-ear reports and a supported
  Windows media session. After a pause, reinsertion within 60 seconds can
  resume the same session. Late or missing reports can delay or prevent it.

## Audio switching

**Current output** indicates an active Windows playback endpoint. Confirm
routing by listening. **Release from Windows** releases the Windows
connection. Select the AirPods on the iPhone to resume listening there.
Consistent pulls within five seconds and repeated audible round trips still
need hardware validation. See the [hardware checks](hardware-validation.md).

## Approaches tried

| Approach | What the tests showed |
| --- | --- |
| Windows audio endpoint reconnect, including capture-first (HFP) | Older direct reconnect runs routed audio but took about 21–26 seconds to activate playback. The driver accepted the request quickly, so its return time was a poor measure of handoff speed. Capture-first was tested as an alternative, with no repeatable timing improvement established. |
| BLE GATT as a control path | Cached and uncached discovery returned `Unreachable`. Longer waits and a maintained GATT session did not establish a readable service inventory, even with Windows audio connected. |
| Automatic association from Windows pairing | The tested Windows PC saw the advertisements as a separate BLE endpoint. Matching by model or signal strength could confuse nearby pairs, so the app requires stronger evidence before it combines reports. |
| In-ear-only calibration | One probe matched a single advertiser and missed removal of the other earbud. Guided lid verification later matched both earbuds and enabled pause and resume in a hardware trial. A longer run still lost readings after advertiser changes. |
| Windows endpoint and Bluetooth release | Releasing the active endpoints and disconnecting the Bluetooth link preserved pairing and allowed reconnect in a hardware trial. That trial did not exercise iPhone reclamation. |
