#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "can/can_ids.h"

namespace ecd {

using CommandCode = ecd_command_code_t;
using NodeState = ecd_node_state_t;
using AlarmCode = ecd_alarm_code_t;

enum class MessageKind {
    Command,
    Heartbeat,
    Measurement,
    Alarm,
    RecipeControl,
    RfPower,
    RfStatus
};

struct CanFrame {
    uint32_t id = 0;
    uint8_t nodeId = 0;
    MessageKind kind = MessageKind::Command;
    CommandCode command = ECD_COMMAND_NONE;
    NodeState state = ECD_STATE_OFFLINE;
    AlarmCode alarm = ECD_ALARM_NONE;
    double value = 0.0;
    double forwardPower = 0.0;
    double reflectedPower = 0.0;
    double deliveredPower = 0.0;
    int16_t matchPosition = 0;
    uint8_t faultFlags = 0;
    uint8_t regulationMode = ECD_RF_MODE_DELIVERED;
    uint16_t rampRate = 80;
    uint16_t sequence = 0;
    std::array<uint8_t, ECD_CAN_DLC> data{};
};

CanFrame makeCommandFrame(uint8_t nodeId, CommandCode command, double value, uint16_t sequence);
CanFrame makeRfGeneratorRpdo(uint16_t setpointW, uint8_t mode, uint16_t rampRate, bool enable, uint16_t sequence);
CanFrame makeHeartbeatFrame(uint8_t nodeId, NodeState state, AlarmCode alarm, uint16_t sequence);
CanFrame makeMeasurementFrame(uint8_t nodeId, NodeState state, double value, uint16_t sequence);
CanFrame makeAlarmFrame(uint8_t nodeId, NodeState state, AlarmCode alarm, uint16_t sequence);
CanFrame makeRfPowerTpdo(
    double forwardPower,
    double reflectedPower,
    double deliveredPower,
    uint16_t sequence);
CanFrame makeRfStatusTpdo(
    int16_t matchPosition,
    NodeState state,
    uint8_t faultFlags,
    AlarmCode alarm,
    uint16_t sequence);

std::string hexId(uint32_t id);
std::string frameDataHex(const CanFrame &frame);
std::string nodeName(uint8_t nodeId);
std::string stateName(NodeState state);
std::string commandName(CommandCode command);
std::string alarmName(AlarmCode alarm);
std::string messageKindName(MessageKind kind);

} // namespace ecd
