# AirPods Switcher design

## 1. Design tokens

Every value is a starting point. All are **[easy]** to change (one resource or property) unless marked.

### Color

| Token | Light | Dark |
| --- | --- | --- |
| WindowSurface | `#F5F5F7` | `#1C1C1E` |
| PageSurface (device card, solid) | `#FFFFFF` | `#2C2C2E` |
| MainText | `#1D1D1F` | `#F5F5F7` |
| MutedText | `#616168` | `#AEAEB2` |
| Separator | `#D2D2D7` | `#38383A` |
| Accent | `#007AFF` | `#0A84FF` |
| GlassTint | `#18FFFFFF` | `#6010141C` |

Theme follows Windows (`RequestedThemeVariant="Default"`).

### Shape, glass, type, space, motion

| Token | Value |
| --- | --- |
| Radius: device card | 24 |
| Radius: control bar | 28 (capsule) |
| Control bar height | 64 (48 DIP buttons and 8 DIP padding) |
| Radius: buttons | capsule |
| Radius: small elements | 10 |
| Glass preset (light / dark) | `Regular` (blur 10) / `Dark` (blur 18) |
| Reduced transparency | `GlassTheme.SurfaceStyle="Solid"` |
| Font | `Segoe UI Variable Text, Segoe UI` |
| Type: device name | 20 SemiBold |
| Type: battery value | 20 Light |
| Type: battery label | 11 Regular, muted |
| Type: body / button | 14 Regular / 14 SemiBold |
| Type: caption | 12 Regular |
| Spacing scale | 4 / 8 / 16 / 24 |
| Window width | 380 (min 360) |
| Carousel height (fixed, so the window doesn't jump) | 300 |
| Carousel slide | 220 ms, QuadraticEaseOut |
| Window entrance | 180 ms, CubicEaseOut |

Don't bundle Apple's SF Pro font in a Windows app. Its license is for Apple platforms.

## 2. Libraries

**Primary: `LiquidGlassAvaloniaUI` 1.2.0** (MIT)

```powershell
dotnet add src/AirPods.Desktop/AirPods.Desktop.csproj package LiquidGlassAvaloniaUI --version 1.2.0
```

- Needs Avalonia 12.2.1+ with the Skia renderer. Matches your app.
- Namespace: `xmlns:glass="using:LiquidGlassAvaloniaUI"`
- Use: `LiquidGlassSurface` (`Preset`, `CornerRadius`, `Tint`, `BlurRadius`), `GlassButton` (`ButtonStyle="Prominent"`, `AccentColor`), `GlassIconButton`, `GlassPageControl` (`PageCount`, `CurrentPage`)
- Keep your Fluent2 theme. This library needs no theme import.
- Caveat: it's new (1.2.0 shipped Dec 15, 2026) and mostly one maintainer. Pin the version.

**Fallback: `Cupertino.Avalonia` 0.2.0-preview** (MIT)

```powershell
dotnet add package Cupertino.Avalonia --version 0.2.0-preview
```

```xml
<!-- xmlns:cupertino="https://cupertino.avaloniaui.net" -->
<FluentTheme />
<cupertino:CupertinoTheme />
```

It themes the whole app Apple-style and has its own Liquid Glass. The cost: move **all** Avalonia packages down to 12.1.1, and check that Fluent2 still works there. Only worth it if you want the full Apple control set. Don't install both.

**No library at all:** solid translucent brushes. It looks flatter and nothing breaks.

## 3. Main window layout

```text
+------------------------------------+  native Windows title bar
|  AirPods Switcher          [↻]     |  header
|                                    |
|           [ artwork ]              |
|          Device name               |
|          Connection status         |
|        ~80%   ~75%      ~60%        |
|        Left   Right    Case        |
|                                    |
|  status / feedback line            |  status
|   (  • o o  )                      |  glass: page dots
|  (  Verify  |  Switch to AirPods ) |  glass: control bar
+------------------------------------+
```

**Zones**

- **Header:** app name (14 SemiBold) and a Refresh icon button.
- **Carousel:** one page per paired Bluetooth device.
- **Status:** one caption line for `Feedback` and `VerificationStatus`. Reserve two lines of height. Errors wrap and stay visible.
- **Controls:** page dots, then a floating control bar.

**Each device page**

- Centered artwork up to 100 DIP high with a soft radial glow. Use the existing earbuds-and-case image for AirPods and a generic Bluetooth icon otherwise. Center the device name and one muted status line underneath.
- AirPods only: center the estimated percentage inside a 64 DIP ring with a 4 DIP stroke and place the component label below. Use the separator color for the track and green above 40%, amber from 20% through 40%, and red below 20%. Use 12 DIP of vertical card padding.
- Show a reading only when it exists. Never show missing data as `0%`. Keep the `~` on percentages.
- "Current output" with a check when Windows playback is active.
- Live readings exist only for the **selected** device. Other pages show name and "Not selected".

**Primary button**

| Page you're viewing | Button | Action |
| --- | --- | --- |
| Selected, playback inactive | Switch to AirPods / Connect to Windows | existing `SwitchAsync(true)` |
| Selected, playback active | Release from Windows | existing `SwitchAsync(false)` |
| Not selected | Use this device | sets `Selected` |

- Keep the secondary "Release from Windows" when Bluetooth is connected but playback is inactive.
- "Verify" appears only when `Live.CanVerify` and you're on the selected page.
- Disable buttons while busy.

**Page indication:** `GlassPageControl` dots bound to the viewed page, as the only multi-device cue. Show them with two or more devices and allow tapping.

**Where glass goes** (Apple's rule: Liquid Glass is a floating layer for controls and navigation, not for content)

- Glass: control bar surface, page dots, Refresh button. Put a solid primary capsule on the right and a translucent Verify capsule on the left when available.
- Not glass: window background, device pages, battery readouts, text.
- Don't stack glass on glass. The control bar is one surface.
- Glass refracts what's behind it inside the app. Over a flat background it will look subtle. If it looks dead, let the bottom of the device card run slightly under the bar, or add a faint static gradient. Don't add glass to content to compensate.

## 4. Animation

**Hero: the carousel slide.** 220 ms, QuadraticEaseOut. Drag follows the pointer and snaps.

**Secondary: window entrance** when opened from the tray. Opacity 0 to 1 and 8 px upward rise, 180 ms, CubicEaseOut. Runs on each show, not on data refresh.

**Everything else stays static.** No battery count-ups, pulsing, shimmer, spinning artwork, parallax, animated page content, or glass merging. Turn off button springs (`IsSpringInteractive="False"`). Hover and pressed are instant color changes.

**Reduced motion** (Windows "Animation effects" off): set `PageTransition` to null and skip the entrance. Use an instant page change at the end of a swipe. The dots and arrow keys also navigate instantly.

## 5. Carousel implementation notes

```xml
<Carousel Height="300"
          ItemsSource="{Binding Devices}"
          SelectedIndex="{Binding ViewedIndex, Mode=TwoWay}"
          IsSwipeEnabled="True"
          ViewportFraction="1.0">
  <Carousel.PageTransition>
    <PageSlide Orientation="Horizontal" Duration="0:0:0.22" />
  </Carousel.PageTransition>
  <!-- ItemTemplate: device page -->
</Carousel>
```

- `ViewedIndex` is **new**. Don't bind the carousel to `Selected`. When devices load or refresh, set `ViewedIndex` to the selected device's index.
- Bind `GlassPageControl.CurrentPage` to the same `ViewedIndex`.
- `PageTransition` must be non-null or pages jump with no animation. Use `SlideInEasing` and `SlideOutEasing` with `QuadraticEaseOut` for the full-width page transition.
- `IsSwipeEnabled` covers touch and pen. Enable mouse input on the built-in swipe recognizer. Support Left/Right arrow keys and check touchpad behavior by hand.

See [screenshots of the desktop app](refs/REFERENCE.md).
