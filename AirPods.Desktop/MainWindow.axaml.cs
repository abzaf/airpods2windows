using Avalonia.Controls;
using Avalonia.Interactivity;
using Avalonia.Threading;
using AirPods.Interop;
using System.Security.Cryptography;

namespace AirPods.Desktop;

public sealed partial class MainWindow : Window
{
    private readonly DispatcherTimer timer = new() { Interval = TimeSpan.FromSeconds(2) };
    private AirPodsViewModel ViewModel => (AirPodsViewModel)DataContext!;
    private bool closing;
    private bool readyToClose;

    public MainWindow()
    {
        InitializeComponent();
        timer.Tick += async (_, _) =>
        {
            await Task.WhenAll(ViewModel.Live.UpdateAsync(), ViewModel.CheckPlaybackAsync());
        };
        Opened += async (_, _) =>
        {
            timer.Start();
            await ViewModel.RefreshAsync();
        };
        Closing += CloseMonitor;
    }

    private async void CloseMonitor(object? sender, WindowClosingEventArgs args)
    {
        if (readyToClose) return;
        args.Cancel = true;
        if (closing) return;
        closing = true;
        timer.Stop();
        await ViewModel.Live.CloseAsync();
        readyToClose = true;
        Dispatcher.UIThread.Post(Close);
    }

    private async void Reload(object? sender, RoutedEventArgs args) => await ViewModel.RefreshAsync();
    private async void Connect(object? sender, RoutedEventArgs args) => await ViewModel.SwitchAsync(true);
    private async void Release(object? sender, RoutedEventArgs args) => await ViewModel.SwitchAsync(false);
    private void DeviceChanged(object? sender, SelectionChangedEventArgs args)
    {
        if (KeyInput is not null) KeyInput.Text = "";
        if (KeyFeedback is not null) KeyFeedback.Text = "";
    }

    private void SaveIdentityKey(object? sender, RoutedEventArgs args)
    {
        var hex = (KeyInput.Text ?? "").Replace(" ", "").Replace("-", "");
        KeyInput.Text = "";
        if (hex.Length != 32)
        {
            KeyFeedback.Text = "Enter a 32-digit identity key.";
            return;
        }
        try
        {
            var key = Convert.FromHexString(hex);
            try { StoreIdentityKey(key, "Key saved for this device."); }
            finally { CryptographicOperations.ZeroMemory(key); }
        }
        catch (FormatException)
        {
            KeyFeedback.Text = "Enter a 32-digit hexadecimal identity key.";
        }
    }

    private void ClearIdentityKey(object? sender, RoutedEventArgs args) =>
        StoreIdentityKey(null, "Saved key removed.");

    private void StoreIdentityKey(byte[]? key, string message)
    {
        if (ViewModel.Selected is not { } device || ViewModel.IsMock) return;
        try
        {
            NativeBleService.SetIdentityKey(device.Address, key);
            ViewModel.Live.Restart();
            KeyFeedback.Text = message;
        }
        catch (Exception)
        {
            KeyFeedback.Text = "Windows couldn’t update the saved key.";
        }
    }
}
