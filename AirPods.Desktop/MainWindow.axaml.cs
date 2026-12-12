using Avalonia.Controls;
using Avalonia.Interactivity;
using Avalonia.Threading;

namespace AirPods.Desktop;

public sealed partial class MainWindow : Window
{
    private readonly DispatcherTimer timer = new() { Interval = TimeSpan.FromSeconds(2) };
    private AirPodsViewModel ViewModel => (AirPodsViewModel)DataContext!;

    public MainWindow()
    {
        InitializeComponent();
        timer.Tick += async (_, _) => await ViewModel.CheckPlaybackAsync();
        Opened += async (_, _) =>
        {
            timer.Start();
            await ViewModel.RefreshAsync();
        };
        Closed += (_, _) => timer.Stop();
    }

    private async void Reload(object? sender, RoutedEventArgs args) => await ViewModel.RefreshAsync();
    private async void Connect(object? sender, RoutedEventArgs args) => await ViewModel.SwitchAsync(true);
    private async void Release(object? sender, RoutedEventArgs args) => await ViewModel.SwitchAsync(false);
}
