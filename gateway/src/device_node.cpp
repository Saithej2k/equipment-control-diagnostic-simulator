#include "device_node.hpp"

#include <cmath>
#include <sstream>
#include <utility>

namespace ecd {

DeviceNode::DeviceNode(uint8_t id, std::string name, double limit, double responseRate, bool requiresHoming)
    : id_(id),
      name_(std::move(name)),
      limit_(limit),
      responseRate_(responseRate),
      requiresHoming_(requiresHoming)
{
}

uint8_t DeviceNode::id() const
{
    return id_;
}

const std::string &DeviceNode::name() const
{
    return name_;
}

NodeState DeviceNode::state() const
{
    return state_;
}

AlarmCode DeviceNode::alarm() const
{
    return alarm_;
}

double DeviceNode::measurement() const
{
    return measurement_;
}

bool DeviceNode::isHealthy() const
{
    return state_ != ECD_STATE_ALARM && state_ != ECD_STATE_OFFLINE;
}

std::vector<CanFrame> DeviceNode::handleCommand(int tick, const CanFrame &frame, EventLogger &logger)
{
    sequence_++;
    logger.log(
        tick,
        name_,
        "COMMAND_RX",
        "received " + commandName(frame.command) + " setpoint " + std::to_string(frame.value),
        id_,
        state_,
        frame.id);

    if (std::abs(frame.value) > limit_ && frame.command == ECD_COMMAND_EXECUTE) {
        enterAlarm(ECD_ALARM_LIMIT_VIOLATION);
        logger.log(tick, name_, "ALARM", "limit violation: setpoint exceeds node limit", id_, state_, frame.id, "error");
        return publishFrames();
    }

    if (!canApply(frame.command)) {
        enterAlarm(ECD_ALARM_INVALID_TRANSITION);
        logger.log(tick, name_, "ALARM", "invalid transition rejected", id_, state_, frame.id, "error");
        return publishFrames();
    }

    switch (frame.command) {
    case ECD_COMMAND_INITIALIZE:
        state_ = ECD_STATE_READY;
        alarm_ = ECD_ALARM_NONE;
        setpoint_ = 0.0;
        break;
    case ECD_COMMAND_CALIBRATE:
        state_ = ECD_STATE_READY;
        alarm_ = ECD_ALARM_NONE;
        measurement_ = 0.0;
        break;
    case ECD_COMMAND_HOME:
        state_ = ECD_STATE_HOMED;
        alarm_ = ECD_ALARM_NONE;
        setpoint_ = 0.0;
        break;
    case ECD_COMMAND_EXECUTE:
        state_ = ECD_STATE_EXECUTING;
        alarm_ = ECD_ALARM_NONE;
        setpoint_ = frame.value;
        break;
    case ECD_COMMAND_SHUTDOWN:
        state_ = ECD_STATE_SHUTDOWN;
        alarm_ = ECD_ALARM_NONE;
        setpoint_ = 0.0;
        break;
    case ECD_COMMAND_RECOVER:
        state_ = ECD_STATE_READY;
        alarm_ = ECD_ALARM_NONE;
        setpoint_ = 0.0;
        staleHoldTicks_ = 0;
        break;
    case ECD_COMMAND_NONE:
    default:
        break;
    }

    logger.log(tick, name_, "STATE", "state is " + stateName(state_), id_, state_);
    return publishFrames();
}

std::vector<CanFrame> DeviceNode::sample(int tick, EventLogger &logger)
{
    if (state_ == ECD_STATE_OFFLINE) {
        return {};
    }

    if (staleHoldTicks_ > 0) {
        staleHoldTicks_--;
        logger.log(tick, name_, "MEASUREMENT_STALE", "measurement held for replay", id_, state_, std::nullopt, "warn");
    } else if (state_ == ECD_STATE_READY || state_ == ECD_STATE_HOMED || state_ == ECD_STATE_EXECUTING) {
        measurement_ += (setpoint_ - measurement_) * responseRate_;
    }

    sequence_++;
    std::vector<CanFrame> frames;
    frames.push_back(makeMeasurementFrame(id_, state_, measurement_, sequence_));
    if (tick % 3 == 0 || state_ == ECD_STATE_ALARM || state_ == ECD_STATE_SHUTDOWN) {
        frames.push_back(makeHeartbeatFrame(id_, state_, alarm_, sequence_));
    }
    if (state_ == ECD_STATE_ALARM) {
        frames.push_back(makeAlarmFrame(id_, state_, alarm_, sequence_));
    }
    return frames;
}

void DeviceNode::holdMeasurementFor(int ticks)
{
    staleHoldTicks_ = ticks;
}

bool DeviceNode::canApply(CommandCode command) const
{
    if (state_ == ECD_STATE_ALARM) {
        return command == ECD_COMMAND_RECOVER;
    }

    switch (command) {
    case ECD_COMMAND_INITIALIZE:
        return state_ == ECD_STATE_OFFLINE || state_ == ECD_STATE_SHUTDOWN;
    case ECD_COMMAND_CALIBRATE:
        return state_ == ECD_STATE_READY;
    case ECD_COMMAND_HOME:
        return state_ == ECD_STATE_READY;
    case ECD_COMMAND_EXECUTE:
        if (requiresHoming_) {
            return state_ == ECD_STATE_HOMED || state_ == ECD_STATE_EXECUTING;
        }
        return state_ == ECD_STATE_READY || state_ == ECD_STATE_EXECUTING;
    case ECD_COMMAND_SHUTDOWN:
        return state_ != ECD_STATE_OFFLINE;
    case ECD_COMMAND_RECOVER:
        return true;
    case ECD_COMMAND_NONE:
    default:
        return true;
    }
}

void DeviceNode::enterAlarm(AlarmCode alarm)
{
    alarm_ = alarm;
    state_ = ECD_STATE_ALARM;
}

std::vector<CanFrame> DeviceNode::publishFrames() const
{
    std::vector<CanFrame> frames;
    frames.push_back(makeHeartbeatFrame(id_, state_, alarm_, sequence_));
    frames.push_back(makeMeasurementFrame(id_, state_, measurement_, sequence_));
    if (state_ == ECD_STATE_ALARM) {
        frames.push_back(makeAlarmFrame(id_, state_, alarm_, sequence_));
    }
    return frames;
}

} // namespace ecd

