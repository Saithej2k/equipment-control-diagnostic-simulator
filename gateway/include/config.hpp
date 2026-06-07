#pragma once

#include <cstdint>
#include <string>

namespace ecd {

struct BenchConfig {
    int cycleMs = 20;
    int commandTimeoutTicks = 6;
    int staleMeasurementTicks = 5;
    int recoveryHoldTicks = 5;
    double maxAxisMm = 220.0;
    double maxServoDeg = 90.0;
    double maxPumpRpm = 2400.0;
    double maxFlowLpm = 4.5;
    double maxPressureKpa = 160.0;
    double maxTemperatureC = 70.0;
    double maxGeneratorPowerW = 1500.0;
    double rfReflectedTripW = 275.0;
    int rfReflectedTripTicks = 5;
    int rfStrikeTimeoutTicks = 14;
    double rfOverTempC = 80.0;
};

BenchConfig loadBenchConfig(const std::string &path);
double limitForNode(const BenchConfig &config, uint8_t nodeId);

} // namespace ecd
