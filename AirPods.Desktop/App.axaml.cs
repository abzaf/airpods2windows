using AirPods.Interop;
using Avalonia;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Markup.Xaml;

namespace AirPods.Desktop;

public sealed partial class App : Application
{
    public override void Initialize() => AvaloniaXamlLoader.Load(this);

    public override void OnFrameworkInitializationCompleted()
    {
        if (ApplicationLifetime is IClassicDesktopStyleApplicationLifetime desktop)
        {
            bool mock = desktop.Args?.Contains("--mock", StringComparer.Ordinal) == true;
            IAirPodsService service = mock ? new MockAirPodsService() : new NativeAirPodsService();
            desktop.MainWindow = new MainWindow { DataContext = new AirPodsViewModel(service, mock) };
        }
        base.OnFrameworkInitializationCompleted();
    }
}
