using System.Text.Json.Serialization;

namespace DiagnosticWorkbench;

public sealed class EventRecord
{
    [JsonPropertyName("tick")]
    public int Tick { get; init; }

    [JsonPropertyName("source")]
    public string Source { get; init; } = string.Empty;

    [JsonPropertyName("type")]
    public string Type { get; init; } = string.Empty;

    [JsonPropertyName("severity")]
    public string Severity { get; init; } = string.Empty;

    [JsonPropertyName("node")]
    public string Node { get; init; } = string.Empty;

    [JsonPropertyName("nodeId")]
    public int NodeId { get; init; }

    [JsonPropertyName("state")]
    public string State { get; init; } = string.Empty;

    [JsonPropertyName("frameId")]
    public string? FrameId { get; init; }

    [JsonPropertyName("message")]
    public string Message { get; init; } = string.Empty;
}

