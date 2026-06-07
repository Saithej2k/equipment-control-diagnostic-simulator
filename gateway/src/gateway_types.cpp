#include "gateway_types.hpp"

#include <utility>

namespace ecd {

BoundedCommandQueue::BoundedCommandQueue(size_t capacity)
    : capacity_(capacity)
{
}

bool BoundedCommandQueue::tryPush(GatewayCommand command)
{
    std::lock_guard lock(mutex_);
    if (commands_.size() >= capacity_) {
        return false;
    }
    commands_.push_back(std::move(command));
    return true;
}

std::optional<GatewayCommand> BoundedCommandQueue::tryPop()
{
    std::lock_guard lock(mutex_);
    if (commands_.empty()) {
        return std::nullopt;
    }

    GatewayCommand command = std::move(commands_.front());
    commands_.pop_front();
    return command;
}

std::string loopPhaseName(LoopPhase phase)
{
    switch (phase) {
    case LoopPhase::Boot:
        return "BOOT";
    case LoopPhase::Initialize:
        return "INITIALIZE";
    case LoopPhase::Calibrate:
        return "CALIBRATE";
    case LoopPhase::Home:
        return "HOME";
    case LoopPhase::Execute:
        return "EXECUTE";
    case LoopPhase::Recover:
        return "RECOVER";
    case LoopPhase::Shutdown:
        return "SHUTDOWN";
    case LoopPhase::Complete:
        return "COMPLETE";
    default:
        return "UNKNOWN";
    }
}

uint32_t loopPhaseCode(LoopPhase phase)
{
    return static_cast<uint32_t>(phase);
}

} // namespace ecd

