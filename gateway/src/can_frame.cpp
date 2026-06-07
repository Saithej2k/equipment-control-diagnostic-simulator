#include "can_frame.hpp"

#include <iomanip>
#include <sstream>

namespace ecd {
namespace {

uint8_t checksum(const CanFrame &frame)
{
    uint8_t sum = static_cast<uint8_t>(frame.id & 0xffu);
    for (size_t i = 0; i < frame.data.size() - 1; ++i) {
        sum = static_cast<uint8_t>(sum + frame.data[i]);
    }
    return sum;
}

void putI16(std::array<uint8_t, ECD_CAN_DLC> &data, int16_t value)
{
    data[2] = static_cast<uint8_t>(value & 0xff);
    data[3] = static_cast<uint8_t>((value >> 8) & 0xff);
}

void putU16At(std::array<uint8_t, ECD_CAN_DLC> &data, size_t offset, uint16_t value)
{
    data[offset] = static_cast<uint8_t>(value & 0xffu);
    data[offset + 1] = static_cast<uint8_t>((value >> 8) & 0xffu);
}

void putI16At(std::array<uint8_t, ECD_CAN_DLC> &data, size_t offset, int16_t value)
{
    data[offset] = static_cast<uint8_t>(value & 0xff);
    data[offset + 1] = static_cast<uint8_t>((value >> 8) & 0xff);
}

void putSequence(std::array<uint8_t, ECD_CAN_DLC> &data, uint16_t sequence, size_t offset)
{
    data[offset] = static_cast<uint8_t>(sequence & 0xffu);
    data[offset + 1] = static_cast<uint8_t>((sequence >> 8) & 0xffu);
}

int16_t scaled(double value)
{
    return static_cast<int16_t>(value * 10.0);
}

} // namespace

CanFrame makeCommandFrame(uint8_t nodeId, CommandCode command, double value, uint16_t sequence)
{
    CanFrame frame;
    frame.id = ecd_command_can_id(nodeId);
    frame.nodeId = nodeId;
    frame.kind = MessageKind::Command;
    frame.command = command;
    frame.value = value;
    frame.sequence = sequence;
    frame.data[0] = nodeId;
    frame.data[1] = static_cast<uint8_t>(command);
    putI16(frame.data, scaled(value));
    putSequence(frame.data, sequence, 4);
    frame.data[7] = checksum(frame);
    return frame;
}

CanFrame makeRfGeneratorRpdo(uint16_t setpointW, uint8_t mode, uint16_t rampRate, bool enable, uint16_t sequence)
{
    CanFrame frame;
    frame.id = ecd_canopen_rpdo1_id(ECD_NODE_RF_GENERATOR);
    frame.nodeId = ECD_NODE_RF_GENERATOR;
    frame.kind = MessageKind::Command;
    frame.command = enable ? ECD_COMMAND_RF_ENABLE : ECD_COMMAND_RF_DISABLE;
    frame.value = static_cast<double>(setpointW);
    frame.regulationMode = mode;
    frame.rampRate = rampRate;
    frame.sequence = sequence;
    putU16At(frame.data, 0, setpointW);
    frame.data[2] = mode;
    putU16At(frame.data, 3, rampRate);
    frame.data[5] = enable ? 1u : 0u;
    frame.data[6] = static_cast<uint8_t>(sequence & 0xffu);
    frame.data[7] = checksum(frame);
    return frame;
}

CanFrame makeHeartbeatFrame(uint8_t nodeId, NodeState state, AlarmCode alarm, uint16_t sequence)
{
    CanFrame frame;
    frame.id = ecd_heartbeat_can_id(nodeId);
    frame.nodeId = nodeId;
    frame.kind = MessageKind::Heartbeat;
    frame.state = state;
    frame.alarm = alarm;
    frame.sequence = sequence;
    frame.data[0] = nodeId;
    frame.data[1] = static_cast<uint8_t>(state);
    frame.data[2] = static_cast<uint8_t>(alarm);
    putSequence(frame.data, sequence, 3);
    frame.data[7] = checksum(frame);
    return frame;
}

CanFrame makeMeasurementFrame(uint8_t nodeId, NodeState state, double value, uint16_t sequence)
{
    CanFrame frame;
    frame.id = ecd_measurement_can_id(nodeId);
    frame.nodeId = nodeId;
    frame.kind = MessageKind::Measurement;
    frame.state = state;
    frame.value = value;
    frame.sequence = sequence;
    frame.data[0] = nodeId;
    frame.data[1] = static_cast<uint8_t>(state);
    putI16(frame.data, scaled(value));
    putSequence(frame.data, sequence, 4);
    frame.data[7] = checksum(frame);
    return frame;
}

CanFrame makeAlarmFrame(uint8_t nodeId, NodeState state, AlarmCode alarm, uint16_t sequence)
{
    CanFrame frame;
    frame.id = ecd_alarm_can_id(nodeId);
    frame.nodeId = nodeId;
    frame.kind = MessageKind::Alarm;
    frame.state = state;
    frame.alarm = alarm;
    frame.sequence = sequence;
    frame.data[0] = nodeId;
    frame.data[1] = static_cast<uint8_t>(alarm);
    frame.data[2] = static_cast<uint8_t>(state);
    putSequence(frame.data, sequence, 3);
    frame.data[7] = checksum(frame);
    return frame;
}

CanFrame makeRfPowerTpdo(double forwardPower, double reflectedPower, double deliveredPower, uint16_t sequence)
{
    CanFrame frame;
    frame.id = ecd_canopen_tpdo1_id(ECD_NODE_RF_GENERATOR);
    frame.nodeId = ECD_NODE_RF_GENERATOR;
    frame.kind = MessageKind::RfPower;
    frame.state = ECD_STATE_REGULATE;
    frame.forwardPower = forwardPower;
    frame.reflectedPower = reflectedPower;
    frame.deliveredPower = deliveredPower;
    frame.value = forwardPower;
    frame.sequence = sequence;
    putU16At(frame.data, 0, static_cast<uint16_t>(forwardPower));
    putU16At(frame.data, 2, static_cast<uint16_t>(reflectedPower));
    putU16At(frame.data, 4, static_cast<uint16_t>(deliveredPower));
    frame.data[6] = static_cast<uint8_t>(sequence & 0xffu);
    frame.data[7] = checksum(frame);
    return frame;
}

CanFrame makeRfStatusTpdo(
    int16_t matchPosition,
    NodeState state,
    uint8_t faultFlags,
    AlarmCode alarm,
    uint16_t sequence)
{
    CanFrame frame;
    frame.id = ecd_canopen_tpdo2_id(ECD_NODE_RF_GENERATOR);
    frame.nodeId = ECD_NODE_RF_GENERATOR;
    frame.kind = MessageKind::RfStatus;
    frame.state = state;
    frame.alarm = alarm;
    frame.matchPosition = matchPosition;
    frame.faultFlags = faultFlags;
    frame.sequence = sequence;
    putI16At(frame.data, 0, matchPosition);
    frame.data[2] = static_cast<uint8_t>(state);
    frame.data[3] = faultFlags;
    putSequence(frame.data, sequence, 4);
    frame.data[7] = checksum(frame);
    return frame;
}

std::string hexId(uint32_t id)
{
    std::ostringstream stream;
    stream << "0x" << std::uppercase << std::hex << id;
    return stream.str();
}

std::string frameDataHex(const CanFrame &frame)
{
    std::ostringstream stream;
    for (size_t i = 0; i < frame.data.size(); ++i) {
        if (i != 0) {
            stream << ' ';
        }
        stream << std::uppercase << std::hex << std::setw(2) << std::setfill('0')
               << static_cast<int>(frame.data[i]);
    }
    return stream.str();
}

std::string nodeName(uint8_t nodeId)
{
    switch (nodeId) {
    case ECD_NODE_AXIS:
        return "robot_axis";
    case ECD_NODE_SERVO:
        return "servo_motor";
    case ECD_NODE_PUMP:
        return "pump";
    case ECD_NODE_FLOW:
        return "flow_controller";
    case ECD_NODE_PRESSURE:
        return "pressure_sensor";
    case ECD_NODE_TEMPERATURE:
        return "temperature_sensor";
    case ECD_NODE_RF_GENERATOR:
        return "rf_generator";
    default:
        return "gateway";
    }
}

std::string stateName(NodeState state)
{
    switch (state) {
    case ECD_STATE_OFFLINE:
        return "Offline";
    case ECD_STATE_INITIALIZING:
        return "Initializing";
    case ECD_STATE_READY:
        return "Ready";
    case ECD_STATE_CALIBRATING:
        return "Calibrating";
    case ECD_STATE_HOMING:
        return "Homing";
    case ECD_STATE_HOMED:
        return "Homed";
    case ECD_STATE_EXECUTING:
        return "Executing";
    case ECD_STATE_ALARM:
        return "Alarm";
    case ECD_STATE_SHUTDOWN:
        return "Shutdown";
    case ECD_STATE_RECOVERING:
        return "Recovering";
    case ECD_STATE_STANDBY:
        return "Standby";
    case ECD_STATE_RAMP:
        return "Ramp";
    case ECD_STATE_MATCH_TUNE:
        return "MatchTune";
    case ECD_STATE_REGULATE:
        return "Regulate";
    case ECD_STATE_FAULT:
        return "Fault";
    case ECD_STATE_SAFE:
        return "Safe";
    default:
        return "Unknown";
    }
}

std::string commandName(CommandCode command)
{
    switch (command) {
    case ECD_COMMAND_NONE:
        return "None";
    case ECD_COMMAND_INITIALIZE:
        return "Initialize";
    case ECD_COMMAND_CALIBRATE:
        return "Calibrate";
    case ECD_COMMAND_HOME:
        return "Home";
    case ECD_COMMAND_EXECUTE:
        return "Execute";
    case ECD_COMMAND_SHUTDOWN:
        return "Shutdown";
    case ECD_COMMAND_RECOVER:
        return "Recover";
    case ECD_COMMAND_RF_ENABLE:
        return "RfEnable";
    case ECD_COMMAND_RF_DISABLE:
        return "RfDisable";
    default:
        return "Unknown";
    }
}

std::string alarmName(AlarmCode alarm)
{
    switch (alarm) {
    case ECD_ALARM_NONE:
        return "None";
    case ECD_ALARM_INVALID_TRANSITION:
        return "InvalidTransition";
    case ECD_ALARM_LIMIT_VIOLATION:
        return "LimitViolation";
    case ECD_ALARM_STALE_MEASUREMENT:
        return "StaleMeasurement";
    case ECD_ALARM_FRAME_ERROR:
        return "FrameError";
    case ECD_ALARM_RECIPE_INTERRUPTED:
        return "RecipeInterrupted";
    case ECD_ALARM_REFLECTED_POWER_TRIP:
        return "ReflectedPowerTrip";
    case ECD_ALARM_STRIKE_TIMEOUT:
        return "StrikeTimeout";
    case ECD_ALARM_OVER_TEMPERATURE:
        return "OverTemperature";
    default:
        return "Unknown";
    }
}

std::string messageKindName(MessageKind kind)
{
    switch (kind) {
    case MessageKind::Command:
        return "Command";
    case MessageKind::Heartbeat:
        return "Heartbeat";
    case MessageKind::Measurement:
        return "Measurement";
    case MessageKind::Alarm:
        return "Alarm";
    case MessageKind::RecipeControl:
        return "RecipeControl";
    case MessageKind::RfPower:
        return "RfPower";
    case MessageKind::RfStatus:
        return "RfStatus";
    default:
        return "Unknown";
    }
}

} // namespace ecd
