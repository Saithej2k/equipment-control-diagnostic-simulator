#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "config.hpp"
#include "device_node.hpp"
#include "event_log.hpp"
#include "fault_injector.hpp"
#include "recipe.hpp"

namespace ecd {

struct GatewayOptions {
    std::string configPath = "configs/bench.cfg";
    std::string recipePath = "recipes/axis_flow_recipe.csv";
    std::string faultPath;
    std::string logPath = "build/events.jsonl";
};

class GatewayController {
public:
    explicit GatewayController(GatewayOptions options);
    int run();

private:
    enum class Phase {
        Boot,
        Initialize,
        Calibrate,
        Home,
        Execute,
        Recover,
        Shutdown,
        Complete
    };

    void sendCommand(int tick, uint8_t nodeId, CommandCode command, double value);
    void sendRfCommand(int tick, const RecipeStep &step);
    void sendCommandToAll(int tick, CommandCode command, double value);
    void deliverFrame(int tick, const CanFrame &frame);
    void publishNodeFrames(int tick);
    void releaseDelayed(int tick);
    void applyScheduledFaults(int tick);
    void checkMeasurementFreshness(int tick);
    void enterRecovery(int tick, std::string reason);
    bool allReadyForExecution() const;
    bool allShutdown() const;
    const RecipeStep *activeStep(int executionTick) const;

    GatewayOptions options_;
    BenchConfig config_;
    Recipe recipe_;
    FaultInjector faults_;
    EventLogger logger_;
    std::map<uint8_t, DeviceNode> nodes_;
    std::map<uint8_t, int> lastMeasurementTick_;
    Phase phase_ = Phase::Boot;
    int sequence_ = 1;
    int executionStartTick_ = -1;
    int shutdownTick_ = -1;
    int recoveryStartTick_ = -1;
    bool systemReadyLogged_ = false;
    bool recipeCompleteLogged_ = false;
    bool recoveryCompleteLogged_ = false;
};

} // namespace ecd
