#include "gateway_controller.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <utility>

namespace ecd {
namespace {

constexpr uint8_t firstNode = ECD_NODE_AXIS;
constexpr uint8_t lastNode = ECD_NODE_RF_GENERATOR;

bool isDeviceResponse(const CanFrame &frame)
{
    return frame.kind == MessageKind::Heartbeat
        || frame.kind == MessageKind::Measurement
        || frame.kind == MessageKind::Alarm
        || frame.kind == MessageKind::RfPower
        || frame.kind == MessageKind::RfStatus;
}

} // namespace

GatewayController::GatewayController(GatewayOptions options)
    : options_(std::move(options)),
      config_(loadBenchConfig(options_.configPath)),
      recipe_(loadRecipe(options_.recipePath)),
      faults_(FaultInjector::load(options_.faultPath)),
      logger_(options_.logPath),
      commandQueue_(16)
{
    nodes_.emplace(ECD_NODE_AXIS, DeviceNode(ECD_NODE_AXIS, "robot_axis", limitForNode(config_, ECD_NODE_AXIS), 0.34, true));
    nodes_.emplace(ECD_NODE_SERVO, DeviceNode(ECD_NODE_SERVO, "servo_motor", limitForNode(config_, ECD_NODE_SERVO), 0.42, true));
    nodes_.emplace(ECD_NODE_PUMP, DeviceNode(ECD_NODE_PUMP, "pump", limitForNode(config_, ECD_NODE_PUMP), 0.24, false));
    nodes_.emplace(ECD_NODE_FLOW, DeviceNode(ECD_NODE_FLOW, "flow_controller", limitForNode(config_, ECD_NODE_FLOW), 0.30, false));
    nodes_.emplace(ECD_NODE_PRESSURE, DeviceNode(ECD_NODE_PRESSURE, "pressure_sensor", limitForNode(config_, ECD_NODE_PRESSURE), 0.48, false));
    nodes_.emplace(ECD_NODE_TEMPERATURE, DeviceNode(ECD_NODE_TEMPERATURE, "temperature_sensor", limitForNode(config_, ECD_NODE_TEMPERATURE), 0.18, false));
    nodes_.emplace(ECD_NODE_RF_GENERATOR, DeviceNode(ECD_NODE_RF_GENERATOR, "rf_generator", limitForNode(config_, ECD_NODE_RF_GENERATOR), 0.20, false, DeviceModel::RfGenerator));

    for (uint8_t nodeId = firstNode; nodeId <= lastNode; ++nodeId) {
        lastMeasurementTick_[nodeId] = -1;
    }
}

int GatewayController::run()
{
    logger_.log(0, "gateway", "SIMULATION_START", "loading bench config and recipe");
    if (options_.secsPort != 0) {
        gemService_ = std::make_unique<GemService>(options_.secsPort, commandQueue_);
        gemService_->start();
        logger_.log(0, "secs_gem", "HSMS_START", "listening on port " + std::to_string(options_.secsPort));
    }

    if (faults_.enabled()) {
        logger_.log(0, "gateway", "FAULT_PROFILE", "deterministic fault replay enabled", 0, ECD_STATE_OFFLINE, std::nullopt, "warn");
    }

    const int nominalStopTick = 14 + recipe_.totalDurationTicks();
    const int maxTicks = nominalStopTick + config_.recoveryHoldTicks + (options_.hostControlled ? 120 : 20);

    for (int tick = 0; tick <= maxTicks && phase_ != LoopPhase::Complete; ++tick) {
        processRemoteCommands(tick);
        releaseDelayed(tick);
        applyScheduledFaults(tick);

        if (tick == 0) {
            phase_ = LoopPhase::Initialize;
            sendCommandToAll(tick, ECD_COMMAND_INITIALIZE, 0.0);
        } else if (tick == 4 && phase_ == LoopPhase::Initialize) {
            phase_ = LoopPhase::Calibrate;
            sendCommandToAll(tick, ECD_COMMAND_CALIBRATE, 0.0);
        } else if (tick == 8 && phase_ == LoopPhase::Calibrate) {
            phase_ = LoopPhase::Home;
            sendCommand(tick, ECD_NODE_AXIS, ECD_COMMAND_HOME, 0.0);
            sendCommand(tick, ECD_NODE_SERVO, ECD_COMMAND_HOME, 0.0);
        } else if (tick == 10 && phase_ == LoopPhase::Home && (!options_.hostControlled || remoteStartRequested_)) {
            phase_ = LoopPhase::Execute;
            executionStartTick_ = tick;
            logger_.log(tick, "gateway", "RECIPE_START", "recipe execution started");
            if (gemService_) {
                gemService_->publishEvent(100, "recipe started");
            }
        } else if (tick > 10 && phase_ == LoopPhase::Home && options_.hostControlled && remoteStartRequested_) {
            phase_ = LoopPhase::Execute;
            executionStartTick_ = tick;
            logger_.log(tick, "gateway", "RECIPE_START", "host command started recipe");
            if (gemService_) {
                gemService_->publishEvent(100, "host command started recipe");
            }
        }

        if (phase_ == LoopPhase::Execute && allReadyForExecution()) {
            if (!systemReadyLogged_) {
                logger_.log(tick, "gateway", "SYSTEM_READY", "all nodes ready for recipe execution");
                systemReadyLogged_ = true;
            }

            const int executionTick = tick - executionStartTick_;
            if (const auto *step = activeStep(executionTick)) {
                for (uint8_t nodeId = firstNode; nodeId <= lastNode; ++nodeId) {
                    double setpoint = step->setpoints[nodeId];
                    for (const auto &rule : faults_.rulesAt(tick, "limit")) {
                        if (rule.nodeId == nodeId || rule.nodeId == 0u) {
                            setpoint = rule.value;
                            logger_.log(
                                tick,
                                "fault_replay",
                                "FAULT_INJECTED",
                                "overriding setpoint for limit replay",
                                nodeId,
                                ECD_STATE_OFFLINE,
                                std::nullopt,
                                "warn");
                        }
                    }
                    if (nodeId == ECD_NODE_RF_GENERATOR) {
                        RecipeStep rfStep = *step;
                        rfStep.setpoints[ECD_NODE_RF_GENERATOR] = setpoint;
                        sendRfCommand(tick, rfStep);
                        continue;
                    }
                    sendCommand(tick, nodeId, ECD_COMMAND_EXECUTE, setpoint);
                }
                logger_.log(tick, "gateway", "RECIPE_STEP", "executing " + step->name);
            } else {
                if (!recipeCompleteLogged_) {
                    logger_.log(tick, "gateway", "RECIPE_COMPLETE", "recipe completed without active alarms");
                    recipeCompleteLogged_ = true;
                }
                phase_ = LoopPhase::Shutdown;
                shutdownTick_ = tick;
                sendCommandToAll(tick, ECD_COMMAND_SHUTDOWN, 0.0);
            }
        }

        if (phase_ == LoopPhase::Recover && recoveryStartTick_ >= 0) {
            if (tick == recoveryStartTick_ + 1) {
                sendCommandToAll(tick, ECD_COMMAND_RECOVER, 0.0);
            }
            if (tick >= recoveryStartTick_ + config_.recoveryHoldTicks && !recoveryCompleteLogged_) {
                logger_.log(tick, "gateway", "RECOVERY_COMPLETE", "recovery hold elapsed and nodes are available");
                recoveryCompleteLogged_ = true;
                phase_ = LoopPhase::Shutdown;
                shutdownTick_ = tick;
                sendCommandToAll(tick, ECD_COMMAND_SHUTDOWN, 0.0);
            }
        }

        publishNodeFrames(tick);
        checkMeasurementFreshness(tick);
        updateGemSnapshot(tick);

        if (phase_ == LoopPhase::Shutdown && shutdownTick_ >= 0 && tick >= shutdownTick_ + 3 && allShutdown()) {
            logger_.log(tick, "gateway", "SIMULATION_COMPLETE", "shutdown acknowledged by all nodes");
            phase_ = LoopPhase::Complete;
        }

        if (options_.secsPort != 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(config_.cycleMs));
        }
    }

    if (gemService_) {
        gemService_->stop();
    }

    std::cout << "event log: " << logger_.path() << '\n';
    return 0;
}

void GatewayController::sendCommand(int tick, uint8_t nodeId, CommandCode command, double value)
{
    CanFrame frame = makeCommandFrame(nodeId, command, value, static_cast<uint16_t>(sequence_++));
    logger_.log(tick, "gateway", "COMMAND_TX", commandName(command) + " to " + nodeName(nodeId), nodeId, ECD_STATE_OFFLINE, frame.id);

    for (const auto &outgoing : faults_.transmit(tick, frame, "gateway_tx", logger_)) {
        deliverFrame(tick, outgoing);
    }
}

void GatewayController::sendRfCommand(int tick, const RecipeStep &step)
{
    const auto setpoint = static_cast<uint16_t>(std::max(0.0, step.setpoints[ECD_NODE_RF_GENERATOR]));
    CanFrame frame = makeRfGeneratorRpdo(
        setpoint,
        step.rfMode,
        step.rfRampRateW,
        setpoint > 0,
        static_cast<uint16_t>(sequence_++));

    logger_.log(
        tick,
        "gateway",
        "RF_RPDO_TX",
        "RF setpoint " + std::to_string(setpoint) + " W ramp " + std::to_string(step.rfRampRateW),
        ECD_NODE_RF_GENERATOR,
        ECD_STATE_OFFLINE,
        frame.id);

    for (const auto &outgoing : faults_.transmit(tick, frame, "gateway_tx", logger_)) {
        deliverFrame(tick, outgoing);
    }
}

void GatewayController::sendCommandToAll(int tick, CommandCode command, double value)
{
    for (uint8_t nodeId = firstNode; nodeId <= lastNode; ++nodeId) {
        sendCommand(tick, nodeId, command, value);
    }
}

void GatewayController::deliverFrame(int tick, const CanFrame &frame)
{
    if (frame.kind == MessageKind::Command) {
        auto node = nodes_.find(frame.nodeId);
        if (node == nodes_.end()) {
            logger_.log(tick, "gateway", "ROUTE_ERROR", "no node for command frame", frame.nodeId, ECD_STATE_OFFLINE, frame.id, "error");
            return;
        }

        for (const auto &response : node->second.handleCommand(tick, frame, logger_)) {
            for (const auto &outgoing : faults_.transmit(tick, response, "node_tx", logger_)) {
                deliverFrame(tick, outgoing);
            }
        }
        return;
    }

    if (!isDeviceResponse(frame)) {
        return;
    }

    if (frame.kind == MessageKind::Measurement) {
        lastMeasurementTick_[frame.nodeId] = tick;
        logger_.log(
            tick,
            "gateway",
            "MEASUREMENT_RX",
            nodeName(frame.nodeId) + " value " + std::to_string(frame.value),
            frame.nodeId,
            frame.state,
            frame.id);
    } else if (frame.kind == MessageKind::RfPower) {
        lastMeasurementTick_[frame.nodeId] = tick;
        logger_.log(
            tick,
            "gateway",
            "RF_POWER_RX",
            "forward " + std::to_string(frame.forwardPower) + " W reflected " + std::to_string(frame.reflectedPower) + " W delivered " + std::to_string(frame.deliveredPower) + " W",
            frame.nodeId,
            frame.state,
            frame.id);
    } else if (frame.kind == MessageKind::RfStatus) {
        logger_.log(
            tick,
            "gateway",
            "RF_STATUS_RX",
            "match " + std::to_string(frame.matchPosition) + " state " + stateName(frame.state) + " faults " + std::to_string(frame.faultFlags),
            frame.nodeId,
            frame.state,
            frame.id,
            frame.faultFlags == 0 ? "info" : "warn");
        if (frame.faultFlags != 0u) {
            enterRecovery(tick, "RF generator interlock flags surfaced on TPDO2");
        }
    } else if (frame.kind == MessageKind::Heartbeat) {
        logger_.log(tick, "gateway", "HEARTBEAT_RX", nodeName(frame.nodeId) + " state " + stateName(frame.state), frame.nodeId, frame.state, frame.id);
    } else if (frame.kind == MessageKind::Alarm) {
        logger_.log(tick, "gateway", "ALARM_RX", nodeName(frame.nodeId) + " alarm " + alarmName(frame.alarm), frame.nodeId, frame.state, frame.id, "error");
        if (gemService_ && frame.alarm != ECD_ALARM_NONE) {
            gemService_->publishAlarm(5000u + frame.nodeId, nodeName(frame.nodeId) + " " + alarmName(frame.alarm));
        }
        enterRecovery(tick, "alarm frame received from " + nodeName(frame.nodeId));
    }
}

void GatewayController::publishNodeFrames(int tick)
{
    for (auto &[nodeId, node] : nodes_) {
        (void)nodeId;
        for (const auto &frame : node.sample(tick, logger_)) {
            for (const auto &outgoing : faults_.transmit(tick, frame, "node_tx", logger_)) {
                deliverFrame(tick, outgoing);
            }
        }
    }
}

void GatewayController::releaseDelayed(int tick)
{
    for (const auto &frame : faults_.release(tick, logger_)) {
        deliverFrame(tick, frame);
    }
}

void GatewayController::applyScheduledFaults(int tick)
{
    for (const auto &rule : faults_.rulesAt(tick, "stale")) {
        auto node = nodes_.find(rule.nodeId);
        if (node != nodes_.end()) {
            node->second.holdMeasurementFor(static_cast<int>(rule.value));
            logger_.log(tick, "fault_replay", "FAULT_INJECTED", "holding measurement for " + node->second.name(), rule.nodeId, node->second.state(), std::nullopt, "warn");
        }
    }

    for (const auto &rule : faults_.rulesAt(tick, "mismatch")) {
        auto node = nodes_.find(rule.nodeId == 0u ? ECD_NODE_RF_GENERATOR : rule.nodeId);
        if (node != nodes_.end()) {
            node->second.injectMismatch(rule.value);
            logger_.log(
                tick,
                "fault_replay",
                "FAULT_INJECTED",
                "RF mismatch forced to " + std::to_string(rule.value),
                node->first,
                node->second.state(),
                std::nullopt,
                "warn");
        }
    }

    for (const auto &rule : faults_.rulesAt(tick, "over_temp")) {
        auto node = nodes_.find(rule.nodeId == 0u ? ECD_NODE_RF_GENERATOR : rule.nodeId);
        if (node != nodes_.end()) {
            node->second.injectOverTemperature();
            logger_.log(tick, "fault_replay", "FAULT_INJECTED", "RF over-temperature forced", node->first, node->second.state(), std::nullopt, "warn");
        }
    }

    for (const auto &rule : faults_.rulesAt(tick, "invalid_transition")) {
        const uint8_t target = rule.nodeId == 0u ? ECD_NODE_SERVO : rule.nodeId;
        logger_.log(tick, "fault_replay", "FAULT_INJECTED", "sending invalid transition command", target, ECD_STATE_OFFLINE, std::nullopt, "warn");
        sendCommand(tick, target, ECD_COMMAND_EXECUTE, 10.0);
    }

    for (const auto &rule : faults_.rulesAt(tick, "interrupt_recipe")) {
        logger_.log(tick, "fault_replay", "FAULT_INJECTED", "recipe interrupted: " + rule.notes, rule.nodeId, ECD_STATE_OFFLINE, std::nullopt, "warn");
        enterRecovery(tick, "recipe interrupted by replay profile");
    }
}

void GatewayController::processRemoteCommands(int tick)
{
    while (auto command = commandQueue_.tryPop()) {
        switch (command->type) {
        case GatewayCommandType::Start:
            remoteStartRequested_ = true;
            logger_.log(tick, "secs_gem", "REMOTE_COMMAND_RX", "START accepted");
            break;
        case GatewayCommandType::Stop:
            logger_.log(tick, "secs_gem", "REMOTE_COMMAND_RX", "STOP accepted");
            phase_ = LoopPhase::Shutdown;
            shutdownTick_ = tick;
            sendCommandToAll(tick, ECD_COMMAND_SHUTDOWN, 0.0);
            if (gemService_) {
                gemService_->publishEvent(101, "host stop command accepted");
            }
            break;
        case GatewayCommandType::SelectRecipe:
            logger_.log(tick, "secs_gem", "REMOTE_COMMAND_RX", "RECIPE_SELECT accepted " + command->argument);
            if (gemService_) {
                gemService_->publishEvent(102, "recipe selected " + command->argument);
            }
            break;
        }
    }
}

void GatewayController::updateGemSnapshot(int tick)
{
    if (!gemService_) {
        return;
    }

    EquipmentSnapshot snapshot;
    snapshot.tick = tick;
    snapshot.phase = phase_;
    snapshot.controlState = gemService_->controlState();
    snapshot.activeRecipe = options_.recipePath;

    if (const auto pressure = nodes_.find(ECD_NODE_PRESSURE); pressure != nodes_.end()) {
        snapshot.chamberPressureKpa = pressure->second.measurement();
    }
    if (const auto flow = nodes_.find(ECD_NODE_FLOW); flow != nodes_.end()) {
        snapshot.flowSetpointLpm = flow->second.setpoint();
    }
    if (const auto generator = nodes_.find(ECD_NODE_RF_GENERATOR); generator != nodes_.end()) {
        snapshot.generatorForwardPowerW = generator->second.forwardPower();
        snapshot.generatorReflectedPowerW = generator->second.reflectedPower();
        snapshot.generatorDeliveredPowerW = generator->second.deliveredPower();
        if (generator->second.alarm() != ECD_ALARM_NONE) {
            snapshot.lastAlarm = alarmName(generator->second.alarm());
        }
    }

    gemService_->updateSnapshot(snapshot);
}

void GatewayController::checkMeasurementFreshness(int tick)
{
    if (phase_ == LoopPhase::Recover || phase_ == LoopPhase::Shutdown || phase_ == LoopPhase::Complete) {
        return;
    }

    for (const auto &[nodeId, lastTick] : lastMeasurementTick_) {
        if (lastTick >= 0 && tick - lastTick > config_.staleMeasurementTicks) {
            logger_.log(tick, "gateway", "ALARM", "stale measurement timeout for " + nodeName(nodeId), nodeId, ECD_STATE_ALARM, std::nullopt, "error");
            enterRecovery(tick, "stale measurement timeout");
            return;
        }
    }
}

void GatewayController::enterRecovery(int tick, std::string reason)
{
    if (phase_ == LoopPhase::Recover || phase_ == LoopPhase::Shutdown || phase_ == LoopPhase::Complete) {
        return;
    }

    phase_ = LoopPhase::Recover;
    recoveryStartTick_ = tick;
    logger_.log(tick, "gateway", "RECOVERY_START", reason, 0, ECD_STATE_RECOVERING, std::nullopt, "warn");
    if (gemService_) {
        gemService_->publishEvent(300, "recovery started: " + reason);
    }
}

bool GatewayController::allReadyForExecution() const
{
    return std::all_of(nodes_.begin(), nodes_.end(), [](const auto &entry) {
        const auto nodeId = entry.first;
        const auto state = entry.second.state();
        if (nodeId == ECD_NODE_AXIS || nodeId == ECD_NODE_SERVO) {
            return state == ECD_STATE_HOMED || state == ECD_STATE_EXECUTING;
        }
        if (nodeId == ECD_NODE_RF_GENERATOR) {
            return state == ECD_STATE_STANDBY || state == ECD_STATE_SAFE || state == ECD_STATE_RAMP || state == ECD_STATE_MATCH_TUNE || state == ECD_STATE_REGULATE;
        }
        return state == ECD_STATE_READY || state == ECD_STATE_EXECUTING;
    });
}

bool GatewayController::allShutdown() const
{
    return std::all_of(nodes_.begin(), nodes_.end(), [](const auto &entry) {
        if (entry.first == ECD_NODE_RF_GENERATOR) {
            return entry.second.state() == ECD_STATE_SAFE || entry.second.state() == ECD_STATE_SHUTDOWN;
        }
        return entry.second.state() == ECD_STATE_SHUTDOWN;
    });
}

const RecipeStep *GatewayController::activeStep(int executionTick) const
{
    int cursor = 0;
    for (const auto &step : recipe_.steps) {
        cursor += step.durationTicks;
        if (executionTick < cursor) {
            return &step;
        }
    }
    return nullptr;
}

} // namespace ecd
