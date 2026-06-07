#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "can_frame.hpp"
#include "event_log.hpp"

namespace ecd {

class DeviceNode {
public:
    DeviceNode(uint8_t id, std::string name, double limit, double responseRate, bool requiresHoming);

    uint8_t id() const;
    const std::string &name() const;
    NodeState state() const;
    AlarmCode alarm() const;
    double measurement() const;
    bool isHealthy() const;

    std::vector<CanFrame> handleCommand(int tick, const CanFrame &frame, EventLogger &logger);
    std::vector<CanFrame> sample(int tick, EventLogger &logger);
    void holdMeasurementFor(int ticks);

private:
    bool canApply(CommandCode command) const;
    void enterAlarm(AlarmCode alarm);
    std::vector<CanFrame> publishFrames() const;

    uint8_t id_;
    std::string name_;
    double limit_;
    double responseRate_;
    bool requiresHoming_;
    NodeState state_ = ECD_STATE_OFFLINE;
    AlarmCode alarm_ = ECD_ALARM_NONE;
    double measurement_ = 0.0;
    double setpoint_ = 0.0;
    uint16_t sequence_ = 0;
    int staleHoldTicks_ = 0;
};

} // namespace ecd

