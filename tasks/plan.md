# AirPods2Windows notification-area app

Launch AirPods2Windows from File Explorer or a shortcut, then use its notification-area icon to reopen the existing controls. Closing the window with **X** hides it. **Quit** exits the app. An optional sign-in shortcut starts the app with only the icon visible. This is a follow-on to the [switching spike](../docs/spike/spikePRD.md).

## Desktop lifecycle

- Define one application-level Avalonia `TrayIcon` in [App.axaml](../AirPods.Desktop/App.axaml) with an AirPods tooltip and a bundled `.ico` asset with 16 px and 32 px sizes. A left-click opens or activates the window. The right-click menu offers **Open AirPods** and **Quit**. [Avalonia TrayIcon](https://docs.avaloniaui.net/controls/navigation/trayicon/) · [Microsoft icon guidance](https://learn.microsoft.com/en-us/windows/win32/shell/notification-area#add-a-notification-icon)
- Keep one window and view model per process. Use `OnExplicitShutdown` so the app can run with its window hidden. A regular launch opens the window. The proposed `--tray` flag leaves it hidden until requested and can be combined with `--mock`. [Avalonia shutdown modes](https://docs.avaloniaui.net/api/avalonia/controls/shutdownmode)
- [MainWindow.axaml.cs](../AirPods.Desktop/MainWindow.axaml.cs) currently refreshes and starts the polling timer on first open. Its close handler stops the timer and permanently closes the live status view model. Make user close hide the window and move the existing cleanup to the actual exit path. Let the existing monitoring continue after the first open so the selected device and its status are ready when the window reopens. Keep tray-only launch idle until the first open.
- Publish the Windows x64 app and its dependencies to a stable folder. Build the native DLL first and check that `AirPodsNative.dll` is alongside the executable in the publish output. Document a shortcut to that executable, with `--tray` in a per-user `shell:startup` shortcut for optional launch at sign-in. [Deploy with .NET publish](https://learn.microsoft.com/en-us/dotnet/core/tools/dotnet-publish) · [Windows startup applications](https://support.microsoft.com/en-us/windows/experience/startup-boot/configure-startup-applications-in-windows)

## Implementation order

1. Wire the notification-area icon to the existing window and its exit path.
2. Add the tray-only launch mode and verify it in simulation.
3. Document and verify launch from File Explorer and at sign-in.
4. Run the switching acceptance checks through the reopened window.

The [implementation checklist](todo.md) lists the touched files and pass criteria for each step.

## Risks to verify

| Risk | Check |
| --- | --- |
| Hiding the window runs final BLE cleanup | Reopen repeatedly and confirm the selected device and live updates still work. |
| Quit overlaps with an update or switch | Stop polling, let in-flight work finish as needed, and complete monitor cleanup before normal exit. Test repeated Quit requests. |
| Windows places the icon in the overflow | Look under the taskbar chevron and verify that the icon's menu is accessible there. |
| The desktop opens during sign-in | Verify `--tray` from a shortcut, then confirm that the icon appears and no window opens on sign-in. |
