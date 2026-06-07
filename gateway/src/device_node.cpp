#include "device_node.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ecd {
namespace {

constexpr double reflectedTripThresholdW = 275.0;
constexpr int reflectedTripTicks = 5;
constexpr int strikeTimeoutTicks = 14;
constexpr double minimumStrikeDeliveredW = 20.0;

} // namespace

DeviceNode::DeviceNode(
    uint8_t id,
    std::string name,
    double limit,
    double responseRate,
    bool requiresHoming,
    DeviceModel model)
    : id_(id),
      name_(std::move(name)),
      limit_(limit),
      responseRate_(responseRate),
      requiresHoming_(requiresHoming),
      model_(model)
{
    if (model_ == DeviceModel::RfGenerator) {
        state_ = ECD_STATE_SAFE;
    }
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

double DeviceNode::setpoint() const
{
    return setpoint_;
}

double DeviceNode::forwardPower() const
{
    return rfForwardPower_;
}

double DeviceNode::reflectedPower() const
{
    return rfReflectedPower_;
}

double DeviceNode::deliveredPower() const
{
    return rfDeliveredPower_;
}

int16_t DeviceNode::matchPosition() const
{
    return rfMatchPosition_;
}

uint8_t DeviceNode::faultFlags() const
{
    return rfFaultFlags_;
}

bool DeviceNode::isHealthy() const
{
    return state_ != ECD_STATE_ALARM && state_ != ECD_STATE_FAULT && state_ != ECD_STATE_OFFLINE;
}

std::vector<CanFrame> DeviceNode::handleCommand(int tick, const CanFrame &frame, EventLogger &logger)
{
    if (model_ == DeviceModel::RfGenerator) {
        return handleRfCommand(tick, frame, logger);
    }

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
    if (model_ == DeviceModel::RfGenerator) {
        return sampleRf(tick, logger);
    }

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

void DeviceNode::injectMismatch(double mismatch)
{
    rfMismatch_ = std::clamp(mismatch, 0.02, 0.95);
    rfMatchPosition_ = static_cast<int16_t>(std::clamp(-120.0 + rfMismatch_ * 210.0, -120.0, 120.0));
}

void DeviceNode::injectOverTemperature()
{
    rfFaultFlags_ |= ECD_RF_FAULT_OVER_TEMPERATURE;
    alarm_ = ECD_ALARM_OVER_TEMPERATURE;
    state_ = ECD_STATE_SAFE;
    rfEnabled_ = false;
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
    case ECD_COMMAND_RF_ENABLE:
    case ECD_COMMAND_RF_DISABLE:
        return model_ == DeviceModel::RfGenerator;
    case ECD_COMMAND_NONE:
    default:
        return true;
    }
}

void DeviceNode::enterAlarm(AlarmCode alarm)
{
    alarm_ = alarm;
    state_ = model_ == DeviceModel::RfGenerator ? ECD_STATE_FAULT : ECD_STATE_ALARM;
}

std::vector<CanFrame> DeviceNode::handleRfCommand(int tick, const CanFrame &frame, EventLogger &logger)
{
    sequence_++;
    const bool enable = frame.command != ECD_COMMAND_RF_DISABLE && frame.data[5] != 0u;
    const double requestedSetpoint = frame.value;

    logger.log(
        tick,
        name_,
        "RF_RPDO_RX",
        "setpoint " + std::to_string(requestedSetpoint) + " W ramp " + std::to_string(frame.rampRate),
        id_,
        state_,
        frame.id);

    if (frame.command == ECD_COMMAND_INITIALIZE || frame.command == ECD_COMMAND_RECOVER) {
        rfEnabled_ = false;
        setpoint_ = 0.0;
        rfForwardPower_ = 0.0;
        rfReflectedPower_ = 0.0;
        rfDeliveredPower_ = 0.0;
        rfIntegrator_ = 0.0;
        rfFaultFlags_ = ECD_RF_FAULT_NONE;
        alarm_ = ECD_ALARM_NONE;
        state_ = ECD_STATE_STANDBY;
        logger.log(tick, name_, "STATE", "RF generator is Standby", id_, state_);
        return publishRfFrames();
    }

    if (frame.command == ECD_COMMAND_SHUTDOWN || !enable) {
        rfEnabled_ = false;
        setpoint_ = 0.0;
        rfForwardPower_ = 0.0;
        rfReflectedPower_ = 0.0;
        rfDeliveredPower_ = 0.0;
        state_ = ECD_STATE_SAFE;
        alarm_ = ECD_ALARM_NONE;
        logger.log(tick, name_, "STATE", "RF output disabled and safe", id_, state_);
        return publishRfFrames();
    }

    if (requestedSetpoint > limit_) {
        rfFaultFlags_ |= ECD_RF_FAULT_SETPOINT_RANGE;
        enterAlarm(ECD_ALARM_LIMIT_VIOLATION);
        rfEnabled_ = false;
        setpoint_ = 0.0;
        logger.log(tick, name_, "ALARM", "RF setpoint over range", id_, state_, frame.id, "error");
        return publishRfFrames();
    }

    rfEnabled_ = true;
    setpoint_ = requestedSetpoint;
    rfMode_ = frame.regulationMode;
    rfRampRate_ = frame.rampRate == 0 ? 80 : frame.rampRate;

    if (state_ == ECD_STATE_SAFE || state_ == ECD_STATE_STANDBY || state_ == ECD_STATE_SHUTDOWN) {
        state_ = ECD_STATE_RAMP;
        strikeTicks_ = 0;
        regulateTicks_ = 0;
    }

    logger.log(tick, name_, "STATE", "RF command accepted in " + stateName(state_), id_, state_);
    return publishRfFrames();
}

std::vector<CanFrame> DeviceNode::sampleRf(int tick, EventLogger &logger)
{
    if (state_ == ECD_STATE_OFFLINE) {
        return {};
    }

    if (!rfEnabled_) {
        if (state_ != ECD_STATE_SAFE && state_ != ECD_STATE_STANDBY) {
            state_ = ECD_STATE_STANDBY;
        }
        return publishRfFrames();
    }

    if (state_ == ECD_STATE_FAULT || state_ == ECD_STATE_SAFE) {
        return publishRfFrames();
    }

    if (rfForwardPower_ < setpoint_) {
        rfForwardPower_ = std::min(setpoint_, rfForwardPower_ + static_cast<double>(rfRampRate_));
        state_ = ECD_STATE_RAMP;
    }

    if (rfMismatch_ > 0.07) {
        rfMismatch_ = std::max(0.07, rfMismatch_ - 0.055);
        rfMatchPosition_ = static_cast<int16_t>(std::clamp(static_cast<double>(rfMatchPosition_) + 7.0, -120.0, 120.0));
        state_ = ECD_STATE_MATCH_TUNE;
    } else {
        rfIntegrator_ += (setpoint_ - rfDeliveredPower_) * 0.015;
        const double proportional = (setpoint_ - rfDeliveredPower_) * 0.18;
        if (rfMode_ == ECD_RF_MODE_DELIVERED) {
            rfForwardPower_ = std::clamp(rfForwardPower_ + proportional + rfIntegrator_, 0.0, limit_);
        }
        state_ = ECD_STATE_REGULATE;
        regulateTicks_++;
    }

    rfReflectedPower_ = std::max(0.0, rfForwardPower_ * rfMismatch_);
    rfDeliveredPower_ = std::max(0.0, rfForwardPower_ - rfReflectedPower_);
    measurement_ = rfDeliveredPower_;

    logger.log(
        tick,
        name_,
        "RF_TELEMETRY",
        "forward " + std::to_string(rfForwardPower_) + " W reflected " + std::to_string(rfReflectedPower_) + " W delivered " + std::to_string(rfDeliveredPower_) + " W",
        id_,
        state_);

    if (rfReflectedPower_ > reflectedTripThresholdW) {
        reflectedTripTicks_++;
        if (reflectedTripTicks_ >= reflectedTripTicks) {
            rfFaultFlags_ |= ECD_RF_FAULT_REFLECTED_POWER;
            enterAlarm(ECD_ALARM_REFLECTED_POWER_TRIP);
            rfForwardPower_ *= 0.35;
            rfDeliveredPower_ = std::max(0.0, rfForwardPower_ - rfReflectedPower_);
            rfEnabled_ = false;
            logger.log(tick, name_, "ALARM", "reflected-power trip folded output back to safe", id_, state_, std::nullopt, "error");
        }
    } else {
        reflectedTripTicks_ = 0;
    }

    if (setpoint_ > 100.0 && rfDeliveredPower_ < minimumStrikeDeliveredW) {
        strikeTicks_++;
        if (strikeTicks_ >= strikeTimeoutTicks) {
            rfFaultFlags_ |= ECD_RF_FAULT_STRIKE_TIMEOUT;
            enterAlarm(ECD_ALARM_STRIKE_TIMEOUT);
            rfEnabled_ = false;
            logger.log(tick, name_, "ALARM", "RF strike timeout", id_, state_, std::nullopt, "error");
        }
    } else {
        strikeTicks_ = 0;
    }

    if ((rfFaultFlags_ & ECD_RF_FAULT_OVER_TEMPERATURE) != 0u) {
        enterAlarm(ECD_ALARM_OVER_TEMPERATURE);
        rfEnabled_ = false;
        logger.log(tick, name_, "ALARM", "RF over-temperature interlock", id_, state_, std::nullopt, "error");
    }

    return publishRfFrames();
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

std::vector<CanFrame> DeviceNode::publishRfFrames() const
{
    std::vector<CanFrame> frames;
    frames.push_back(makeRfPowerTpdo(rfForwardPower_, rfReflectedPower_, rfDeliveredPower_, sequence_));
    frames.push_back(makeRfStatusTpdo(rfMatchPosition_, state_, rfFaultFlags_, alarm_, sequence_));
    if (state_ == ECD_STATE_FAULT || alarm_ != ECD_ALARM_NONE) {
        frames.push_back(makeAlarmFrame(id_, state_, alarm_, sequence_));
    }
    return frames;
}

} // namespace ecd
