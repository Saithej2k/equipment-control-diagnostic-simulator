#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "can_frame.hpp"
#include "event_log.hpp"

namespace ecd {

struct FaultRule {
    int tick = 0;
    std::string action;
    uint32_t frameId = 0;
    uint8_t nodeId = 0;
    double value = 0.0;
    std::string notes;
};

struct DelayedFrame {
    int releaseTick = 0;
    CanFrame frame;
    std::string notes;
};

class FaultInjector {
public:
    static FaultInjector load(const std::string &path);

    bool enabled() const;
    std::vector<CanFrame> transmit(int tick, CanFrame frame, const std::string &source, EventLogger &logger);
    std::vector<CanFrame> release(int tick, EventLogger &logger);
    std::vector<FaultRule> rulesAt(int tick, const std::string &action) const;

private:
    bool matches(const FaultRule &rule, const CanFrame &frame) const;

    std::vector<FaultRule> rules_;
    std::vector<DelayedFrame> delayed_;
};

std::vector<FaultRule> loadFaultRules(const std::string &path);

} // namespace ecd

