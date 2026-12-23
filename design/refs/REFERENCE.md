# Apple UI reference pack

Original reference-pack notes. The [desktop design specification](../README.md) supersedes the earlier prompt and tokens below.

## Images
1. `1-iphone-airpods-sheet.png` - iPhone AirPods setup sheet, AirPods art, device name, and blue Connect action. Source: [Apple Support image](https://cdsassets.apple.com/live/7WUAS350/images/airpods/ios-27-iphone-17-pro-airpods-pro-3-connect.png).
2. `2-macos-sound-panel.png` - macOS Control Center Sound output, selected AirPods row and inline battery readings. Source: [Apple image asset](https://cdsassets.apple.com/live/7WUAS350/images/airpods/macos-tahoe-control-center-sound-airpods-battery-level.png). Note: the provided Apple Support URL `/en-us/119912` currently resolves to an AirPods charging article, not this Sound panel.
3. `3-macos-bluetooth-panel.png` - macOS Control Center overview with the Bluetooth tile visible alongside other quick controls; it does not show the expanded Bluetooth device list. Source: [Apple Support Control Center guide](https://support.apple.com/guide/mac-help/quickly-change-settings-with-control-center-mchlc9d0e1f2/mac) and [Apple screenshot asset](https://ipcdn-web.apple.com/assets/v2/web/b2c0c682-3af5-4410-9b07-5cd55e70bd7e).
4. `4-macos-system-settings-light.png` - macOS System Settings Appearance page with Light selected. Source: [Apple Help screenshot asset](https://help.apple.com/assets/68AF4A4B86D71687240E66F4/68AF4A57E7E8EB927003A877/en_US/d0e3db83ab9979ad057082d27f77a2f9.png), [Apple Support appearance guide](https://support.apple.com/guide/mac-help/change-appearance-settings-mchlp1225/mac).
5. `5-iphone-bluetooth-settings.png` - iPhone Bluetooth settings with paired devices, connection states, and separators. Source: [Apple Support image](https://cdsassets.apple.com/live/7WUAS350/images/ios/ios-26-iphone-16-pro-settings-bluetooth.png).
6. `6-apple-hig-typography.png` - Apple HIG typography page, showing the hierarchy and visual treatment of its typography guidance. Source: [Apple Human Interface Guidelines: Typography](https://developer.apple.com/design/human-interface-guidelines/typography).

## Paste-ready prompt
"Use image 1 (AirPods sheet) for styling and image 2 (macOS Sound) for layout. One compact light surface: AirPods art + status at top, a clean device list with the current output marked, one obvious blue switch action. Remove the huge heading, dark theme, nested cards and heavy borders. Keep my Windows window controls, keyboard access and all existing Bluetooth/switching behavior. Use the screenshots as inspiration, don't ship their assets."

## Design tokens
- Background: #F5F5F7
- Type: Inter
- Separators: 0.5px hairline, #D2D2D7
- Secondary text: #86868B
- Accent: #007AFF, primary button only
- Padding: 20px or more
- Button radius: 10px
- Shadows: none
