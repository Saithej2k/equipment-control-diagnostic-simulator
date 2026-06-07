#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "config.hpp"
#include "device_node.hpp"
#include "event_log.hpp"
#include "fault_injector.hpp"
#include "gateway_types.hpp"
#include "gem_service.hpp"
#include "recipe.hpp"

namespace ecd {

struct GatewayOptions {
    std::string configPath = "configs/bench.cfg";
    std::string recipePath = "recipes/axis_flow_recipe.csv";
    std::string faultPath;
    std::string logPath = "build/events.jsonl";
    uint16_t secsPort = 0;
    bool hostControlled = false;
};

class GatewayController {
public:
    explicit GatewayController(GatewayOptions options);
    int run();

private:
    void sendCommand(int tick, uint8_t nodeId, CommandCode command, double value);
    void sendRfCommand(int tick, const RecipeStep &step);
    void sendCommandToAll(int tick, CommandCode command, double value);
    void deliverFrame(int tick, const CanFrame &frame);
    void publishNodeFrames(int tick);
    void releaseDelayed(int tick);
    void applyScheduledFaults(int tick);
    void processRemoteCommands(int tick);
    void updateGemSnapshot(int tick);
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
    BoundedCommandQueue commandQueue_;
    std::unique_ptr<GemService> gemService_;
    std::map<uint8_t, DeviceNode> nodes_;
    std::map<uint8_t, int> lastMeasurementTick_;
    LoopPhase phase_ = LoopPhase::Boot;
    int sequence_ = 1;
    int executionStartTick_ = -1;
    int shutdownTick_ = -1;
    int recoveryStartTick_ = -1;
    bool remoteStartRequested_ = false;
    bool systemReadyLogged_ = false;
    bool recipeCompleteLogged_ = false;
    bool recoveryCompleteLogged_ = false;
};

} // namespace ecd
