using AirPods.Interop;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Markup.Xaml;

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

        quitting = true;
        await mainWindow.PrepareToQuitAsync();
        desktop.Shutdown();
    }
}
