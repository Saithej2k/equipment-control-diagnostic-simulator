using System.IO;
using System.Text.Json;

namespace DiagnosticWorkbench;

public sealed class EventLogReader
{
    private static readonly JsonSerializerOptions Options = new()
    {
        PropertyNameCaseInsensitive = true
    };

    public IReadOnlyList<EventRecord> Read(string path)
    {
        var events = new List<EventRecord>();

        foreach (var line in File.ReadLines(path))
        {
            if (string.IsNullOrWhiteSpace(line))
            {
                continue;
            }

            var record = JsonSerializer.Deserialize<EventRecord>(line, Options);
            if (record is not null)
            {
                events.Add(record);
            }
        }

        return events;
    }
}
