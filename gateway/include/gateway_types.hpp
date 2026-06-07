#pragma once

#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>

namespace ecd {

enum class LoopPhase {
    Boot,
    Initialize,
    Calibrate,
    Home,
    Execute,
    Recover,
    Shutdown,
    Complete
};

enum class ControlState {
    Offline = 0,
    Local = 1,
    Remote = 2
};

enum class GatewayCommandType {
    Start,
    Stop,
    SelectRecipe
};

struct GatewayCommand {
    GatewayCommandType type = GatewayCommandType::Start;
    std::string argument;
};

struct EquipmentSnapshot {
    int tick = 0;
    LoopPhase phase = LoopPhase::Boot;
    ControlState controlState = ControlState::Local;
    double chamberPressureKpa = 0.0;
    double flowSetpointLpm = 0.0;
    double generatorForwardPowerW = 0.0;
    double generatorReflectedPowerW = 0.0;
    double generatorDeliveredPowerW = 0.0;
    std::string activeRecipe;
    std::string lastAlarm;
};

class BoundedCommandQueue {
public:
    explicit BoundedCommandQueue(size_t capacity = 16);

    bool tryPush(GatewayCommand command);
    std::optional<GatewayCommand> tryPop();

private:
    size_t capacity_;
    std::mutex mutex_;
    std::deque<GatewayCommand> commands_;
};

std::string loopPhaseName(LoopPhase phase);
uint32_t loopPhaseCode(LoopPhase phase);

} // namespace ecd

