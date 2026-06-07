using System.Windows.Media;

namespace DiagnosticWorkbench;

public sealed class NodeSummary
{
    public string Node { get; init; } = string.Empty;
    public string State { get; init; } = "Offline";
    public int LastTick { get; init; }
    public int AlarmCount { get; init; }

    public string LastTickText => LastTick >= 0 ? $"last tick {LastTick}" : "no telemetry";
    public string AlarmText => AlarmCount == 1 ? "1 alarm" : $"{AlarmCount} alarms";

    public Brush StateBrush
    {
        get
        {
            return State switch
            {
                "Alarm" => Brushes.Firebrick,
                "Shutdown" => Brushes.SlateGray,
                "Executing" => Brushes.SeaGreen,
                "Homed" => Brushes.DarkCyan,
                "Ready" => Brushes.RoyalBlue,
                _ => Brushes.DarkSlateGray
            };
        }
    }
}

