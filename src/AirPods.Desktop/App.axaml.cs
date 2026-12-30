using AirPods.Interop;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Markup.Xaml;
using Avalonia.Threading;

namespace AirPods.Desktop;

public sealed partial class App : Application
{
    private MainWindow? window;
    private bool quitting;

    public override void Initialize() => AvaloniaXamlLoader.Load(this);

    public override void OnFrameworkInitializationCompleted()
    {
        if (ApplicationLifetime is IClassicDesktopStyleApplicationLifetime desktop)
        {
            desktop.ShutdownMode = ShutdownMode.OnExplicitShutdown;
            bool mock = desktop.Args?.Contains("--mock", StringComparer.Ordinal) == true;
            IAirPodsService service = mock ? new MockAirPodsService() : new NativeAirPodsService();
            window = new MainWindow { DataContext = new AirPodsViewModel(service, mock) };
            if (desktop.Args?.Contains("--tray", StringComparer.Ordinal) != true)
                desktop.MainWindow = window;
        }
        base.OnFrameworkInitializationCompleted();
        if (ApplicationLifetime is IClassicDesktopStyleApplicationLifetime lifetime &&
            lifetime.Args?.Contains("--mock", StringComparer.Ordinal) != true &&
            TrayIcon.GetIcons(this)?.FirstOrDefault()?.Menu is { } menu)
        {
            _ = CheckForUpdateAsync(lifetime, menu);
        }
    }

    private async Task CheckForUpdateAsync(
        IClassicDesktopStyleApplicationLifetime desktop, NativeMenu menu)
    {
        var updates = new UpdateService();
        var update = await Task.Run(updates.CheckAndDownloadAsync);
        if (update is null) return;

        await Dispatcher.UIThread.InvokeAsync(() =>
        {
            if (quitting) return;

            var restart = new NativeMenuItem { Header = "Update ready, restart to apply" };
            restart.Click += async (_, _) =>
            {
                if (quitting || window is not { } mainWindow ||
                    !updates.TryScheduleRestart(update, desktop.Args)) return;

                await ShutDownAsync(mainWindow, desktop);
            };
            menu.Items.Insert(menu.Items.Count - 1, restart);
        });
    }

    private void OpenAirPods(object? sender, EventArgs args)
    {
        if (quitting || window is not { } mainWindow ||
            ApplicationLifetime is not IClassicDesktopStyleApplicationLifetime desktop) return;

        desktop.MainWindow = mainWindow;
        if (mainWindow.WindowState == WindowState.Minimized)
            mainWindow.WindowState = WindowState.Normal;
        if (!mainWindow.IsVisible) mainWindow.Show();
        mainWindow.Activate();
    }

    private async void Quit(object? sender, EventArgs args)
    {
        if (quitting || window is not { } mainWindow ||
            ApplicationLifetime is not IClassicDesktopStyleApplicationLifetime desktop) return;

        await ShutDownAsync(mainWindow, desktop);
    }

    private async Task ShutDownAsync(
        MainWindow mainWindow, IClassicDesktopStyleApplicationLifetime desktop)
    {
        quitting = true;
        try
        {
            await mainWindow.PrepareToQuitAsync();
        }
        finally
        {
            desktop.Shutdown();
        }
    }
}
