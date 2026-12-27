using Avalonia;
using Avalonia.Controls;
using Avalonia.Media;

namespace AirPods.Desktop;

public sealed class BatteryRing : Control
{
    public static readonly StyledProperty<int> PercentProperty =
        AvaloniaProperty.Register<BatteryRing, int>(nameof(Percent));
    public static readonly StyledProperty<IBrush?> TrackProperty =
        AvaloniaProperty.Register<BatteryRing, IBrush?>(nameof(Track));

    static BatteryRing() => AffectsRender<BatteryRing>(PercentProperty, TrackProperty);

    public int Percent { get => GetValue(PercentProperty); set => SetValue(PercentProperty, value); }
    public IBrush? Track { get => GetValue(TrackProperty); set => SetValue(TrackProperty, value); }

    public override void Render(DrawingContext context)
    {
        const double stroke = 4;
        var center = new Point(Bounds.Width / 2, Bounds.Height / 2);
        double radius = Math.Min(center.X, center.Y) - stroke / 2;
        if (radius <= 0) return;

        context.DrawEllipse(null, new Pen(Track, stroke), center, radius, radius);
        int charge = Math.Clamp(Percent, 0, 100);
        if (charge == 0) return;

        var pen = new Pen(charge > 40 ? Brushes.SeaGreen : charge >= 20 ? Brushes.DarkOrange : Brushes.Red,
            stroke, lineCap: PenLineCap.Round);
        if (charge == 100)
        {
            context.DrawEllipse(null, pen, center, radius, radius);
            return;
        }

        double angle = Math.Tau * charge / 100;
        var end = center + new Vector(radius * Math.Sin(angle), -radius * Math.Cos(angle));
        var arc = new StreamGeometry();
        using (var geometry = arc.Open())
        {
            geometry.BeginFigure(center - new Vector(0, radius), false);
            geometry.ArcTo(end, new Size(radius, radius), 0, charge > 50, SweepDirection.Clockwise);
            geometry.EndFigure(false);
        }
        context.DrawGeometry(null, pen, arc);
    }
}
