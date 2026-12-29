# AirPods2Windows screenshots

The Avalonia desktop smoke test renders these screenshots from the actual
window with simulated paired devices. The captures show app content at 100%
scale in light and dark mode. Windows title-bar chrome and tray behavior
require separate checks.

![AirPods2Windows light mode](switcher-light.png)
![AirPods2Windows dark mode](switcher-dark.png)

Regenerate the captures from the repository root:

~~~powershell
dotnet run --project tests/desktop-smoke -c Release -- build/desktop-smoke
~~~

Use `three-devices-light-100.png` and `three-devices-dark-100.png` from
the output directory for these references.
