using System.Collections.ObjectModel;
using System.ComponentModel;
using System.IO;
using System.Runtime.CompilerServices;

namespace DiagnosticWorkbench;

public sealed class DiagnosticViewModel : INotifyPropertyChanged
{
    private readonly EventLogReader reader = new();
    private readonly List<EventRecord> allEvents = new();
    private string? logPath;
    private string filterText = string.Empty;
    private string selectedSeverity = "All";
    private string statusText = "Open an event log";

    public ObservableCollection<EventRecord> FilteredEvents { get; } = new();
    public ObservableCollection<NodeSummary> NodeSummaries { get; } = new();
    public IReadOnlyList<string> SeverityOptions { get; } = new[] { "All", "info", "warn", "error" };

    public string FilterText
    {
        get => filterText;
        set
        {
            if (SetField(ref filterText, value))
            {
                ApplyFilter();
            }
        }
    }

    public string SelectedSeverity
    {
        get => selectedSeverity;
        set
        {
            if (SetField(ref selectedSeverity, value))
            {
                ApplyFilter();
            }
        }
    }

    public string StatusText
    {
        get => statusText;
        private set => SetField(ref statusText, value);
    }

    public event PropertyChangedEventHandler? PropertyChanged;

    public void LoadLog(string path)
    {
        logPath = path;
        allEvents.Clear();
        allEvents.AddRange(reader.Read(path));
        ApplyFilter();
        RebuildSummaries();
        StatusText = $"{Path.GetFileName(path)} - {allEvents.Count} events";
    }

    public void Refresh()
    {
        if (string.IsNullOrWhiteSpace(logPath))
        {
            StatusText = "Open an event log";
            return;
        }

        LoadLog(logPath);
    }

    private void ApplyFilter()
    {
        FilteredEvents.Clear();
        var text = filterText.Trim();

        foreach (var record in allEvents)
        {
            if (selectedSeverity != "All" && !string.Equals(record.Severity, selectedSeverity, StringComparison.OrdinalIgnoreCase))
            {
                continue;
            }

            if (!string.IsNullOrEmpty(text) && !Matches(record, text))
            {
                continue;
            }

            FilteredEvents.Add(record);
        }
    }

    private static bool Matches(EventRecord record, string text)
    {
        return Contains(record.Type, text)
               || Contains(record.Node, text)
               || Contains(record.State, text)
               || Contains(record.Message, text)
               || Contains(record.FrameId ?? string.Empty, text)
               || Contains(record.Source, text);
    }

    private static bool Contains(string value, string text)
    {
        return value.Contains(text, StringComparison.OrdinalIgnoreCase);
    }

    private void RebuildSummaries()
    {
        NodeSummaries.Clear();

        var nodeNames = allEvents
            .Where(e => e.NodeId > 0)
            .Select(e => e.Node)
            .Distinct(StringComparer.OrdinalIgnoreCase)
            .OrderBy(n => n, StringComparer.OrdinalIgnoreCase);

        foreach (var node in nodeNames)
        {
            var events = allEvents.Where(e => string.Equals(e.Node, node, StringComparison.OrdinalIgnoreCase)).ToList();
            var last = events.OrderByDescending(e => e.Tick).FirstOrDefault();
            var alarms = events.Count(e => e.Type.Contains("ALARM", StringComparison.OrdinalIgnoreCase));

            NodeSummaries.Add(new NodeSummary
            {
                Node = node,
                State = last?.State ?? "Offline",
                LastTick = last?.Tick ?? -1,
                AlarmCount = alarms
            });
        }
    }

    private bool SetField<T>(ref T field, T value, [CallerMemberName] string? propertyName = null)
    {
        if (EqualityComparer<T>.Default.Equals(field, value))
        {
            return false;
        }

        field = value;
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
        return true;
    }
}
