#include "event_log.hpp"

#include <filesystem>
#include <stdexcept>
#include <utility>

namespace ecd {
namespace {

std::string escapeJson(const std::string &value)
{
    std::string escaped;
    escaped.reserve(value.size());
    for (const char c : value) {
        switch (c) {
        case '\\':
            escaped += "\\\\";
            break;
        case '"':
            escaped += "\\\"";
            break;
        case '\n':
            escaped += "\\n";
            break;
        case '\r':
            escaped += "\\r";
            break;
        case '\t':
            escaped += "\\t";
            break;
        default:
            escaped += c;
            break;
        }
    }
    return escaped;
}

} // namespace

EventLogger::EventLogger(std::string path)
    : path_(std::move(path))
{
    const std::filesystem::path logPath(path_);
    if (logPath.parent_path().empty() == false) {
        std::filesystem::create_directories(logPath.parent_path());
    }

    output_.open(path_, std::ios::trunc);
    if (!output_) {
        throw std::runtime_error("unable to open event log: " + path_);
    }
}

void EventLogger::log(
    int tick,
    std::string source,
    std::string type,
    std::string message,
    uint8_t nodeId,
    NodeState state,
    std::optional<uint32_t> frameId,
    std::string severity)
{
    output_ << "{\"tick\":" << tick
            << ",\"source\":\"" << escapeJson(source) << "\""
            << ",\"type\":\"" << escapeJson(type) << "\""
            << ",\"severity\":\"" << escapeJson(severity) << "\""
            << ",\"node\":\"" << escapeJson(nodeName(nodeId)) << "\""
            << ",\"nodeId\":" << static_cast<int>(nodeId)
            << ",\"state\":\"" << escapeJson(stateName(state)) << "\"";

    if (frameId.has_value()) {
        output_ << ",\"frameId\":\"" << hexId(*frameId) << "\"";
    }

    output_ << ",\"message\":\"" << escapeJson(message) << "\"}\n";
}

const std::string &EventLogger::path() const
{
    return path_;
}

} // namespace ecd

