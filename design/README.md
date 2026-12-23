# AirPods Switcher design

## Principles

- Build a compact Windows utility, not a landing page. One light surface, edge to edge.
- Make the current output and the next action obvious at a glance.
- Borrow Apple's spacing and hierarchy. Keep native Windows window controls, keyboard access, and existing Bluetooth and switching behavior.

## Tokens

| Role | Value |
| --- | --- |
| Surface / primary text | `#F5F5F7` / `#1D1D1F` |
| Secondary | `#86868B` for decorative marks; `#616168` for readable status, labels, and captions |
| Divider | `#D2D2D7`, 0.5 DIP target; keep the line visible at each DPI |
| Primary button | `#007AFF` fill, `#FFFFFF` label, 10 DIP corner radius |
| Type | Inter, fallback Segoe UI. Name 18/600; body and button 14/400 and 14/600; caption 12/400. Use 14/600 for battery values. |
| Spacing | 4 / 8 / 12 / 16 / 20 / 24 DIP. Use 20-24 DIP outer padding and 16-20 DIP between sections. |

## Layout and components

Start at 380 DIP wide (360-400 DIP target), excluding window chrome. Use `Grid` rows or `DockPanel`; let content size to text and keep list overflow scrollable.

1. **Header:** A small AirPods icon or original illustration beside the device name and one short status line. Skip the oversized app title.
2. **Battery:** One quiet row with semibold values and secondary labels. Omit the row if the app has no readings; never display missing data as `0%`.
3. **Paired devices:** Plain rows, 36 DIP minimum height, hairlines between rows only. Mark the active output with a check and visible `Current output` text. Keep keyboard focus distinct from the active-output marker.
4. **Action:** One content-width button below the list, aligned with the left content edge. Minimum 36 DIP high with 16 DIP horizontal padding. Use a specific label such as `Switch to AirPods` when that is the available action.

Set shared brushes, `FontWeight`, and `CornerRadius` in Avalonia resources and styles. Use a button class and pseudo-classes (`:pointerover`, `:pressed`, `:focus-visible`, `:disabled`) to distinguish interaction states.

## Do and don't

- No white card on black, nested panels, shadows, heavy borders, or second accent. No full-width button or bottom explainer. Use a tooltip or one-time onboarding for optional help; show actionable errors inline.
- Don't replace native controls, hide focus, or touch the C++ core for this restyle. Don't change the hotkey, the switch flow, or what counts as connected.
- Run the app and compare screenshots to refs 1 and 2. Fix differences in spacing, hierarchy, and action size. Check 100% and 150% Windows scaling, long device names, empty and busy states, and switching with Tab and Enter/Space as appropriate.

## References

Place the reference pack in `design/refs/`. Use it as inspiration; do not ship Apple's assets.

1. [`1-iphone-airpods-sheet.png`](refs/1-iphone-airpods-sheet.png): Artwork, name, and status as one group.
2. [`2-macos-sound-panel.png`](refs/2-macos-sound-panel.png): Compact output list and active-output marker.
3. [`3-macos-bluetooth-panel.png`](refs/3-macos-bluetooth-panel.png): Control Center overview; use the Bluetooth tile for concise labeling, not as a device-list reference.
4. [`4-macos-system-settings-light.png`](refs/4-macos-system-settings-light.png): Light surfaces and quiet separators.
5. [`5-iphone-bluetooth-settings.png`](refs/5-iphone-bluetooth-settings.png): Device names first, status second.
6. [`6-apple-hig-typography.png`](refs/6-apple-hig-typography.png): Clear hierarchy with few sizes and weights.

The reference images are design documentation only. See [source credits](refs/REFERENCE.md).
Only the original project artwork is included in the desktop application's resources.

### Existing connection semantics

The current-output marker reflects the selected device's verified Windows playback
endpoint activation, not necessarily the system's default audio endpoint. The tooltip
explains this distinction. When Bluetooth is connected but Windows playback is inactive,
retain the secondary text-only release action so both original operations remain available.
