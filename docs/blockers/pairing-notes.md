# Pairing notes

- Windows audio switching works independently of AirPods BLE telemetry. On this laptop, Windows received supported Pro 3 reports but resolved the advertiser as a separate, unpaired BLE endpoint.
- The Windows registry showed the Classic pairing key and the laptop's own IRK. No AirPods IRK was visible at the paired address.
- The laptop's built-in MediaTek radio is an internal USB device (0489:e139). WSL has the Bluetooth module and sees no controller. Passthrough needs usbipd-win and compatible Linux firmware. Pairing through the same radio can require re-pairing in Windows afterward.
- A recent Linux live USB or a paired Mac can be tried for IRK retrieval. An iPhone-only export path remains unverified.
- The AAP test package failed Windows trust verification. The app uses Windows association or a previously saved AirPods IRK to match reports automatically. Until a match, the GUI shows the pair's Windows connection and hides telemetry.
- An IRK identifies the sender. Supported broadcasts still report battery in 10% steps, and case battery depends on available reports.
