#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "can_frame.hpp"
#include "event_log.hpp"

namespace ecd {

enum class DeviceModel {
    Standard,
    RfGenerator
};

class DeviceNode {
public:
    DeviceNode(
        uint8_t id,
        std::string name,
        double limit,
        double responseRate,
        bool requiresHoming,
        DeviceModel model = DeviceModel::Standard);

    uint8_t id() const;
    const std::string &name() const;
    NodeState state() const;
    AlarmCode alarm() const;
    double measurement() const;
    double setpoint() const;
    double forwardPower() const;
    double reflectedPower() const;
    double deliveredPower() const;
    int16_t matchPosition() const;
    uint8_t faultFlags() const;
    bool isHealthy() const;

    std::vector<CanFrame> handleCommand(int tick, const CanFrame &frame, EventLogger &logger);
    std::vector<CanFrame> sample(int tick, EventLogger &logger);
    void holdMeasurementFor(int ticks);
    void injectMismatch(double mismatch);
    void injectOverTemperature();

private:
    bool canApply(CommandCode command) const;
    void enterAlarm(AlarmCode alarm);
    std::vector<CanFrame> handleRfCommand(int tick, const CanFrame &frame, EventLogger &logger);
    std::vector<CanFrame> sampleRf(int tick, EventLogger &logger);
    std::vector<CanFrame> publishFrames() const;
    std::vector<CanFrame> publishRfFrames() const;

    uint8_t id_;
    std::string name_;
    double limit_;
    double responseRate_;
    bool requiresHoming_;
    DeviceModel model_;
    NodeState state_ = ECD_STATE_OFFLINE;
    AlarmCode alarm_ = ECD_ALARM_NONE;
    double measurement_ = 0.0;
    double setpoint_ = 0.0;
    uint16_t sequence_ = 0;
    int staleHoldTicks_ = 0;
    bool rfEnabled_ = false;
    double rfForwardPower_ = 0.0;
    double rfReflectedPower_ = 0.0;
    double rfDeliveredPower_ = 0.0;
    double rfMismatch_ = 0.68;
    double rfIntegrator_ = 0.0;
    int16_t rfMatchPosition_ = -120;
    uint8_t rfFaultFlags_ = ECD_RF_FAULT_NONE;
    uint8_t rfMode_ = ECD_RF_MODE_DELIVERED;
    uint16_t rfRampRate_ = 80;
    int reflectedTripTicks_ = 0;
    int strikeTicks_ = 0;
    int regulateTicks_ = 0;
};

} // namespace ecd
