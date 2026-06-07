#pragma once

#include <cstdint>
#include <fstream>
#include <optional>
#include <string>

#include "can_frame.hpp"

namespace ecd {

class EventLogger {
public:
    explicit EventLogger(std::string path);

    void log(
        int tick,
        std::string source,
        std::string type,
        std::string message,
        uint8_t nodeId = 0,
        NodeState state = ECD_STATE_OFFLINE,
        std::optional<uint32_t> frameId = std::nullopt,
        std::string severity = "info");

    const std::string &path() const;

private:
    std::ofstream output_;
    std::string path_;
};

} // namespace ecd

